#include "dashnav.h"
#include <stdio.h>
#include <string.h>

/* ---- text ---- */

/* Copies as clean UTF-8 on one line, cut only between characters. */
static void text(char *out, const uint8_t *p, size_t n)
{
    size_t i = 0, k = 0;
    while (i < n && p[i]) {
        unsigned c = p[i]; size_t len = 0, j; uint32_t v = 0;
        if (c < 0x80) { len = 1; v = c; }
        else if (c >= 0xc2 && c < 0xe0) { len = 2; v = c & 0x1f; }
        else if (c >= 0xe0 && c < 0xf0) { len = 3; v = c & 0x0f; }
        else if (c >= 0xf0 && c < 0xf5) { len = 4; v = c & 0x07; }
        if (len && len <= n - i) {
            for (j = 1; j < len && (p[i + j] & 0xc0) == 0x80; j++) v = v << 6 | (p[i + j] & 0x3fu);
            if (j < len) len = 0;
        } else len = 0;
        if ((len == 3 && (v < 0x800 || (v >= 0xd800 && v < 0xe000))) || (len == 4 && (v < 0x10000 || v > 0x10ffff))) len = 0;
        if (!len || v < 0x20 || (v >= 0x7f && v < 0xa0) || v == 0x2028 || v == 0x2029) {
            if (k + 1 >= DN_TEXT) break;
            out[k++] = len ? ' ' : '?';
            i += len ? len : 1;
            continue;
        }
        if (k + len >= DN_TEXT) break;
        memcpy(out + k, p + i, len); k += len; i += len;
    }
    out[k] = 0;
}

void dn_init(struct dn_state *s, int left_hand_traffic)
{
    memset(s, 0, sizeof *s);
    s->left_default = left_hand_traffic != 0;
    dn_reset(s);
}

void dn_reset(struct dn_state *s)
{
    int side = s->left_default;
    memset(s, 0, sizeof *s);
    s->left_default = s->left = side;
    s->to_turn = s->to_end = s->time_left = -1;
    s->aa_type = s->aa_exit = s->aa_angle = -1;
}

/* ---- CarPlay: [length 2][id 2][value], big endian, the length counts its own 4 bytes ---- */

static int param(const uint8_t *b, size_t n, size_t *o, unsigned *id, const uint8_t **v, size_t *len)
{
    size_t l;
    if (*o == n) return 0;
    if (n - *o < 4) return -1;
    l = (size_t)b[*o] << 8 | b[*o + 1];
    if (l < 4 || l > n - *o) return -1;
    *id = (unsigned)b[*o + 2] << 8 | b[*o + 3];
    *v = b + *o + 4; *len = l - 4; *o += l;
    return 1;
}
static uint64_t be(const uint8_t *v, size_t n) { uint64_t x = 0; while (n--) x = x << 8 | *v++; return x; }
static int64_t metres(uint64_t v) { return v > 100000000u ? -1 : (int64_t)v; }

/* Sizes are checked before anything is changed, so a bad message leaves no half-taken state. */
static int sizes(unsigned id, const uint8_t *b, size_t n)
{
    /* wanted size of each parameter; 0 any, 255 = one or more 16-bit values or none */
    static const uint8_t route[] = {255, 1, 1, 0, 0, 8, 8, 4, 0, 1, 4, 0, 1, 255};
    static const uint8_t man[]   = {255, 2, 0, 1, 0, 4, 0, 1, 1, 1, 255, 2};
    const uint8_t *want = id == 0x5201 ? route : man, *v;
    size_t count = id == 0x5201 ? sizeof route : sizeof man, o = 0, l; unsigned p; int rc;
    while ((rc = param(b, n, &o, &p, &v, &l)) > 0) {
        if (p >= count || !want[p]) continue;
        if (want[p] == 255 ? (l & 1) != 0 : l != want[p]) return -1;
    }
    return rc;
}

static int iap2_route(struct dn_state *s, const uint8_t *b, size_t n)
{
    static const uint8_t phase[] = {DN_NONE, DN_ACTIVE, DN_ARRIVED, DN_LOADING, DN_LOADING, DN_REROUTING, DN_ACTIVE};
    size_t o = 0, l; unsigned p; const uint8_t *v;
    /* the state first: "no route" empties everything, whatever the order of the parameters */
    while (param(b, n, &o, &p, &v, &l) > 0)
        if (p == 1) {
            enum dn_phase f = v[0] < sizeof phase ? (enum dn_phase)phase[v[0]] : DN_NONE;
            if (f == DN_NONE) { dn_reset(s); s->source = DN_CARPLAY; return 1; }
            s->phase = f;
        }
    s->source = DN_CARPLAY;
    for (o = 0; param(b, n, &o, &p, &v, &l) > 0;)
        switch (p) {
        case 3: text(s->road, v, l); break;
        case 6: { uint64_t t = be(v, 8); s->time_left = t > 864000 ? -1 : (int64_t)t; break; }
        case 7: s->to_end = metres(be(v, 4)); break;
        case 10: s->to_turn = metres(be(v, 4)); break;
        case 13: s->has_current = l >= 2; if (l >= 2) s->current = (uint16_t)be(v, 2); break;
        default: break;
        }
    return 1;
}

static int iap2_step(struct dn_state *s, const uint8_t *b, size_t n)
{
    size_t o = 0, l, i; unsigned p; const uint8_t *v; struct dn_step t = {0}, *slot; int found = 0;
    while (param(b, n, &o, &p, &v, &l) > 0) if (p == 1) { found = 1; memset(&t, 0, sizeof t); t.index = (uint16_t)be(v, 2); }
    if (!found) return -1;
    slot = &s->step[t.index % DN_STEPS];
    if (slot->used && slot->index == t.index) t = *slot;          /* later messages may bring only a part */
    t.used = 1;
    for (found = 0, o = 0; param(b, n, &o, &p, &v, &l) > 0;)
        switch (p) {
        case 2: text(t.text, v, l); break;
        case 3: t.type = v[0]; break;
        case 4: text(t.road, v, l); break;
        case 8: t.has_side = v[0] < 2; t.left = v[0] == 1; break;
        case 10:                                                  /* one list, or the parameter repeated */
            if (!found) { found = 1; t.arms = 0; }
            for (i = 0; i + 1 < l && t.arms < DN_ARMS; i += 2) t.arm[t.arms++] = (int16_t)be(v + i, 2);
            break;
        case 11: t.has_angle = 1; t.angle = (int16_t)be(v, 2); break;
        default: break;
        }
    *slot = t; s->source = DN_CARPLAY;
    return 1;
}

int dn_iap2(struct dn_state *s, unsigned id, const uint8_t *b, size_t n)
{
    if (id != 0x5201 && id != 0x5202) return 0;
    if (!b && n) return -1;
    if (sizes(id, b, n)) return -1;
    return id == 0x5201 ? iap2_route(s, b, n) : iap2_step(s, b, n);
}

/* ---- Android Auto: a minimal protobuf reader ---- */

struct pbf { unsigned no; unsigned wire; uint64_t v; const uint8_t *p; size_t n; };

static int varint(const uint8_t *b, size_t n, size_t *o, uint64_t *v)
{
    unsigned shift = 0; *v = 0;
    while (*o < n && shift < 70) {
        uint8_t c = b[(*o)++];
        if (shift < 64) *v |= (uint64_t)(c & 0x7f) << shift;
        if (!(c & 0x80)) return 0;
        shift += 7;
    }
    return -1;
}
static int field(const uint8_t *b, size_t n, size_t *o, struct pbf *f)
{
    uint64_t t;
    if (*o == n) return 0;
    if (varint(b, n, o, &t) || t >> 3 == 0 || t >> 32) return -1;
    f->no = (unsigned)(t >> 3); f->wire = (unsigned)(t & 7); f->v = 0; f->p = NULL; f->n = 0;
    switch (f->wire) {
    case 0: return varint(b, n, o, &f->v) ? -1 : 1;
    case 1: if (n - *o < 8) return -1; *o += 8; return 1;
    case 5: if (n - *o < 4) return -1; *o += 4; return 1;
    case 2:
        if (varint(b, n, o, &t) || t > n - *o) return -1;
        f->p = b + *o; f->n = (size_t)t; *o += (size_t)t; return 1;
    default: return -1;
    }
}
/* First (last for numbers) field `no` of the wanted kind. 1 found, 0 not there, -1 malformed. */
static int find(const uint8_t *b, size_t n, unsigned no, unsigned wire, struct pbf *out)
{
    size_t o = 0; struct pbf f; int rc, got = 0;
    while ((rc = field(b, n, &o, &f)) > 0)
        if (f.no == no && f.wire == wire && (!got || wire == 0)) { *out = f; got = 1; }
    return rc < 0 ? -1 : got;
}
static int number(const uint8_t *b, size_t n, unsigned no, int64_t *v)
{
    struct pbf f; int rc = find(b, n, no, 0, &f);
    if (rc > 0) *v = (int64_t)f.v;
    return rc;
}
static int small(int64_t v, int max) { return v < 0 || v > max ? -1 : (int)v; }
static int64_t range(int64_t v, int64_t max) { return v < 0 || v > max ? -1 : v; }

/* The older 0x8004 events and their side, as one of the newer manoeuvre types. */
static int old_type(int64_t e, int64_t side)
{
    int right = side == 2;
    if (e == 14) return 36;
    if (e == 19) return side == 1 ? 41 : right ? 42 : 39;
    if (e == 1 || e == 2) return (int)e;
    if (e == 16) return 37;
    if (e == 17) return 38;
    if (e == 11) return 30;
    if (e == 12) return 31;
    if (e == 13) return 34;                    /* no traffic side in it: dn_rgi uses ours */
    if (side != 1 && side != 2) return e == 10 ? 29 : 0;
    switch (e) {
    case 3: return 5 + right;
    case 4: return 7 + right;
    case 5: return 9 + right;
    case 6: return 11 + right;
    case 7: return 15 + right;
    case 8: return 23 + right;
    case 9: return 25 + right;
    case 10: return 27 + right;
    default: return 0;
    }
}

static int aa_state(struct dn_state *t, const uint8_t *b, size_t n)
{
    struct pbf step, m, r; int64_t v; int rc;
    if ((rc = find(b, n, 1, 2, &step)) < 0) return -1;
    t->modern = 1; t->aa_type = t->aa_exit = t->aa_angle = -1; t->aa_road[0] = 0;
    if (!rc) return 0;
    if ((rc = find(step.p, step.n, 1, 2, &m)) < 0) return -1;
    if (rc) {
        t->aa_type = 0;
        if ((rc = number(m.p, m.n, 1, &v)) < 0) return -1; else if (rc) t->aa_type = v < 0 || v > 42 ? 0 : (int)v;
        if ((rc = number(m.p, m.n, 2, &v)) < 0) return -1; else if (rc) t->aa_exit = small(v, 32);
        if ((rc = number(m.p, m.n, 3, &v)) < 0) return -1; else if (rc) t->aa_angle = small(v, 360);
    }
    if ((rc = find(step.p, step.n, 2, 2, &m)) < 0) return -1;
    if (rc) { if ((rc = find(m.p, m.n, 1, 2, &r)) < 0) return -1; if (rc) text(t->aa_road, r.p, r.n); }
    if (!t->aa_road[0]) {                      /* no road: the phone's own words for the step */
        if ((rc = find(step.p, step.n, 4, 2, &m)) < 0) return -1;
        if (rc) { if ((rc = find(m.p, m.n, 1, 2, &r)) < 0) return -1; if (rc) text(t->aa_road, r.p, r.n); }
    }
    return 0;
}
static int aa_position(struct dn_state *t, const uint8_t *b, size_t n)
{
    struct pbf a, d; int64_t v; int rc;
    t->modern = 1;
    if ((rc = find(b, n, 1, 2, &a)) < 0) return -1;
    if (rc) {
        if ((rc = find(a.p, a.n, 1, 2, &d)) < 0) return -1;
        if (rc) { if ((rc = number(d.p, d.n, 1, &v)) < 0) return -1; t->to_turn = rc ? range(v, 100000000) : 0; }
    }
    if ((rc = find(b, n, 2, 2, &a)) < 0) return -1;
    if (rc) {
        if ((rc = find(a.p, a.n, 1, 2, &d)) < 0) return -1;
        if (rc) { if ((rc = number(d.p, d.n, 1, &v)) < 0) return -1; t->to_end = rc ? range(v, 100000000) : 0; }
        if ((rc = number(a.p, a.n, 3, &v)) < 0) return -1; else if (rc) t->time_left = range(v, 864000);
    }
    if ((rc = find(b, n, 3, 2, &a)) < 0) return -1;
    if (rc) { if ((rc = find(a.p, a.n, 1, 2, &d)) < 0) return -1; if (rc) text(t->road, d.p, d.n); else t->road[0] = 0; }
    return 0;
}

/* The parts dn_android may change, kept aside so a bad message changes nothing. */
int dn_android(struct dn_state *s, unsigned id, const uint8_t *b, size_t n)
{
    struct { char road[DN_TEXT], aa_road[DN_TEXT]; int64_t turn, end, time; int modern, type, exit, angle; } old;
    struct pbf f; int64_t v = 0, side = 0; size_t o = 0; int rc = 0;
    if (id < 0x8001 || id > 0x8007) return 0;
    if (!b && n) return -1;
    while ((rc = field(b, n, &o, &f)) > 0) {}
    if (rc < 0) return -1;
    if (id == 0x8002) { dn_reset(s); s->source = DN_ANDROID; return 1; }
    if (id == 0x8001) { s->source = DN_ANDROID; return 1; }
    if (id == 0x8003) {
        number(b, n, 1, &v);
        if (v == 1 || v == 3) s->phase = v == 1 ? DN_ACTIVE : DN_REROUTING; else dn_reset(s);
        s->source = DN_ANDROID; return 1;
    }
    memcpy(old.road, s->road, DN_TEXT); memcpy(old.aa_road, s->aa_road, DN_TEXT);
    old.turn = s->to_turn; old.end = s->to_end; old.time = s->time_left;
    old.modern = s->modern; old.type = s->aa_type; old.exit = s->aa_exit; old.angle = s->aa_angle;
    rc = 0;
    if (id == 0x8006) rc = aa_state(s, b, n);
    else if (id == 0x8007) rc = aa_position(s, b, n);
    else if (!s->modern && id == 0x8004) {
        number(b, n, 2, &side); number(b, n, 3, &v);
        s->aa_type = old_type(v, side); s->aa_exit = s->aa_angle = -1; s->aa_road[0] = 0;
        if (number(b, n, 5, &v) > 0) s->aa_exit = small(v, 32);
        if (number(b, n, 6, &v) > 0) s->aa_angle = small(v, 360);
        if (find(b, n, 1, 2, &f) > 0) text(s->aa_road, f.p, f.n);
    } else if (!s->modern && id == 0x8005) {
        s->to_turn = number(b, n, 1, &v) > 0 ? range(v, 100000000) : -1;
    }
    if (rc) {
        memcpy(s->road, old.road, DN_TEXT); memcpy(s->aa_road, old.aa_road, DN_TEXT);
        s->to_turn = old.turn; s->to_end = old.end; s->time_left = old.time;
        s->modern = old.modern; s->aa_type = old.type; s->aa_exit = old.exit; s->aa_angle = old.angle;
        return -1;
    }
    s->source = DN_ANDROID;
    return 1;
}

/* ---- Audi's arrows: [symbol][direction][other roads...] ----
 * Directions count anticlockwise from straight ahead, a full circle is 256, steps of 16. */

enum { AHEAD = 0x00, HALF_L = 0x20, LEFT = 0x40, SHARP_L = 0x60, BACK = 0x80, SHARP_R = 0xa0, RIGHT = 0xc0, HALF_R = 0xe0, NO_DIR = 0xff };
enum { ARRIVED = 3, CALCULATING = 9, RECALCULATING = 10, FOLLOW = 11, TURN = 13, EXIT_R = 15, EXIT_L = 16, FORK = 19,
       ROUND_R = 21, ROUND_L = 22, UTURN = 25, PREPARE_ROUND = 29 };

static uint8_t direction(int anticlockwise)
{ int d = anticlockwise % 360; if (d < 0) d += 360; return (uint8_t)(((d * 16 + 180) / 360 & 15) << 4); }

static size_t one(uint8_t *o, int symbol, int dir) { o[0] = (uint8_t)symbol; o[1] = (uint8_t)dir; return 2; }
static size_t two(uint8_t *o, int symbol, int dir, int arm) { o[2] = (uint8_t)arm; one(o, symbol, dir); return 3; }
static size_t leave(uint8_t *o, int left) { return left ? two(o, EXIT_L, LEFT, LEFT) : two(o, EXIT_R, RIGHT, RIGHT); }
static size_t fork_to(uint8_t *o, int left) { return two(o, FORK, left ? LEFT : RIGHT, NO_DIR); }
static size_t uturn(uint8_t *o, int left_traffic) { return one(o, UTURN, left_traffic ? RIGHT : LEFT); }

/* travelled: degrees round the circle from where we enter to the exit, 1..360. exit: its number or -1.
 * The dash counts exits itself: one more than the roads listed before ours. */
static size_t roundabout(uint8_t *o, int left, int travelled, int exit)
{
    int i, before; size_t k = 0;
    if (travelled < 1 || travelled > 360) {
        if (exit < 1) return one(o, PREPARE_ROUND, 0);
        travelled = exit <= 3 ? exit * 90 : exit * 360 / (exit + 1);     /* a guess, evenly spread */
    }
    o[k++] = left ? ROUND_L : ROUND_R;
    o[k++] = direction(left ? 180 - travelled : 180 + travelled);
    o[k++] = BACK;
    before = exit > 1 ? exit - 1 : 0;
    for (i = 1; i <= before && k < DN_RGI; i++) {
        int a = travelled * i / (before + 1); uint8_t d = direction(left ? 180 - a : 180 + a);
        if (d != o[1] && d != o[k - 1]) o[k++] = d;                       /* two in one step cannot be drawn */
    }
    return k;
}

static size_t carplay_rgi(const struct dn_state *s, const struct dn_step *t, uint8_t *o)
{
    int left = t->has_side ? t->left : s->left, travelled = 0;
    if (t->type >= 28 && t->type <= 46) {
        /* taken as 0 = ahead, clockwise positive: to be proven with a real phone (NOTES, "Angles") */
        if (t->has_angle && t->angle >= -180 && t->angle <= 180) {
            travelled = left ? (t->angle + 180) : (180 - t->angle);
            if (travelled <= 0) travelled = 360;
        }
        return roundabout(o, left, travelled, t->type - 27);
    }
    switch (t->type) {
    case 1: case 20: return one(o, TURN, LEFT);
    case 2: case 21: return one(o, TURN, RIGHT);
    case 3: return one(o, TURN, AHEAD);
    case 4: case 18: case 26: return uturn(o, left);
    case 6: return one(o, PREPARE_ROUND, 0);
    case 7: return one(o, TURN, left ? LEFT : RIGHT);
    case 8: return leave(o, left);
    case 10: case 12: case 24: case 25: case 27: o[0] = ARRIVED; return 1;
    case 13: case 52: return fork_to(o, 1);
    case 14: case 53: return fork_to(o, 0);
    case 19: return roundabout(o, left, 360, -1);
    case 22: return leave(o, 1);
    case 23: return leave(o, 0);
    case 47: return one(o, TURN, SHARP_L);
    case 48: return one(o, TURN, SHARP_R);
    case 49: return one(o, TURN, HALF_L);
    case 50: return one(o, TURN, HALF_R);
    default: return one(o, FOLLOW, NO_DIR);
    }
}

static size_t android_rgi(const struct dn_state *s, uint8_t *o)
{
    switch (s->aa_type) {
    case 3: case 25: return fork_to(o, 1);
    case 4: case 26: return fork_to(o, 0);
    case 5: case 13: case 27: return one(o, TURN, HALF_L);
    case 6: case 14: case 28: return one(o, TURN, HALF_R);
    case 7: case 15: return one(o, TURN, LEFT);
    case 8: case 16: return one(o, TURN, RIGHT);
    case 9: case 17: return one(o, TURN, SHARP_L);
    case 10: case 18: return one(o, TURN, SHARP_R);
    case 11: case 19: return one(o, UTURN, LEFT);
    case 12: case 20: return one(o, UTURN, RIGHT);
    case 21: case 23: return leave(o, 1);
    case 22: case 24: return leave(o, 0);
    case 30: return one(o, PREPARE_ROUND, 0);
    case 31: return one(o, TURN, s->left ? LEFT : RIGHT);
    case 32: case 33: return roundabout(o, 1, s->aa_angle, s->aa_exit);
    case 34: case 35: return roundabout(o, s->modern ? 0 : s->left, s->aa_angle, s->aa_exit);
    case 36: return one(o, TURN, AHEAD);
    case 39: case 40: case 41: case 42: o[0] = ARRIVED; return 1;
    default: return one(o, FOLLOW, NO_DIR);
    }
}

static const struct dn_step *next(const struct dn_state *s)
{
    const struct dn_step *t = &s->step[s->current % DN_STEPS];
    return s->source == DN_CARPLAY && s->has_current && t->used && t->index == s->current ? t : NULL;
}

size_t dn_rgi(const struct dn_state *s, uint8_t o[DN_RGI])
{
    const struct dn_step *t = next(s);
    switch (s->phase) {
    case DN_LOADING: return one(o, CALCULATING, 0);
    case DN_REROUTING: return one(o, RECALCULATING, 0);
    case DN_ARRIVED: o[0] = ARRIVED; return 1;
    case DN_ACTIVE: break;
    default: return 0;
    }
    if (t) return carplay_rgi(s, t, o);
    if (s->source == DN_ANDROID && s->aa_type >= 0) return android_rgi(s, o);
    return one(o, FOLLOW, NO_DIR);
}

/* Steps the eye can use; also keeps the dash from being written for every metre. */
static long calm(int64_t m)
{ long v = (long)m, r; if (m < 0) return -1; r = v < 100 ? 10 : v < 1000 ? 50 : v < 10000 ? 100 : 1000; return (v + r / 2) / r * r; }

size_t dn_record(const struct dn_state *s, char *out, size_t cap)
{
    static const char *const source[] = {"none", "carplay", "android"};
    static const char *const phase[] = {"none", "active", "loading", "rerouting", "arrived"};
    uint8_t g[DN_RGI]; char list[DN_RGI * 4 + 1] = ""; size_t k = dn_rgi(s, g), i, at = 0; int n;
    const struct dn_step *t = next(s); int on = s->phase != DN_NONE;
    const char *street = !on ? "" : t ? (t->road[0] ? t->road : t->text) : s->aa_road;
    int live = s->phase == DN_ACTIVE;
    if (!out || !cap) return 0;
    for (i = 0; i < k; i++) at += (size_t)snprintf(list + at, sizeof list - at, "%s%u", i ? "," : "", g[i]);
    /* raw: what the phone said about the turn, for the first runs in the car */
    n = snprintf(out, cap, "nav=1\nsource=%s\nstate=%s\nrgi=%s\nstreet=%s\nroad=%s\nturn_m=%ld\nend_m=%ld\nleft_min=%ld\nraw=%d,%d,%d,%d\n",
        source[s->source], phase[s->phase], list, street, on ? s->road : "",
        live ? calm(s->to_turn) : -1L, on ? calm(s->to_end) : -1L, on && s->time_left >= 0 ? (long)((s->time_left + 59) / 60) : -1L,
        t ? t->type : s->aa_type, t ? (t->has_side ? t->left : -1) : -1, t ? (t->has_angle ? t->angle : -999) : s->aa_angle,
        t ? t->arms : s->aa_exit);
    if (n < 0 || (size_t)n >= cap) { out[0] = 0; return 0; }
    return (size_t)n;
}

static int put(const char *path, unsigned beat, const char *record)
{
    FILE *f = fopen(path, "wb"); int bad;
    if (!f) return -1;
    bad = fprintf(f, "beat=%u\n%send=%u\n", beat, record, beat) < 0;
    if (fclose(f)) bad = 1;
    return bad ? -1 : 0;
}

/* The QNX memory folder may refuse a rename; then the file is written in place, and the reader
 * tells a half-written one by its first and last numbers. */
int dn_write(const char *path, unsigned beat, const char *record)
{
    char side[256]; int n = snprintf(side, sizeof side, "%s.new", path);
    if (n < 0 || (size_t)n >= sizeof side) return -1;
    if (!put(side, beat, record) && !rename(side, path)) return 0;
    remove(side);
    return put(path, beat, record);
}

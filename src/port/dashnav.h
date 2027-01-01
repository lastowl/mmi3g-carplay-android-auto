/* Turns the phone's turn-by-turn messages into a small text record for the menus' side.
 * Own code; written from message facts, nothing copied. No allocation, no globals. */
#ifndef DASHNAV_H
#define DASHNAV_H
#include <stddef.h>
#include <stdint.h>

#define DN_TEXT   96            /* street names, with the closing zero; Audi's driver cuts at 97 bytes */
#define DN_STEPS  256           /* CarPlay sends the whole list of manoeuvres ahead of time */
#define DN_ARMS   8
#define DN_RGI    16            /* Audi allows 32 */
#define DN_RECORD 1024

enum dn_source { DN_NOBODY, DN_CARPLAY, DN_ANDROID };
enum dn_phase  { DN_NONE, DN_ACTIVE, DN_LOADING, DN_REROUTING, DN_ARRIVED };

struct dn_step {
    uint16_t index; uint8_t used, type, has_side, left, has_angle, arms;
    int16_t angle, arm[DN_ARMS];
    char road[DN_TEXT], text[DN_TEXT];
};
struct dn_state {
    enum dn_source source; enum dn_phase phase;
    int left_default;                       /* 1: drives on the left (UK) */
    int left;                               /* last side the phone told us, else left_default */
    char road[DN_TEXT];                     /* the road we are on */
    int64_t to_turn, to_end, time_left;     /* metres, metres, seconds; -1 unknown */
    int has_current; uint16_t current;      /* CarPlay: index of the next manoeuvre */
    int modern;                             /* Android: 0x8006/0x8007 seen, older messages ignored */
    int aa_type, aa_exit, aa_angle;         /* Android: next manoeuvre; type -1 = none */
    char aa_road[DN_TEXT];
    struct dn_step step[DN_STEPS];
};

void dn_init(struct dn_state *s, int left_hand_traffic);
/* the phone left, or its navigation ended: the next record says state=none */
void dn_reset(struct dn_state *s);
/* One iAP2 control message, body only (after the 6 header bytes). Ids 0x5201 and 0x5202.
 * Returns 1 taken, 0 not ours, -1 malformed: then the state is as it was. */
int dn_iap2(struct dn_state *s, unsigned id, const uint8_t *body, size_t n);
/* One Android Auto message of the navigation channel, body only (after the 2 id bytes). Same results. */
int dn_android(struct dn_state *s, unsigned id, const uint8_t *body, size_t n);
/* Audi's arrow bytes for the present state. Returns their number, 0 when there is nothing to show. */
size_t dn_rgi(const struct dn_state *s, uint8_t out[DN_RGI]);
/* The record without its counter. Same text = nothing new. Returns the length, 0 if it does not fit. */
size_t dn_record(const struct dn_state *s, char *out, size_t cap);
/* Writes "beat=N", the record and "end=N": a reader takes the file only when both numbers are there
 * and equal. Call on every change and at least every 2 s while guidance is on. 0 or -1. */
int dn_write(const char *path, unsigned beat, const char *record);
#endif

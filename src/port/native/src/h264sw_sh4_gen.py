#!/usr/bin/env python3
"""Writes h264sw_sh4.S: the three half-pixel filters of h264sw.c for the SH-4A. SPDX-License-Identifier: MIT
Two pixels per register, 16 bits each. A packed value is one exact 32-bit sum hi*65536+lo; only before a mask must both halves be
positive. A result with bits above 255 (or below zero) goes to a slow path that adds the bias back and uses the clipping table.
  void mmi_fh(d, ds, s, ss, w, h), mmi_fv(same); int mmi_fhv(same): 1 = not done (extreme values), the C version must do it.
The arithmetic decoder as well: h264_bin, h264_resid, h264_resid8, the same results as the C versions in h264sw.c (cabac() below)."""
o=[];lab=0
def e(*l):
    for x in l:o.append('\t'+x)
def L(n):o.append(n+':')
def new(p):
    global lab;lab+=1;return '.L%s%d'%(p,lab)
R=lambda n:'r%d'%n
SAVE=[8,9,10,11,12,13,14]
def push():
    for r in SAVE:e('mov.l r%d,@-r15'%r)
    e('sts.l pr,@-r15')
def pop():
    e('lds.l @r15+,pr')
    for r in reversed(SAVE):e('mov.l @r15+,r%d'%r)
lits=[]
def const(r,v):
    k=new('k');lits.append((k,v));e('mov.l %s,%s'%(k,r))
def pool():
    global lits
    e('.align 2')
    for k,v in lits:L(k);e('.long '+v)
    lits=[]
def stub(name,back,a,b,off,slow):
    L(name)
    if off:e('add #%d,r4'%off)
    e('mov.l %s,@-r15'%a,'bsr %s'%slow,'mov.l %s,@-r15'%b)
    if off:e('add #-%d,r4'%off)
    e('bra %s'%back,'nop')
def slow(name,bias,mask,cl):
    e('.align 5');L(name)
    e('mov.l r1,@-r15','mov.l r2,@-r15','mov.l r3,@-r15');const('r2',cl)
    for at,b0 in ((16,0),(12,1)):
        e('mov.l @(%d,r15),r1'%at);const('r0',bias);e('add r0,r1');const('r0',mask)
        e('and r0,r1','extu.w r1,r0','mov.b @(r0,r2),r3','mov r3,r0','mov.b r0,@(%d,r4)'%b0,'shlr16 r1','mov r1,r0','mov.b @(r0,r2),r3','mov r3,r0','mov.b r0,@(%d,r4)'%(b0+2))
    e('mov.l @r15+,r3','mov.l @r15+,r2','mov.l @r15+,r1','rts','add #8,r15');pool()
def tap(a,b,c,x,f,g,T,K,sh):  # a := a-5b+20c+20x-5f+g + K >> 5
    e('mov %s,%s'%(c,T),'add %s,%s'%(x,T),'shll2 '+T,'sub %s,%s'%(b,T),'sub %s,%s'%(f,T),'add %s,%s'%(g,a),'add %s,%s'%(T,a),'shll2 '+T,'add %s,%s'%(T,a),'add %s,%s'%(K,a))
    if sh:e('shld %s,%s'%(sh,a))
def split(lo,hi,q,mff):
    e('movua.l @%s,r0'%q,'add #2,'+q,'mov r0,'+lo,'and %s,%s'%(mff,lo),'shlr8 r0','and %s,r0'%mff,'mov r0,'+hi)
def out(a,b,T,Mt,mff,st,dst):
    e('mov %s,%s'%(a,T),'or %s,%s'%(b,T),'tst %s,%s'%(Mt,T),'bf '+st)
    e('and %s,%s'%(mff,a),'and %s,%s'%(mff,b),'shll8 '+b,'or %s,%s'%(b,a),'mov.l %s,%s'%(a,dst))

def horiz(w,two):
    """one row loop for width w. two: first step of the diagonal filter (all sums kept, 32 bytes a line, bias added)"""
    p,q,T,K,mff,Mt,SH='r4','r6','r12','r13','r14','r5','r7'
    n=w//4;row=new('row');end=new('end');A,B,C,E='r1','r2','r3','r11';F,G,I='r8','r9','r10';st=[]
    body=len(o);e('.align 5');L(row)
    split(A,B,q,mff);split(C,E,q,mff)
    for k in range(n):
        split(F,G,q,mff);tap(A,B,C,E,F,G,T,K,None if two else SH)
        e('movua.l @%s,r0'%q,'add #2,'+q,'mov r0,'+I,'and %s,%s'%(mff,I),'shlr8 r0')
        tap(B,C,E,F,G,I,T,K,None if two else SH)
        e('and %s,r0'%mff,'mov r0,'+E)
        if two:e('and %s,%s'%(A,Mt),'and %s,%s'%(B,Mt),'mov.l %s,@(%d,%s)'%(A,8*k,p),'mov.l %s,@(%d,%s)'%(B,8*k+4,p))
        else:
            s,b=new('s'),new('b');out(A,B,T,Mt,mff,s,'@(%d,%s)'%(4*k,p));L(b);st.append((s,b,A,B,4*k))
        A,B,C,F,G,I=F,G,I,A,B,C
    if two:e('add #32,'+p,'mov.l @(0,r15),r0','dt '+SH,'bt/s '+end,'add r0,'+q,'bra '+row,'nop')
    else:e('mov.l @(0,r15),r0','add r0,'+p,'mov.l @(4,r15),r0','add r0,'+q,'mov.l @(8,r15),r0','dt r0','bt/s '+end,'mov.l r0,@(8,r15)','bra '+row,'nop')
    code=o[body:];del o[body:]
    # the slow stubs of the first half stand before the loop, the others behind it: a short branch reaches 256 bytes
    entry=new('w')
    for s in st[:len(st)//2]:stub(s[0],s[1],s[2],s[3],s[4],'slow5')
    L(entry);o.extend(code)
    behind=[(s[0],s[1],s[2],s[3],s[4],'slow5') for s in st[len(st)//2:]]
    return entry,end,behind

def widths(name,two,end_all):
    """dispatch on w in r0"""
    ent={};tail=[]
    jump=len(o)
    parts={}
    for w in (16,8,4):
        save=o[:];del o[:]
        en,end,beh=horiz(w,two)
        for b in beh:stub(*b)
        L(end);e('bra '+end_all,'nop')
        parts[w]=(en,o[:]);o[:]=save
    for w in (16,8):
        n=new('n');e('cmp/eq #%d,r0'%w,'bf '+n,'bra '+parts[w][0],'nop');L(n)
    e('bra '+parts[4][0],'nop')
    for w in (16,8,4):o.extend(parts[w][1])

def func(n):e('.align 5','.global _%s'%n if 0 else '.global %s'%n,'.type %s,@function'%n);L(n)

def fh():
    func('mmi_fh');push()
    e('mov.l @(32,r15),r0','mov.l @(36,r15),r1','add #-12,r15','mov.l r5,@(0,r15)','mov.l r1,@(8,r15)','add #-4,r7','sub r0,r7','mov.l r7,@(4,r15)','add #-2,r6')
    const('r13','0x00100010');const('r14','0x00ff00ff');const('r5','0x07000700');e('mov #-5,r7')
    end=new('fin');e('bra 1f','nop');pool();L('1');widths('fh',0,end)
    L(end);e('add #12,r15');pop();e('rts','nop')

ROT=['r1','r2','r3','r8','r9','r10']
def strip_loop(row,exit_,near=None):
    """six rows, the registers change roles, so nothing is moved"""
    top=new('l');L(top)
    for k in range(6):row([ROT[(k+i)%6] for i in range(6)],k)
    e('bra '+top,'nop')

def fv():
    T,K,mff,Mt,SH='r11','r12','r13','r14','r5'
    func('mmi_fv');push()
    # frame: 0 w, 4 d of the last line, 8 s-2ss, 12 ss, 16 h
    e('mov.l @(32,r15),r0','mov.l @(36,r15),r1','add #-20,r15','mov.l r0,@(0,r15)','mov.l r1,@(16,r15)','mov.l r7,@(12,r15)','sub r7,r6','sub r7,r6','mov.l r6,@(8,r15)',
      'add #-1,r1','mul.l r1,r5','sts macl,r0','add r0,r4','mov.l r4,@(4,r15)','neg r5,r0','lds r0,macl')
    const(K,'0x00100010');const(mff,'0x00ff00ff');const(Mt,'0x07000700');e('mov #-5,'+SH)
    strip=new('strip');e('bra '+strip,'nop');pool();e('.align 5');L(strip)
    e('mov.l @(4,r15),r0','lds r0,mach','mov.l @(8,r15),r6','mov.l @(12,r15),r7','mov.l @(16,r15),r4','mov #-1,r0','mov.l r0,@-r15')
    for i in range(5):e('movua.l @r6,r0','add r7,r6','and %s,r0'%mff,'mov r0,'+ROT[i])
    doneA=new('da')
    def rowA(r,k):
        a,b,c,x,f,g=r;e('movua.l @r6,r0','add r7,r6','and %s,r0'%mff,'mov r0,'+g);tap(a,b,c,x,f,g,T,K,SH);e('dt r4','bt/s '+doneA,'mov.l %s,@-r15'%a)
    strip_loop(rowA,doneA)
    L(doneA);e('neg r7,r7','add r7,r6','sts mach,r4')
    for i in range(5):e('movua.l @r6,r0','add r7,r6','shlr8 r0','and %s,r0'%mff,'mov r0,'+ROT[i])
    go=new('go');e('bra '+go,'nop');doneB=new('db');st=[(new('s'),new('b')) for _ in range(6)]
    for k in range(3):stub(st[k][0],st[k][1],T,ROT[k],0,'slow5')
    def rowB(r,k):
        a,b,c,x,f,g=r;e('movua.l @r6,r0','add r7,r6','shlr8 r0','and %s,r0'%mff,'mov r0,'+g);tap(a,b,c,x,f,g,T,K,SH)
        e('mov.l @r15+,'+T,'mov %s,r0'%a,'or %s,r0'%T,'tst %s,r0'%Mt,'bf '+st[k][0],'and %s,%s'%(mff,a),'and %s,%s'%(mff,T),'shll8 '+a,'or %s,%s'%(T,a),'mov.l %s,@r4'%a)
        L(st[k][1]);e('mov.l @r15,r0','cmp/pz r0','sts macl,r0','bf/s '+(doneB if k>2 else doneB+'x'),'add r0,r4')
    e('.align 2');L(doneB+'x');e('bra '+doneB,'nop');e('.align 5');L(go);strip_loop(rowB,doneB)
    for k in range(3,6):stub(st[k][0],st[k][1],T,ROT[k],0,'slow5')
    L(doneB);e('add #4,r15','mov.l @(4,r15),r0','add #4,r0','mov.l r0,@(4,r15)','mov.l @(8,r15),r0','add #4,r0','mov.l r0,@(8,r15)','mov.l @(0,r15),r0','add #-4,r0','tst r0,r0','bt/s 9f','mov.l r0,@(0,r15)','bra '+strip,'nop')
    L('9');e('add #20,r15');pop();e('rts','nop')

BETA=17408;K1=26624;K2=29336-K1//4;K3=32-29336//4-2*BETA
pk=lambda k:'0x%08x'%(((k<<16)+k)&0xffffffff)
def fhv():
    func('mmi_fhv');push()
    # frame: 0 step of q (first part), 4 columns left, 8 d of the last line, 12 h, 16 column of sums; 32.. sums, 21 lines of 32 bytes
    F=32+21*32
    e('mov.l @(32,r15),r2','mov.l @(36,r15),r1');const('r0',str(-F));e('add r0,r15','mov.l r1,@(12,r15)','mov.l r2,@(4,r15)','sub r7,r6','sub r7,r6','add #-2,r6','add #-4,r7','sub r2,r7','mov.l r7,@(0,r15)',
      'mov r1,r7','add #5,r7','add #-1,r1','mul.l r1,r5','sts macl,r0','add r0,r4','mov.l r4,@(8,r15)','neg r5,r0','lds r0,macl','mov r15,r4','add #32,r4','mov.l r4,@(16,r15)','mov #-1,r5','mov r2,r0')
    const('r13',pk(BETA));const('r14','0x00ff00ff')
    end=new('fin');e('bra 1f','nop');pool();L('1');widths('fhv',1,end);L(end)
    const('r0','0x40004000');e('and r0,r5','cmp/eq r0,r5','bt 2f');const('r0',str(F));e('add r0,r15','mov #1,r0');pop();e('rts','nop');pool()
    L('2')
    T,k1,k2,m3='r11','r12','r13','r14'
    const(k1,pk(K1));const(k2,pk(K2));const(m3,'0x3fff3fff')
    strip=new('strip');e('bra '+strip,'nop');pool();e('.align 5');L(strip)
    e('mov.l @(8,r15),r0','lds r0,fpul','mov.l @(16,r15),r6','mov.l @(12,r15),r4');const('r7',pk(K3));e('mov #-6,r5','mov #-1,r0','mov.l r0,@-r15')
    e('bra 3f','nop');pool();L('3')
    def tap2(a,b,c,x,f,g):
        e('add %s,%s'%(g,a),'mov %s,%s'%(c,T),'add %s,%s'%(x,T),'mov %s,r0'%b,'add %s,r0'%f,'sub r0,'+a,'add %s,%s'%(k1,a),'shlr2 '+a,'and %s,%s'%(m3,a),'sub r0,'+a,'add %s,%s'%(T,a),'add %s,%s'%(k2,a),'shlr2 '+a,'and %s,%s'%(m3,a),'add %s,%s'%(T,a))
    for i in range(5):e('mov.l @r6,'+ROT[i],'add #32,r6')
    doneA=new('da')
    def rowA(r,k):
        e('mov.l @r6,'+r[5],'add #32,r6');tap2(*r);e('add r7,'+r[0],'shld r5,'+r[0],'dt r4','bt/s '+doneA,'mov.l %s,@-r15'%r[0])
    strip_loop(rowA,doneA)
    L(doneA);e('lds r7,mach');const('r7','0x00ff00ff');const('r5','0x03000300');e('sts fpul,r4','add #-28,r6')
    go=new('go')
    for i in range(5):e('mov.l @r6,'+ROT[i],'add #-32,r6')
    e('bra '+go,'nop');pool();doneB=new('db');st=[(new('s'),new('b')) for _ in range(6)]
    for k in range(3):stub(st[k][0],st[k][1],T,ROT[k],0,'slow6')
    def rowB(r,k):
        a=r[0];e('mov.l @r6,'+r[5],'add #-32,r6');tap2(*r)
        e('sts mach,r0','add r0,'+a,'shlr2 '+a,'shlr2 '+a,'shlr2 '+a,'mov.l @r15+,'+T,'mov %s,r0'%a,'or %s,r0'%T,'tst r5,r0','bf '+st[k][0],'and r7,'+a,'and r7,'+T,'shll8 '+a,'or %s,%s'%(T,a),'mov.l %s,@r4'%a)
        L(st[k][1]);e('mov.l @r15,r0','cmp/pz r0','sts macl,r0','bf/s '+(doneB if k>2 else doneB+'x'),'add r0,r4')
    L(doneB+'x');e('bra '+doneB,'nop');e('.align 5');L(go);strip_loop(rowB,doneB)
    for k in range(3,6):stub(st[k][0],st[k][1],T,ROT[k],0,'slow6')
    L(doneB);e('add #4,r15','mov.l @(8,r15),r0','add #4,r0','mov.l r0,@(8,r15)','mov.l @(16,r15),r0','add #8,r0','mov.l r0,@(16,r15)','mov.l @(4,r15),r0','add #-4,r0','tst r0,r0','bt/s 9f','mov.l r0,@(4,r15)','bra '+strip,'nop')
    L('9');const('r0',str(F));e('add r0,r15','mov #0,r0');pop();e('rts','nop');pool()
# ---------------------------------------------------------------- arithmetic decoder
# State as in struct CB of h264sw.c: R range (256 to 510), V value, B spare bits; the next byte stays in the struct, only refill() needs it.
# A context holds the offset of its line in the table CT: 4 bytes range of the unlikely value, then the next context after a likely and
# after an unlikely value. Bit 3 of a context is its likely value. CT4 is CT - 4, so that R >> 6 (4 to 7) picks the range directly.
def cabac():
    R,V,B,CTX='r4','r5','r6','r7';ROW,LL,SC='r1','r2','r3';CT4,M6,C255,FP='r8','r9','r10','r11'
    E2,LA,X='r12','r13','r14'                      # which places: last context to ask, distance to "was it the last?", context of that question
    C1,C2,OUT,A='r12','r13','r14','r7'             # how big: context for "more than 1?", for "more still?", the list, the size
    cCC,cBASE,cTABX,cLIM,cRET,cK,cSG,cLA=0,4,8,12,16,20,24,28;FRAME=32     # our own values on the stack, from FP
    late=[]
    def head(n):e('.align 5','.global '+n,'.type %s,@function'%n);L(n)
    # One decision with the context at ctx. Goes to one or zero (give exactly one of them), else straight on. The two rare cases come later (flush)
    def decide(ctx,one=None,zero=None):
        i=new('d');lps,ren,back,cont=i+'l',i+'r',i+'b',i+'c'
        e('mov.w @%s,%s'%(ctx,ROW),'mov %s,r0'%R,'shld %s,r0'%M6,'add %s,%s'%(CT4,ROW),'mov.b @(r0,%s),%s'%(ROW,LL),'extu.b %s,%s'%(LL,LL),'sub %s,%s'%(LL,R))
        e('mov %s,%s'%(R,SC),'shld %s,%s'%(B,SC),'cmp/hi %s,%s'%(V,SC),'bf/s '+lps,'mov.w @(8,%s),r0'%ROW,'mov.w r0,@'+ctx,'cmp/hi %s,%s'%(C255,R),'bf '+ren)
        L(back);e('tst #8,r0','bf '+one if one else 'bt '+zero);L(cont)
        late.append((ctx,lps,ren,back,one or cont,zero or cont))
    def flush():
        for ctx,lps,ren,back,t1,t0 in late:
            L(ren);e('add %s,%s'%(R,R),'add #-1,'+B,'cmp/pz '+B,'bt '+back,'bsr .Lrefill','nop','bra '+back,'nop')       # likely value, range under 256: one shift
            L(lps);e('sub %s,%s'%(SC,V),'mov %s,%s'%(LL,SC),'shlr2 '+SC,'shlr '+SC);const('r0','.Llpsn')                  # the unlikely value
            e('mov.b @(r0,%s),%s'%(SC,SC),'mov.w @(10,%s),r0'%ROW,'mov.w @%s,%s'%(ctx,ROW),'shld %s,%s'%(SC,LL),'mov.w r0,@'+ctx,'sub %s,%s'%(SC,B),'cmp/pz '+B,'bt/s 1f','mov %s,%s'%(LL,R),'bsr .Lrefill','nop')
            L('1');e('mov %s,r0'%ROW,'tst #8,r0','bf 2f','bra '+t1,'nop');L('2');e('bra '+t0,'nop')
        del late[:];pool()
    def enter():
        for r in (8,9,10,11,12,13,14):e('mov.l r%d,@-r15'%r)
        e('sts.l pr,@-r15','add #-%d,r15'%FRAME,'mov r15,'+FP,'mov.l r4,@(%d,%s)'%(cCC,FP),'mov.l r6,@(%d,%s)'%(cBASE,FP),'mov.l r5,@(%d,%s)'%(cK,FP))
        e('mov.l @(24,r4),'+CT4,'mov #-6,'+M6,'mov #-1,'+C255,'add #-4,'+CT4,'extu.b %s,%s'%(C255,C255),'mov.l @(4,r4),'+V,'mov.l @(8,r4),'+B,'mov.l @r4,'+R)
    def leave(out):                                 # r0 = what we return
        e('mov.l @(%d,%s),%s'%(cCC,FP,ROW),'mov.l %s,@%s'%(R,ROW),'mov.l %s,@(4,%s)'%(V,ROW),'mov.l %s,@(8,%s)'%(B,ROW))
        if out:e('mov.l %s,@(20,%s)'%(OUT,ROW))
        e('add #%d,r15'%FRAME,'lds.l @r15+,pr')
        for r in (14,13,12,11,10,9):e('mov.l @r15+,r%d'%r)
        e('rts','mov.l @r15+,r8')
    # How big are the coefficients found? The places lie on the stack, the last one on top. eight: an 8x8 block
    def levels(eight,p):
        coef,sign,sback,sfill,store,gt1,c2top,c2done=[p+x for x in ('coef','sign','sback','sfill','store','gt1','c2top','c2done')]
        e('mov.l @r15,r0')                                                                            # on top lies the last place. If that is the first one, it is the only one: we return 1
        if eight:e('mov %s,%s'%(E2,ROW),'add #-62,'+ROW)
        else:e('mov.l @(%d,%s),%s'%(cSG,FP,ROW))
        e('cmp/eq r0,'+ROW,'mov.l @(%d,%s),r0'%(cK,FP),'movt '+LL,'mov.l @(8,r0),'+C1,'mov.l %s,@(%d,%s)'%(LL,cRET,FP))
        e('mov %s,%s'%(C1,C2),'add #10,'+C2,'add #2,'+C1,'mov %s,r0'%C1,'add #6,r0','mov.l r0,@(%d,%s)'%(cLIM,FP),'mov.l @(%d,%s),r0'%(cCC,FP),'mov.l @(20,r0),'+OUT)
        L(coef);decide(C1,one=gt1)
        e('mov.l @(%d,%s),r0'%(cLIM,FP),'cmp/eq r0,'+C1,'bt/s '+sign,'mov #1,'+A,'add #2,'+C1)
        L(sign);e('add #-1,'+B,'cmp/pz '+B,'bf '+sfill)                                               # plus or minus
        L(sback);e('mov %s,%s'%(R,SC),'shld %s,%s'%(B,SC),'cmp/hs %s,%s'%(SC,V),'bf '+store,'sub %s,%s'%(SC,V),'neg %s,%s'%(A,A))
        L(store);e('mov.l @r15+,r0','mov.l @(%d,%s),%s'%(cTABX,FP,ROW),'shll2 r0' if eight else 'add r0,r0','mov.l @(r0,%s),%s'%(ROW,LL),'mov.l @(%d,%s),%s'%(cBASE,FP,ROW))
        e('swap.w %s,r0'%LL,'extu.w r0,r0','mul.l r0,'+A,'extu.w %s,%s'%(LL,LL),'add %s,%s'%(ROW,LL),'sts macl,r0')
        if eight:e('add #2,r0','shlr2 r0')
        e('shll16 r0','or %s,r0'%LL,'mov.l r0,@'+OUT,'cmp/eq r15,'+FP,'bf/s '+coef,'add #4,'+OUT)
        e('mov.l @(%d,%s),r0'%(cRET,FP),'neg r0,r0','add #2,r0');leave(1)
        L(sfill);e('bsr .Lrefill','nop','bra '+sback,'nop');flush()
        L(gt1);e('mov #2,'+A);L(c2top);decide(C2,zero=c2done)
        e('add #1,'+A,'mov %s,r0'%A,'cmp/eq #15,r0','bf '+c2top,'mov #0,'+ROW)                       # 15 or more: the rest comes without contexts. First how many bits
        L('3');e('add #-1,'+B,'cmp/pz '+B,'bt 4f','bsr .Lrefill','nop')
        L('4');e('mov %s,%s'%(R,SC),'shld %s,%s'%(B,SC),'cmp/hs %s,%s'%(SC,V),'bf 5f','sub %s,%s'%(SC,V),'mov %s,r0'%ROW,'cmp/eq #20,r0','bt 5f','bra 3b','add #1,'+ROW)
        L('5');e('mov #1,'+A)
        L('6');e('tst %s,%s'%(ROW,ROW),'bt 8f','add #-1,'+ROW,'add #-1,'+B,'cmp/pz '+B,'bt 7f','bsr .Lrefill','nop')
        L('7');e('mov %s,%s'%(R,SC),'shld %s,%s'%(B,SC),'cmp/hs %s,%s'%(SC,V),'bf/s 6b','add %s,%s'%(A,A),'sub %s,%s'%(SC,V),'bra 6b','add #1,'+A)
        L('8');e('add #14,'+A)
        L(c2done);e('mov.l @(%d,%s),r0'%(cK,FP),'mov.l @(8,r0),'+C1,'mov.l @(20,r0),r0','mov.l %s,@(%d,%s)'%(C1,cLIM,FP),'add %s,r0'%C1,'cmp/eq r0,'+C2,'bt 9f','add #2,'+C2)
        L('9');e('bra '+sign,'nop');flush()

    e('.section .rodata','.align 2');L('.Llpsn');e('.byte 6,5,4,4,3,3,3,3,2,2,2,2,2,2,2,2,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1','.text')
    # int h264_bin(CB *c, u16 *ctx): one decision, 0 or 1. Nothing but r0 to r7
    head('h264_bin')
    e('mov.w @r5,r3','mov.l @(24,r4),r2','mov.l @r4,r1','add r3,r2','mov r1,r0','mov #-6,r6','shld r6,r0','and #3,r0','mov.b @(r0,r2),r0','mov.l @(8,r4),r6','extu.b r0,r0','sub r0,r1')
    e('mov r1,r7','shld r6,r7','mov.l @(4,r4),r3','cmp/hi r3,r7','bf .Lblps','mov.w @(4,r2),r0','mov.w .Lbk255,r7','cmp/hi r7,r1','bf/s .Lbren','mov.w r0,@r5','mov.l r1,@r4')
    L('.Lbret');e('shlr2 r0','shlr r0','rts','and #1,r0')
    L('.Lbren');e('add r1,r1','add #-1,r6','mov.l r1,@r4','cmp/pz r6','bt/s .Lbret','mov.l r6,@(8,r4)')
    L('.Lbfill');e('add #16,r6','mov.l @(12,r4),r2','shll16 r3','mov.l r6,@(8,r4)','mov.b @r2+,r1','extu.b r1,r1','shll8 r1','or r1,r3','mov.b @r2+,r1','extu.b r1,r1','or r1,r3','mov.l r2,@(12,r4)','bra .Lbret','mov.l r3,@(4,r4)')
    L('.Lblps');e('sub r7,r3','mov r0,r1','shlr2 r0','shlr r0');const('r7','.Llpsn')
    e('mov.b @(r0,r7),r7','mov.w @(6,r2),r0','mov.w @r5,r2','shld r7,r1','mov.w r0,@r5','sub r7,r6','mov.l r1,@r4','mov.l r3,@(4,r4)','mov.l r6,@(8,r4)','mov r2,r0','xor #8,r0','cmp/pz r6','bt .Lbret','bra .Lbfill','nop')
    e('.align 1');L('.Lbk255');e('.word 255');pool()
    # two more bytes. Only LL and SC change
    L('.Lrefill');e('mov.l @(%d,%s),%s'%(cCC,FP,LL),'shll16 '+V,'mov.l @(12,%s),%s'%(LL,LL),'add #16,'+B,'mov.b @%s+,%s'%(LL,SC),'extu.b %s,%s'%(SC,SC),'shll8 '+SC,'or %s,%s'%(SC,V))
    e('mov.b @%s+,%s'%(LL,SC),'extu.b %s,%s'%(SC,SC),'or %s,%s'%(SC,V),'mov.l @(%d,%s),%s'%(cCC,FP,SC),'rts','mov.l %s,@(12,%s)'%(LL,SC))

    # int h264_resid(CB *c, const RC *k, u32 base, u16 *flag): one block of coefficients. flag: context of its "coded" flag, 0 = it has none, the block is there.
    # Adds to the list at c->out: place | value << 16. Returns 0 = nothing, 1 = only the first coefficient, 2 = more.
    # Most blocks are not there: that answer needs r0 to r3 only and nothing on the stack
    head('h264_resid')
    e('tst r7,r7','bt .Lr4body','mov.w @r7,r3','mov.l @(24,r4),r2','mov.l @r4,r1','add r3,r2','mov r1,r0','mov #-6,r3','shld r3,r0','and #3,r0','mov.b @(r0,r2),r0','mov.l @(8,r4),r3','extu.b r0,r0','sub r0,r1')
    e('mov r1,r0','shld r3,r0','mov.l @(4,r4),r3','cmp/hi r3,r0','bf .Lr4lps','mov.w @(4,r2),r0','mov.w .Lrk255,r3','cmp/hi r3,r1','bf/s .Lr4ren','mov.w r0,@r7','tst #8,r0','mov.l r1,@r4','bf .Lr4body','rts','mov #0,r0')
    L('.Lr4ren');e('add r1,r1','mov.l @(8,r4),r3','mov.l r1,@r4','add #-1,r3','cmp/pz r3','bt/s 1f','mov.l r3,@(8,r4)','add #16,r3','mov.l @(12,r4),r2','mov.l r3,@(8,r4)','mov.l @(4,r4),r3','shll16 r3')
    e('mov.b @r2+,r1','extu.b r1,r1','shll8 r1','or r1,r3','mov.b @r2+,r1','extu.b r1,r1','or r1,r3','mov.l r2,@(12,r4)','mov.l r3,@(4,r4)')
    L('1');e('tst #8,r0','bf .Lr4body','rts','mov #0,r0')
    L('.Lr4lps');e('sub r0,r3','mov.l @r4,r0','mov.l r3,@(4,r4)','sub r1,r0','mov r0,r1','shlr2 r0','shlr r0');const('r3','.Llpsn')          # the unlikely value: r0 = range of it
    e('mov.b @(r0,r3),r3','mov.w @(6,r2),r0','mov.w @r7,r2','shld r3,r1','mov.w r0,@r7','mov.l @(8,r4),r0','mov.l r1,@r4','sub r3,r0','cmp/pz r0','bt/s 2f','mov.l r0,@(8,r4)')
    e('add #16,r0','mov.l @(12,r4),r1','mov.l r0,@(8,r4)','mov.l @(4,r4),r3','shll16 r3','mov.b @r1+,r0','extu.b r0,r0','shll8 r0','or r0,r3','mov.b @r1+,r0','extu.b r0,r0','or r0,r3','mov.l r1,@(12,r4)','mov.l r3,@(4,r4)')
    L('2');e('mov r2,r0','tst #8,r0','bt .Lr4body','rts','mov #0,r0','.align 1');L('.Lrk255');e('.word 255');pool()
    L('.Lr4body');enter()
    e('mov.l @(%d,%s),%s'%(cK,FP,ROW),'mov.l @%s,%s'%(ROW,CTX),'mov.l @(16,%s),%s'%(ROW,E2),'mov.l @(4,%s),%s'%(ROW,LA),'mov.l @(12,%s),r0'%ROW,'add %s,%s'%(CTX,E2),'mov.l %s,@(%d,%s)'%(CTX,cSG,FP))
    e('mov %s,%s'%(CTX,LL),'add #-2,'+E2,'add %s,%s'%(LL,LL),'sub %s,r0'%LL,'mov.l r0,@(%d,%s)'%(cTABX,FP))
    L('.Lr4top');decide(CTX,one='.Lr4one')                                                # is there a coefficient at this place?
    L('.Lr4next');e('cmp/eq %s,%s'%(CTX,E2),'bf/s .Lr4top','add #2,'+CTX,'bra .Lr4lev','mov.l %s,@-r15'%CTX);flush()      # the last place needs no question
    L('.Lr4one');e('mov.l %s,@-r15'%CTX,'mov %s,%s'%(CTX,X),'add %s,%s'%(LA,X));decide(X,zero='.Lr4next');e('bra .Lr4lev','nop');flush()      # yes. Was it the last one?
    L('.Lr4lev');levels(0,'.Lr4')

    # int h264_resid8(CB *c, const RC *k, u32 base): an 8x8 block. Its contexts are looked up: k->end points to 63 offsets for "is there one here?",
    # and 64 further on to those for "was it the last?"
    head('h264_resid8');enter()
    e('mov.l @(%d,%s),%s'%(cK,FP,ROW),'mov.l @(16,%s),%s'%(ROW,CTX),'mov.l @%s,r0'%ROW,'mov.l r0,@(%d,%s)'%(cSG,FP),'mov.l @(4,%s),r0'%ROW,'mov.l r0,@(%d,%s)'%(cLA,FP),'mov.l @(12,%s),r0'%ROW)
    e('mov %s,%s'%(CTX,E2),'add #63,'+E2,'mov %s,%s'%(CTX,LL),'add #1,'+LL,'shll2 '+LL,'sub %s,r0'%LL,'mov.l r0,@(%d,%s)'%(cTABX,FP))
    L('.Lr8top');e('mov.b @%s+,r0'%CTX,'mov.l @(%d,%s),%s'%(cSG,FP,X),'add r0,'+X);decide(X,one='.Lr8one')
    L('.Lr8next');e('cmp/eq %s,%s'%(CTX,E2),'bf .Lr8top','add #1,'+CTX,'bra .Lr8lev','mov.l %s,@-r15'%CTX);flush()
    L('.Lr8one');e('mov.l %s,@-r15'%CTX,'mov #63,r0','mov.b @(r0,%s),r0'%CTX,'mov.l @(%d,%s),%s'%(cLA,FP,X),'add r0,'+X);decide(X,zero='.Lr8next');e('bra .Lr8lev','nop');flush()
    L('.Lr8lev');levels(1,'.Lr8')
o.append('/* written by gen_mc.py, do not edit. SPDX-License-Identifier: MIT */');e('.text')
slow('slow5','0x00500050','0x07ff07ff','mmi_h264_cliptab+4352-80');fh();fv();fhv();slow('slow6','0x00a000a0','0x03ff03ff','mmi_h264_cliptab+4352-160')
cabac()
e('.section .note.GNU-stack,"",@progbits');print('\n'.join(o))

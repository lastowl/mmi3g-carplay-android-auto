#!/usr/bin/env python3
"""make_patch.py LSD.JXE CONVERTED_FOLDER PATCHED.jar OUR.jar OUT : the file menupatch uses on the MMI. Holds our own classes whole, and of Audi's classes only what we add."""
import struct,sys,zipfile,zlib,difflib
j=open(sys.argv[1],'rb').read(); n=30+struct.unpack_from('<H',j,26)[0]+struct.unpack_from('<H',j,28)[0]; size=struct.unpack_from('<I',j,18)[0]; rom=j[n:n+size]
u=lambda v:struct.pack('>I',v)
def delta(a,b):
    K=6; idx={}
    for i in range(len(a)-K+1): idx.setdefault(a[i:i+K],[]).append(i)
    ops=[];i=0;cur=bytearray();near=0
    while i<len(b):
        best=0;bp=0
        for p in sorted(idx.get(b[i:i+K],[]),key=lambda p:abs(p-near))[:200]:
            k=K
            while i+k<len(b) and p+k<len(a) and a[p+k]==b[i+k]: k+=1
            if k>best: best,bp=k,p
        if best>=K:
            if cur: ops.append((2,bytes(cur)));cur=bytearray()
            ops.append((1,bp,best));i+=best;near=bp+best
        else: cur.append(b[i]);i+=1
    if cur: ops.append((2,bytes(cur)))
    return ops
out=b'MMIMENU1'+u(size)+u(zlib.crc32(rom)); E=[];lits=[]
for path,ours in((sys.argv[3],0),(sys.argv[4],1)):
    z=zipfile.ZipFile(path)
    for name in sorted(z.namelist()):
        if name.endswith('/') or bool(ours)!=(name.startswith('smartphone/') or 'Smartphone' in name): continue
        b=z.read(name); e=u(len(name))+name.encode()+u(0 if ours else 1)
        if ours: ops=[(2,b)]
        else:
            a=open(f'{sys.argv[2]}/{name}','rb').read(); e+=u(len(a))+u(zlib.crc32(a)); ops=delta(a,b); l=[o[1] for o in ops if o[0]==2]; lits+=l
            print(name.split('/')[-1],'bytes',len(b),'ours',sum(map(len,l)),'pieces',len(l))
        e+=u(len(b))+u(zlib.crc32(b))
        for o in ops: e+=u(1)+u(o[2])+u(o[1]) if o[0]==1 else u(2)+u(len(o[1]))+o[1]
        E.append(e+u(0))
open(sys.argv[5],'wb').write(out+u(len(E))+b''.join(E)); print('classes',len(E),'patch bytes',len(out)+4+sum(map(len,E)))
if len(sys.argv)>6:
    for l in lits: print(len(l),l[:150])

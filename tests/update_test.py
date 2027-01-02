# the update file: good ones, and every way one can be wrong. update_test.py PROGRAM SIGN WORK
import hashlib,os,random,struct,subprocess,sys
prog,sign,w=sys.argv[1:];run=lambda *a:subprocess.run(a,capture_output=True,text=True)
def newkey(n):
    r=run(sign,'new',f'{w}/{n}');assert r.returncode==0,r.stderr;return ''.join(x[2:] for x in r.stdout.strip().split(','))
mine,other=newkey('k1'),newkey('k2');n=0
def make(files,key='k1',head='mmi3g-carplay-android-auto update\nversion 0.9.7\n',lines=None,cut=0,more=b'',magic=b'MMIUPD1\n'):
    t=(head+(lines if lines is not None else ''.join('%s %d %s\n'%(hashlib.sha512(b).hexdigest(),len(b),f) for f,b in files))).encode()
    open(w+'/l','wb').write(t);assert run(sign,'sign',f'{w}/{key}',w+'/l',w+'/s').returncode==0
    b=magic+struct.pack('>I',len(t))+open(w+'/s','rb').read()+t+b''.join(b for _,b in files)+more
    return b[:-cut] if cut else b
def see(b,want,mode='UNPACK',key=None):
    global n;n+=1;d=f'{w}/o{n}';os.mkdir(d);open(w+'/u','wb').write(b)
    r=run(prog,mode,w+'/u',d,key or mine);assert r.returncode==0 and not r.stderr,(r.returncode,r.stderr[-600:]);assert r.stdout.split()[:2]==want.split()[:2],(r.stdout,want)
    return d
good=[('carplay/carplay.sh',b'a'*5),('carplay/entry/x.sh',b''),('carplay/mmi-carplay-live',os.urandom(100001)),('carplay/version.txt',b'0.9.7\r\n'),('run.sh',b'r')]
g=make(good);d=see(g,'0 ok')
for f,b in good:assert open(f'{d}/{f}','rb').read()==b and os.stat(f'{d}/{f}').st_mode&0o777==0o700
see(g,'0 ok','INFO');see(g,'-1 signature',key=other);see(make(good,'k2'),'-1 signature');see(make(good,cut=1),'-1 not_complete');see(make(good,more=b'x'),'-1 not_complete')
see(make(good,magic=b'MMIUPD2\n'),'-1 not_an_update');see(b'','-1 not_an_update');see(g[:80],'-1 not_complete')
bad=bytearray(g);bad[-20000]^=1;see(bytes(bad),'-1 damaged')
for name in('/etc/x','../x','carplay/../x','carplay//x','carplay/.x','mfi/identity.pk8','carplay/a b','carplay/','carplay/$x','lsd/lsd.sh'):see(make(good+[(name,b'1')]),'-1 list')
see(make(good+[good[0]]),'-1 list');see(make(good[1:]),'-1 list')
see(make(good,head='mmi3g-carplay-android-auto update\nversion 0.9.8\n'),'-1 version')
for v in('','..','0.9;x','1.','.1','9'*30):see(make(good,head=f'mmi3g-carplay-android-auto update\nversion {v}\n'),'-1 list')
see(make(good,lines=''.join('%s %d %s\n'%(hashlib.sha512(b).hexdigest(),2**33,f) for f,b in good)),'-1 list')
random.seed(4)
for i in range(300):   # one changed byte in the head or the list is always noticed
    b=bytearray(g);b[random.randrange(76+struct.unpack('>I',g[8:12])[0])]^=1<<random.randrange(8);open(w+'/u','wb').write(b);r=run(prog,'INFO',w+'/u','-',mine);assert r.returncode==0 and r.stdout.startswith('-1'),r
assert run(prog,'newer').returncode==0;print('update file: all passed')

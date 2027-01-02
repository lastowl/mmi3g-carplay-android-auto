# fetching an update through a pretend phone proxy from a pretend GitHub. update_fetch_test.py PROGRAM SIGN WORK
import hashlib,os,re,socket,ssl,struct,subprocess,sys,threading
prog,sign,w=sys.argv[1:];run=lambda *a:subprocess.run(a,capture_output=True,text=True)
subprocess.run(['openssl','req','-x509','-newkey','rsa:2048','-nodes','-keyout',w+'/tk','-out',w+'/tc','-days','2','-subj','/CN=pretend'],check=True,capture_output=True)
r=run(sign,'new',w+'/fk');key=''.join(x[2:] for x in r.stdout.strip().split(','))
def make(v):
    files=[('carplay/carplay.sh',b'a'),('carplay/mmi-carplay-live',os.urandom(300000)),('carplay/version.txt',v.encode()+b'\n'),('run.sh',b'r')]
    t=('mmi3g-carplay-android-auto update\nversion %s\n'%v+''.join('%s %d %s\n'%(hashlib.sha512(b).hexdigest(),len(b),f) for f,b in files)).encode()
    open(w+'/l','wb').write(t);assert run(sign,'sign',w+'/fk',w+'/l',w+'/s').returncode==0
    return b'MMIUPD1\n'+struct.pack('>I',len(t))+open(w+'/s','rb').read()+t+b''.join(b for _,b in files)
S={'file':make('0.9.9'),'cut':0,'mode':''};names=[]
ctx=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);ctx.load_cert_chain(w+'/tc',w+'/tk');ctx.sni_callback=lambda s,n,c:names.append(n)
def serve(c):
    try:
        b=b''
        while b'\r\n\r\n' not in b:b+=c.recv(1)
        host=re.match(rb'CONNECT ([^:]+):443 ',b)[1].decode()
        if S['mode']=='refuse':c.sendall(b'HTTP/1.1 503 Service Unavailable\r\n\r\n');c.close();return
        c.sendall(b'HTTP/1.1 200 OK\r\n\r\n')
        if S['mode']=='notls':c.sendall(b'hello there, not TLS at all\n'*9);c.close();return
        t=ctx.wrap_socket(c,server_side=True);assert names[-1]==host
        q=b''
        while b'\r\n\r\n' not in q:q+=t.recv(4096)
        q=q.decode()
        if host=='github.com':
            if S['mode']=='none':t.sendall(b'HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n')
            elif S['mode']=='loop':t.sendall(b'HTTP/1.1 302 F\r\nLocation: https://github.com/again\r\n\r\n')
            elif S['mode']=='plain':t.sendall(b'HTTP/1.1 302 F\r\nLocation: http://github.com/again\r\n\r\n')
            else:t.sendall(b'HTTP/1.1 302 Found\r\nlocation: https://release-assets.githubusercontent.com/x?'+b'q'*900+b'\r\n\r\n')
        else:
            a,z=re.search(r'Range: bytes=(\d+)-(\d*)',q).groups();a=int(a);z=min(int(z or 1e12)+1,len(S['file']));body=S['file'][a:z];S['from']=a
            t.sendall(b'HTTP/1.1 206 P\r\nContent-Range: bytes %d-%d/%d\r\nContent-Length: %d\r\n\r\n'%(a,z-1,len(S['file']),len(body)))
            if S['cut'] and a>0 or S['cut'] and not re.search(r'bytes=\d+-\d',q):body=body[:S['cut']]
            t.sendall(body)
        try:t.unwrap()
        except Exception:pass
        t.close()
    except (OSError,TypeError):pass
l=socket.create_server(('127.0.0.1',0));port=str(l.getsockname()[1])
def loop():
    while True:threading.Thread(target=serve,args=(l.accept()[0],),daemon=True).start()
threading.Thread(target=loop,daemon=True).start()
d=w+'/dl';os.mkdir(d)
def get(want,now='0.9.7',k=key):
    r=run(prog,port,d,now,k);assert r.returncode==0 and not r.stderr and f'got={want}' in r.stdout,(want,r.stdout,r.stderr[-800:]);return r.stdout
ls=lambda:sorted(os.listdir(d))
for m,x in(('none',1),('loop',2),('plain',2),('refuse',2),('notls',2)):S['mode']=m;get(x);assert ls()==[],(m,ls())
S['mode']='';get(1,'0.9.9');get(1,'1.0');assert ls()==[];get(3,k='00'*32);assert ls()==[]
S['cut']=70000;get(2);a=os.path.getsize(d+'/mmi3g-data.part');get(2);assert S['from']==a and os.path.getsize(d+'/mmi3g-data.part')==a+70000
S['cut']=0;get(0);assert S['from']==a+70000 and ls()==['mmi3g-update.bin'] and open(d+'/mmi3g-update.bin','rb').read()==S['file']
assert 'there_already' in get(0);S['file']=make('0.9.10');assert '0.9.10' in get(0) and open(d+'/mmi3g-update.bin','rb').read()==S['file']
b=bytearray(make('0.9.11'));b[-5000]^=1;S['file']=bytes(b);assert 'damaged' in get(3);assert ls()==[]
print('update fetch: all passed')

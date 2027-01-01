# every message of car-mode.sh install, with stand-ins for the MMI's programs (ksh on the Mac)
import subprocess,os,tempfile
t=open(__import__('os').path.dirname(__import__('os').path.abspath(__file__))+'/../card/carplay/car-mode.sh').read()
new=open(__import__('os').path.dirname(__import__('os').path.abspath(__file__))+'/../card/carplay/version.txt').read().strip()
cases=[(None,1,0),(None,0,0),('0.5',1,0),('0.5',0,0),(new,1,1),(new,1,0),(new,0,0),('remove',1,0),('nocert',1,0)]
for old,ok,have in cases:
    mode='install'; nocert='0'
    if old=='nocert': old,nocert=None,'1'
    if old=='remove': mode,old='remove','0.5'
    d=tempfile.mkdtemp();s=d+'/sd';os.makedirs(s+'/carplay/entry')
    open(s+'/carplay/version.txt','w').write(new+'\n');open(s+'/carplay/entry/menu-entry.sh','w').write('exit 0\n')
    prog='''#!/bin/bash
[ "$1" = --notice ] || exit 0
echo "[top right: Version $MMI_VERSION, at most $4 s]" >&2; was=; m=0
while [ $m -lt 3 ]; do if [ -f "$3" ]; then m=0; now=$(cat "$3"); [ "$now" != "$was" ] && { echo "$now" >&2; echo "  --" >&2; was=$now; }; else m=$((m+1)); fi; /bin/sleep 0.05; done
exit 0
'''
    for f in('mmi-carplay-live','libmmi-tlscrypto.so'):open(s+'/carplay/'+f,'w').write(prog)
    if old:open(d+'/complete','w').write(old+'\n')
    open(d+'/car.sh','w').write('case $1 in logs) echo car=%s;; check) exit %d;; install) exit %d;; esac; exit 0\n'%('no_logs' if not old else 'logs_copied',1-have,1-ok))
    x=t
    for a,b in(('/mnt/persistence/smartphone/carplay/complete',d+'/complete'),('/fs/tmpfs/car.sh',d+'/car.sh'),('/fs/tmpfs/car-mode',d+'/w'),('/fs/tmpfs/gps-check',d+'/none'),
      ('pidin -faNA','echo " 55 1 /usr/bin/layermanagerV2 "'),('/dev/shmem/sw_trainname.txt','/dev/null')):
      assert a in x,a; x=x.replace(a,b)
    x=x.replace('sleep 15','sleep 0.3').replace('sleep 20','sleep 0.3').replace('> $W/notice.txt 2>&1','> /dev/null')
    open(d+'/m.sh','w').write(x)
    r=subprocess.run(['ksh',d+'/m.sh',s,mode],capture_output=True,text=True,env=dict(os.environ,NOCERT=nocert))
    assert nocert=='0' or 'certificates are missing' in r.stderr and 'is installed' not in r.stderr
    print('--- in car:',old,'|',mode,'ok' if ok else 'fails','| same files' if have else '');print(r.stderr.strip())

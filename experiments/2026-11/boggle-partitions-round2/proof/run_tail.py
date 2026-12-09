"""Whole-family shards. Exit status, CPU time, and wall time are recorded for each child."""
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path
import os, subprocess, sys, time
exe,dictionary,source,out,njob,nshard=sys.argv[1:]
njob,nshard=int(njob),int(nshard); root=Path(out); jobs=root/'jobs'; logs=root/'logs'
jobs.mkdir(exist_ok=True);logs.mkdir(exist_ok=True)
files=[(jobs/f'{i:03}.txt').open('w') for i in range(nshard)]
sizes=[0]*nshard;bags=[0]*nshard
for i,l in enumerate(open(source)):
    j=i%nshard;files[j].write(l);sizes[j]+=1;bags[j]+=len(l.split())-1
for f in files:f.close()
start=time.monotonic()
def run(i):
    dest=logs/f'{i:03}.out';temp=logs/f'{i:03}.part';beg=time.monotonic()
    with temp.open('w') as f:
        p=subprocess.Popen([exe,dictionary,str(jobs/f'{i:03}.txt'),'1651','group'],stdout=f)
        _,status,r=os.wait4(p.pid,0);p.returncode=os.waitstatus_to_exitcode(status)
    assert p.returncode==0,(i,status)
    vals=temp.read_text().splitlines()[-1].split()
    assert vals[0]=='families' and int(vals[1])==sizes[i] and int(vals[3])==bags[i],(i,vals)
    temp.rename(dest)
    return i,bags[i],r.ru_utime+r.ru_stime,time.monotonic()-beg
print('started',time.time(),sum(bags),'inventories',nshard,'tasks',flush=True)
done=0
with ThreadPoolExecutor(max_workers=njob) as pool, (root/'times.tsv').open('w',buffering=1) as tm:
    for n,job in enumerate(as_completed([pool.submit(run,i) for i in range(nshard)]),1):
        i,b,cpu,wall=job.result();done+=b
        print(i,b,cpu,wall,file=tm)
        if n%8==0 or n==nshard:print(n,'of',nshard,'inventories',done,'seconds',round(time.monotonic()-start,2),flush=True)

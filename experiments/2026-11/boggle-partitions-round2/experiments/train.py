from pathlib import Path
import subprocess,time,resource
for r in range(3):
 jobs=[('separate',['/tmp/p2hall/column_mirror','/tmp/enable2k.txt','/tmp/p2root/bags12-train.txt','1651']),('controlled',['./hybrid','/tmp/enable2k.txt','trare4.txt','1651','single'])]
 for cap in [2,4,8,26]:jobs.append((str(cap),['./hybrid','/tmp/enable2k.txt',f'trare{cap}.txt','1651','group']))
 for label,args in (jobs if r%2==0 else jobs[::-1]):
  t=time.monotonic();u=resource.getrusage(resource.RUSAGE_CHILDREN);prev=u.ru_utime+u.ru_stime
  with open(f'trare-{label}-{r}.log','w')as out:subprocess.run(['taskset','-c','4']+args,stdout=out,check=True)
  u=resource.getrusage(resource.RUSAGE_CHILDREN)
  with open('trare-times.txt','a')as f:print(r,label,u.ru_utime+u.ru_stime-prev,time.monotonic()-t,file=f)

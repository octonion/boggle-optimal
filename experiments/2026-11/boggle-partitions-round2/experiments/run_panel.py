import subprocess,random,sys
from pathlib import Path
p=Path(__file__).resolve().parent
phase=sys.argv[1]
jobs=[]
for i,line in enumerate((p/'panel.txt').read_text().splitlines()):
 for m in (['directfast','cols01','cols02','cols03','cols12','cols13','cols23','halves'] if phase=='all' else ['cols12','cols03']):
  jobs.append((i,m,*line.split()))
random.Random({'all':91041,'repeat2':32221,'repeat3':12888,'counts':1220}[phase]).shuffle(jobs)
for i,m,*bags in jobs:
 res=subprocess.check_output([str(p/('panel_counts' if phase=='counts' else 'panel')),'/tmp/enable2k.txt',m,'0',*bags],text=True).strip()
 print(i,*bags,res,flush=True)

import random, subprocess
from pathlib import Path
root=Path(__file__).resolve().parent
rng=random.Random(2117)
for rep in range(3):
 modes=['directfast','halves','outer','alt','cols01','cols02','cols03','cols12','cols13','cols23'];rng.shuffle(modes)
 for m in modes:
  s=subprocess.check_output([str(root/'four'),'/tmp/enable2k.txt',m,'0'],text=True).strip()
  print(rep,s,flush=True)
for m in ['directfast','halves','cols01','cols12','cols13']:
 for t in [3625,3200]:print('thr',subprocess.check_output([str(root/'four'),'/tmp/enable2k.txt',m,str(t)],text=True).strip(),flush=True)

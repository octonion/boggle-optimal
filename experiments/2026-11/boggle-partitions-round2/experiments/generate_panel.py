from pathlib import Path
from random import Random
rng=Random(5358117)
# Stratify on vocabulary and per-column vowel density. In both strata every
# column has exactly three distinct letters, with exactly one of them doubled.
base=['llps','aeei','nrrt','egss']; vowels='aeiou'; consonants='bcdfghlmnprstw'
rows=[]
for i in range(4):
 while True:
  ren={}
  # Independently draw without replacement in each vowel/consonant class;
  # preserve repetition and cross-column sharing of the elided-record layout.
  for typ,pool in [(True,'aeio'),(False,'cdglnprst')]:
   old=sorted({c for b in base for c in b if (c in vowels)==typ})
   ren.update(zip(old,rng.sample(pool,len(old))))
  row=tuple(''.join(sorted(ren[c] for c in b)) for b in base)
  if row not in rows:break
 rows.append(row)
for i in range(8):
 cols=[]
 for j in range(4):
  nv=1+int(i%4==j and i%2==0)
  chars=rng.sample('aeiou',nv)+rng.sample('cdghlmnprstw',3-nv)
  chars+=rng.choice(chars)
  cols.append(''.join(sorted(chars)))
 rows.append(tuple(cols))
Path('panel.txt').write_text('\n'.join(' '.join(b) for b in rows)+'\n')

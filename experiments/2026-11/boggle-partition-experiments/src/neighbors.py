from itertools import product
from collections import Counter
from pathlib import Path
from string import ascii_lowercase as abc
import sys
bag='adeeilnprsst'
scores=Counter()
for w in open(sys.argv[1]):
    w=w.strip()
    if len(w)<3 or 'q' in w.replace('qu',''):continue
    tokens=w.replace('qu','q')
    if len(tokens)>12:continue
    scores[''.join(sorted(tokens))]+=(1,2,3,5,11)[min(4,max(0,len(w)-4))]
src=sorted(set(bag))
with open(sys.argv[2],'w') as f:
    for repl in 'hx'+''.join(c for c in abc if c not in 'hx'):
        for c in src:
            if c==repl: continue
            b=''.join(sorted(bag.replace(c,'',1)+repl)); count=Counter(b)
            total=sum(scores[''.join(seq)] for seq in product(*[[k*i for i in range(n+1)] for k,n in count.items()]))
            print(b,total,file=f)

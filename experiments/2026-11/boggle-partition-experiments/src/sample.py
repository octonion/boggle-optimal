import sys, random
from collections import Counter
from pathlib import Path
src,folder=sys.argv[1:]
folder=Path(folder)
n=sum(1 for _ in open(src))
picked=set(random.Random(5451651).sample(range(n),2048))
groups=Counter()
with open(src) as f, (folder/'sample.txt').open('w') as out, (folder/'doublex.txt').open('w') as xx:
    for i,line in enumerate(f):
        bag,score=line.split()
        groups['x']+=('x' in bag)
        groups['h']+=('h' in bag)
        groups['xx']+=(bag.count('x')>=2)
        if i in picked:out.write(line)
        if bag.count('x')>=2:xx.write(line)
print(n,dict(groups))

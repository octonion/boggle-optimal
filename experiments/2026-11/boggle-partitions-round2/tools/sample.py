import random, sys
from pathlib import Path
source, dest = Path(sys.argv[1]), Path(sys.argv[2])
n = sum(1 for _ in source.open())
indices = random.Random(6011334).sample(range(n), 1536)
sets = [set(indices[:256]),set(indices[256:1280]),set(indices[1280:])]
outputs = [(dest/f'{x}.txt').open('w') for x in ('train256','hold1024','extra256')]
for i, line in enumerate(source.open()):
    for take, out in zip(sets,outputs):
        if i in take: out.write(line)
for out in outputs: out.close()

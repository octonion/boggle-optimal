"""Check the disjoint inventory cover against the full census, optionally conditioned on X."""
import sys
src, groups, required=sys.argv[1:]
data={b:int(s) for b,s in (l.split() for l in open(src)) if required=='-' or required in b}
want=len(data);rows=0
for line in open(groups):
    stem,*opts=line.split()
    for choice in opts:
        letter,score=choice.split(':')
        if letter=='-':
            assert len(opts)==1; b=stem
        else:
            assert letter not in stem
            b=''.join(sorted(stem+letter))
        assert data.pop(b)==int(score)
        rows+=1
assert not data and rows==want
print(rows,'different inventories covered exactly once')

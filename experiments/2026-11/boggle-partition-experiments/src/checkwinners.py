from glob import glob
from collections import Counter
from math import factorial,prod
import sys
D=set(open(sys.argv[1]).read().split())
def score(board):
    words=set()
    def visit(pos, used, word):
        word+=board[pos]
        if word in D and len(word)>=3: words.add(word)
        used|=1<<pos
        for j in range(12):
            if not used>>j&1 and max(abs(j//4-pos//4),abs(j%4-pos%4))<=1:visit(j,used,word)
    for i in range(12):visit(i,0,'')
    return sum((1,2,3,5,11)[min(4,max(0,len(w)-4))] for w in words)
top={}
for line in [l for name in glob(sys.argv[2]) for l in open(name) if l.startswith('best')]:
    _,bag,n,board=line.split();v=score(board);assert ''.join(sorted(board))==bag and v==int(n)
    tag='h' if 'h' in bag else 'x';top[tag]=max(top.get(tag,(0,)),(v,board,bag))
print(top)

"""Independent fixed-board checker. Accepts rows separated by slashes."""
from pathlib import Path
from sys import argv
words = set(Path(argv[1]).read_text().splitlines())
for board in argv[2:]:
    rows = board.lower().split('/')
    r, c = len(rows), len(rows[0])
    assert all(len(s) == c for s in rows)
    letters = ''.join(rows)
    neighbors = [[j for j in range(r*c) if j!=i and
                  abs(j//c-i//c)<=1 and abs(j%c-i%c)<=1] for i in range(r*c)]
    found = set()
    def visit(i, used, prefix):
        prefix += 'qu' if letters[i]=='q' else letters[i]
        if len(prefix)>=3 and prefix in words:
            found.add(prefix)
        for j in neighbors[i]:
            if not used>>j & 1:
                visit(j, used | 1<<j, prefix)
    for i in range(r*c):
        visit(i, 1<<i, '')
    scores = [0, 0, 0, 1, 1, 2, 3, 5]
    print(board, len(found), sum(scores[len(w)] if len(w)<8 else 11 for w in found))

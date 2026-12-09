"""Group complete 3x3 threshold-search hit lines by D4 and vowel-stripe distance.

Input may concatenate several adjacency.cpp output shards. For each board,
the distance is the least number of cell vowel/consonant changes needed to
make perfect alternating full rows or columns. Vowels are A,E,I,O,U.
"""
from collections import defaultdict
import sys


def canonical(board):
    images = []
    for transpose in (False, True):
        for reverse_rows in (False, True):
            for reverse_cols in (False, True):
                image = []
                for index in range(9):
                    row, col = divmod(index, 3)
                    if transpose:
                        row, col = col, row
                    if reverse_rows:
                        row = 2 - row
                    if reverse_cols:
                        col = 2 - col
                    image.append(board[3 * row + col])
                images.append(''.join(image))
    return min(images)


def stripe_distance(board):
    vowel = [letter in 'aeiou' for letter in board]
    return min(sum(is_vowel != (((index // step) % 3) % 2 == phase)
                   for index, is_vowel in enumerate(vowel))
               for step in (3, 1) for phase in (0, 1))


def run(paths):
    scores = {}
    for path in paths:
        with open(path) as data:
            for line in data:
                if not line.startswith('hit '):
                    continue
                _, _, board, score = line.split()
                canonical_board = canonical(board)
                assert len(board) == 9 and board.isascii() and board.isalpha()
                assert scores.get(canonical_board, int(score)) == int(score)
                scores[canonical_board] = int(score)
    groups = defaultdict(list)
    for board, score in scores.items():
        groups[stripe_distance(board)].append((score, board))
    print('D4 orbits overall', len(scores))
    print('distance best D4_orbits_at_best example D4_orbits_at_or_above_500')
    for dist, rows in sorted(groups.items()):
        best = max(score for score, _ in rows)
        winners = sorted(board for score, board in rows if score == best)
        print(dist, best, len(winners), winners[0], sum(score >= 500 for score, _ in rows))
        if dist == 1:
            print('all distance-1 maximizers:', ' '.join(winners))


if __name__ == '__main__':
    run(sys.argv[1:])

"""Fit opposite edge charges to two word blocks. Optional dependencies: NumPy and SciPy.

Input format is BOARD V_SCORE C_SCORE, one line per 3x3 board orbit.
With the four certificate features, the optimum shifted bound is 545.
"""
import argparse
from itertools import combinations

import numpy as np
from scipy.optimize import linprog


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data")
    parser.add_argument("features", nargs="*", default=["pr", "de", "rs", "rt"])
    args = parser.parse_args()
    features = ["".join(sorted(name.lower())) for name in args.features]
    records = [line.split() for line in open(args.data, encoding="utf-8")]
    v = np.array([int(row[1]) for row in records])
    c = np.array([int(row[2]) for row in records])
    neighbors = [(i, j) for i, j in combinations(range(9), 2)
                 if max(abs(i // 3 - j // 3), abs(i % 3 - j % 3)) == 1]
    x = np.zeros((len(records), len(features)), dtype=np.float64)
    for row, (board, _, _) in enumerate(records):
        counts = {}
        for i, j in neighbors:
            pair = "".join(sorted((board[i], board[j])))
            counts[pair] = counts.get(pair, 0) + 1
        x[row] = [counts.get(feature, 0) for feature in features]

    # A pair of boards gives one lower supporting plane for the convex objective.
    # Find the worst violated pair by maximizing the two shifted scores separately.
    weights = np.zeros(len(features))
    objective = np.r_[weights, 1.0]
    lower = np.max(v + c)
    bounds = [(-15, 15)] * len(features) + [(lower, None)]
    constraints, rhs = [], []
    for _ in range(1000):
        shifts = x @ weights
        i, j = np.argmax(v + shifts), np.argmax(c - shifts)
        upper = v[i] + shifts[i] + c[j] - shifts[j]
        if upper <= lower + 1e-7:
            print("upper", upper, "lower", lower, dict(zip(features, weights.tolist())))
            return
        constraints.append(np.r_[x[i] - x[j], -1.0])
        rhs.append(-float(v[i] + c[j]))
        result = linprog(objective, A_ub=np.asarray(constraints), b_ub=rhs, bounds=bounds)
        if not result.success:
            raise RuntimeError(result.message)
        weights, lower = result.x[:-1], result.fun
    raise RuntimeError("iteration limit")


if __name__ == "__main__":
    main()

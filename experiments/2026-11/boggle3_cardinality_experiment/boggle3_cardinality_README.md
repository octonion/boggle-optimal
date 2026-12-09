# 3x3 Boggle: Exact tile-multiset cardinality constraints

This reproduces pairwise marginal linear-programming bounds for the fixed multiset `adeelprst`, including the 633 eligible words in the filtered ENABLE2K list. This is **not** the unrestricted 3x3 Boggle problem.

## Novel constraint

Let x_{i,a} = P(tile i has letter a) and t_{ij,a,b} = P(tile i=a, tile j=b), interpreted as pairwise marginals in a relaxation. The exact board has 9 tiles and multiplicities m_a.

The original LP already requires

    sum_a x_{i,a} = 1, each position i;
    sum_i x_{i,a} = m_a, each letter a;
    sum_b t_{ij,a,b} = x_{i,a}, sum_a t_{ij,a,b} = x_{j,b}.

It does **not** require the lifted cardinality identities

    sum_{j != i} t_{ij,a,b} = (m_b - (a == b)) x_{i,a}

for every tile i and letter pair a,b. These equalities follow by multiplying the exact letter-count equation by the indicator that tile i has letter a, then taking expectations. They require no new variables.

Additionally, the total number of unordered pairs of squares with labels {a,b} is exactly m_a*m_b for a!=b, and binom(m_a,2) for a=b. Adding these 36 equalities alone did not tighten the root LP optimum.

Separately, for every letter pair {a,b}, the number of physical board edges with those endpoint labels cannot exceed m_a*m_b (a!=b), or binom(m_a,2) (a=b). These supply bounds are redundant at the observed root LP optimum, including after lifted constraints.

## Reproduce

    python boggle3_cardinality_lp.py --time-limit 60
    python boggle3_cardinality_lp.py --lifted-counts --time-limit 60
    python boggle3_cardinality_lp.py --wedges --time-limit 60
    python boggle3_cardinality_lp.py --wedges --lifted-counts --time-limit 60
    python boggle3_cardinality_lp.py --wedges --lifted-counts --triangles --global-cut --time-limit 60
    python boggle3_cardinality_lp.py --wedges --lifted-counts --global-edge-supply --time-limit 60
    python boggle3_cardinality_lp.py --wedges --all-pair-counts --time-limit 60

Dependencies: NumPy and SciPy (HiGHS). `boggle3_words.txt` must be in the same directory.

## Observed root upper bounds (floating-point HiGHS)

| LP | Upper bound |
| --- | ---: |
| Pair marginals + distinct physical edges | 1118.400000000 |
| + exact global counts of all 36 letter-pair types | 1118.400000000 |
| + lifted cardinality counts | 1109.285714286 |
| Pair marginals + distinct edges + shared-center wedges | 1053.552197398 |
| + lifted cardinality counts | 1041.659101574 |
| + vowel-cut triangle and cardinality upper bounds | 1041.659101574 |
| + global per-letter-pair physical-edge supply bounds | 1041.659101574 |
| Fixed vowel placement with maximum vowel/consonant cut, lifted counts, wedges | 832.269230769 |
| Exact optimum over fixed multiset, exhaustive | 545 |

The last but one LP is conditional on selecting one of the **two** maximum-cut vowel patterns, **not** valid for all arrangements of the letters; therefore it is not a global root upper bound. All other bounds are global for this fixed multiset. The LP values have not been rationally certified.

Reference dictionary: https://github.com/danvk/hybrid-boggle/blob/main/wordlists/enable2k.jpa14.txt

# Boggle partition experiments

These experiments reproduce Dan Vanderkam's global 3×3 result with an inventory-first search and compare ways of partitioning exact Boggle optimization. On 3×4 they also assess how much of the search this approach actually removes.

## Rules and input

Use the original ENABLE2K file from [danvk/hybrid-boggle](https://github.com/danvk/hybrid-boggle/tree/0c53977ac3cfc7513d870d8afd5ab78a6e44565f/wordlists). The SHA-256 of the unmodified file is `f1e9b50e535a31d0d8451f7b373bb7966637d225e256a7c485983a0c7545fcd3`, and the Git blob is `83bd20c6bc4fabe90d32cd6d84a91a27310f9499`. It has 173,528 unique entries, including ineligible words. Scores are 1, 2, 3, 5 and 11 for written lengths 3–4, 5, 6, 7 and 8+. The letter q on a board is a Qu tile. A word follows a simple path on the king graph and scores once however many paths spell it. All 26 tile types are allowed, including repeated tiles. Dice sets impose no constraint. Boards are in row-major order.

Build using `make -j4` with GNU C++20 and OpenMP on Linux. Set `CXXFLAGS='-std=c++20 -O3'` to omit native CPU targeting. Compilation is outside all reported search timings. Standard Python 3 suffices for the board verifier and experiment drivers. The main census assumes the hash-identified, duplicate-free input. Geometry for the census search supports Qu. The auxiliary word-block, vowel-union, and trie-lane benchmarks use the specified Q-free inventories.

## Global 3×3 certificate

```sh
DICT=/path/to/enable2k.txt
./inventory "$DICT" 9 545 surviving-33.txt
./adjacency census "$DICT" 3 3 surviving-33.txt 545
OMP_NUM_THREADS=4 ./universal33 "$DICT" surviving-33.txt 545
python3 src/rescore.py "$DICT" DES/LAT/PER SEH/RAT/DEL SEX/TAL/REP
```

1. Group words by their sorted tile multiset. For each nine-tile inventory, sum the score of every dictionary entry whose multiset it contains. A multiset zeta transform computes all these bounds in contiguous blocks. The order of letters in a word plays no role in this first pass.
2. Name the physical tiles in a surviving inventory. Generate every injective assignment of a word's occurrences to compatible tile IDs. A particular assignment survives precisely when its consecutive pairs are adjacent in the final board. During placement, precomputed bitsets discard an assignment once a required edge is known to be absent. For a word with several assignments, OR their surviving bits before scoring. This produces an admissible bound, exact at a full placement.
3. The second enumerator, `universal33`, uses a different representation. It precomputes the 45,360 geometry representatives of placements of nine distinct tokens and groups them in blocks of 64. A word can occur on a lane exactly when the required tile-edge masks intersect on that lane. Word unions and integer bit-sliced summation test 64 boards together. It independently matched the threshold search after the shared inventory screen.
4. The inclusive cutoff retains ties. The tile-order symmetry filters can retain duplicate geometric images when a letter repeats. The two output records for 545 represent one square symmetry orbit. A lexicographically least tuple over symmetries and equal-tile relabelings always passes the filters. See the audit in `results/adjacency_audit.txt`.

| Quantity | Result |
|---|---:|
| All 3×3 tile inventories | 52,451,256 |
| Inventories with inventory bound at least 545 | 36,577 |
| Labeled boards in those inventories | 9,663,713,640 |
| Partial or complete placements tested by the named-tile solver | 61,336,311 |
| Complete placements scored | 28,061 |
| Maximizing inventory | ADEELPRST |
| Unique maximizing orbit | DES/LAT/PER, 545 points on 267 words |

For conditioned global searches, lower the inventory cutoff before filtering. For instance:

```sh
./inventory "$DICT" 9 392 all-392.txt
awk '$1 ~ /x/' all-392.txt > x.txt
./adjacency census "$DICT" 3 3 x.txt 392
./inventory "$DICT" 9 469 all-469.txt
awk '$1 ~ /h/' all-469.txt > h.txt
./adjacency census "$DICT" 3 3 h.txt 469
```

X has an exact optimum of 392 on SEX/TAL/REP, H an exact optimum of 469 on SEH/RAT/DEL. Each has one maximizing orbit. After the letter-specific inventory sieves, the geometry runs scored 75 and 16,446 complete placements, respectively.

### Single-core comparison

Both programs used the same hash-identified dictionary, inclusive cutoff, full alphabet, one pinned virtual AMD EPYC 9V74 core, GCC 14.2.0, `-O3 -march=native`, and wall time including startup and loading. Each of our three runs starts fresh with the inventory census and reads its output in the geometry solver. Vanderkam's executable configuration includes its Python orchestration and per-class logs. A progress-display import and an unused cloud-storage import were shimmed. The search source was verified against the upstream Git blobs. All methods found the same maximizing orbit. The repository's suggested partitions and their public description are linked at the end.

| Method | Wall seconds | Peak RSS |
|---|---:|---:|
| Inventory plus direct named-tile adjacency | 11.25, 13.58, 12.13 | 115.0 MiB |
| Upstream 3×3 README partition | 90.41, 101.97, 93.09 | 355.1 MiB maximum |
| Upstream 3×4 alphabet/corner partition applied to 3×3 | 110.56, one run | 204.3 MiB |

The ratio of the median times is 7.68. These are local end-to-end measurements of the stated programs under their stated configurations. They do not estimate a 4×4 speedup. See `results/UPSTREAM.md` and the raw timing files.

## Vowel geometry

An ideal template alternates complete vowel and consonant rows or columns, in either phase. Vowels are A, E, I, O and U. Classify every board by its Hamming distance to the nearest of the four templates. Each of the following 3×3 maxima is global and is attained by one symmetry orbit.

| Distance | Maximum | Representative |
|---:|---:|---|
| 0 | 545 | DES/LAT/PER |
| 1 | 448 | IDR/EAE/TSL |
| 2 | 493 | ELP/RAS/SET |
| 3 | 470 | EGR/NAE/ITS |
| 4 | 420 | ACS/PRE/SED |

The run at cutoff 375 retains 7,577 D4 orbits, including a maximizing board for each distance. The board score and stripe distance are invariant under D4. All 42 orbits scoring at least 500 are perfectly striped. The sharp threshold is 494. The second geometry solver independently checked the 493-and-up range. For reproduction:

```sh
./inventory "$DICT" 9 375 all-375.txt
./adjacency census "$DICT" 3 3 all-375.txt 375 > hits-375.txt
python3 src/stripes.py hits-375.txt
./striped34 "$DICT"
```

There are 241,920 perfectly striped boards in the winning 3×4 inventory. The four vowels must occupy the middle four-cell row. Its best perfectly striped board is DNTS/EEIA/RSLP at 1,473. By contrast, PERS/LATE/SIND scores 1,651 and has distance two. Keeping all masks is necessary for an exact general search. A cheap per-word bound that only remembers a word's vowel/consonant pattern and the inventory left all 84 masks of the 3×3 winning inventory and all 495 masks of the 3×4 winning inventory alive at the respective incumbents.

## Word partitions and shared geometry

Enumerate and score all arrangements of ADEELPRST, de-duplicating words within each board. The maximum of the sum of two group scores is at most the sum of their separate maxima. The resulting one-time lookup values reveal how much compatibility a split discards. Building them by exhaustive enumeration makes them diagnostic experiments.

| Partition of the 633 inventory-eligible words | Sum of independent maxima |
|---|---:|
| Vowel-initial vs consonant-initial | 561 = 81 + 480 |
| Vowel-final vs consonant-final | 564 |
| Length at most five vs at least six | 567 |
| Deterministic two-way hash | 553 |
| Deterministic four-way hash | 605 |

Conditioning the first split on PESTLE present/absent gives 551 and 552. Conditioning it on a common vowel mask still gives a global upper bound of 560 but confines every mask with bound above 545 to the two perfect stripes. These word-subset results include exhaustive table generation. In the 3×4 PER-prefix slice of the optimal inventory, both initial-letter groups attain their maxima on PERS/LATE/SIND, giving 279 + 1,372 = 1,651. The sum of scores on all 181,440 completions of that slice is 65,214,840.

A more effective way to enforce shared geometry in the two 3×3 word subproblems is to charge for an adjacency in one subproblem and refund the charge in the other. For an unordered letter pair AB, let n(AB) count physical grid edges with those labels. Define

    phi = 6 n(PR) - 3 n(DE) - 11 n(RS) - 3 n(RT).

If V and C are the scores of the vowel-initial and consonant-initial words, then `max(V + phi) + max(C - phi) = 68 + 477 = 545` on ADEELPRST. On every board the charges cancel exactly. These integers certify tightness when coupled with enumeration of the two shifted maxima. Four features are necessary within this linear reweighting family. For each of the 7,140 triples of the 36 unordered pair types, a short collection of board pairs supplies two distributions with the same expected values of those three features but a combined expected split score of at least 546. Any linear charge on that triple cancels between the expectations. The ten-line witness file and independent integer checker cover all triples, including coefficients of arbitrary real magnitude.

The named-tile solver can also maximize the shifted objectives directly. An unplaced pair with signed coefficient c contributes at most max(0,c). A matched from-scratch test (101 alternating repetitions, dictionary preindexed once) took 2.474 ms and 34,844 nodes for the direct search versus 3.870 ms and 62,046 nodes for both shifted searches together. With verified optima supplied as incumbents, the times were 1.638 vs 2.779 ms. This version of the exact two-block certificate cost more to compute than the direct answer.

The same four coefficients were tested without refitting after replacing D by B, C, F, G, H, M, N or X. Six bounds improved, one was unchanged and one worsened. The largest improvements were 11 points for M and N. The lower of the shifted and unshifted bounds is always valid. See the full results in `results/dual_transfer.txt`.

A global edge capacity charged to all words would be invalid because different words can use the same physical edge. LP was used to find the charges. The optional SciPy command `python3 src/fit_dual.py results/word_block_training_33.txt` refits the bound on those four features from the full orbit table. Optimal coefficient vectors can differ. Their validity and the reported scores can be checked with integer arithmetic.

```sh
./shifted_search "$DICT" 101
./verify_dual "$DICT" adeelprst abeelprst aceelprst aeeflprst aeeglprst aeehlprst aeelmprst aeelnprst aeelprstx
python3 src/verify_minimal.py "$DICT" results/min3cert.txt
./blocks "$DICT" 3 adeelprst
./blocks "$DICT" 4 adeeilnprsst per
./lanes "$DICT" 3 3 adeelprst '' lanes 4 -1
./lanes "$DICT" 3 3 adeelprst '' serial 4 -1
./lanes "$DICT" 3 4 slatesind per lanes 4 -1
./lanes "$DICT" 3 4 slatesind per serial 4 -1
```

The four-cell lane solver assigns a bit to each distinct permutation of the last four tiles. One shared trie traversal computes the exact scores of up to 24 boards, including the no-duplicate rule in each lane. Against matched separate-board traversal on the 181,440 arrangements, this reduced time from 0.73–0.75 to 0.35–0.39 seconds on 3×3 and from 1.485 to 0.626 seconds on the 3×4 PER-prefix slice. Summing all viable words over those lanes bounded their maximum but added little speed after the shared traversal. The 3×3 score checksum was 29,049,112 in both implementations.

## 3×4 coverage and the common-neighbor cut

The full 26-letter census covers 1,852,482,996 twelve-tile inventories. At cutoff 1,651 it leaves 3,556,076 in approximately 32 seconds. The highest inventory-only bound is 13,510 on ACDEILNOPRST. The geometry phase covers the following subspaces, which can overlap.

| Geometry workload | Result |
|---|---|
| Full winning inventory ADEEILNPRSST | Maximum 1,651. All 119,750,400 oriented arrangements allowed. Named-tile search from zero used 127,964 exact leaves and about four seconds including setup. |
| All 250 one-tile replacements of the winning inventory | No board reaches 1,651 across 29,059,430,400 oriented boards. All ten deletable letter types and all 25 alternative replacement types were used. |
| H replacements within those 250 inventories | Exact maximum 1,410, SERS/LATE/PINH. |
| X replacements within those 250 inventories | Exact maximum 1,281, PERS/LATE/XIND. |
| All twelve-tile inventories with at least two X tiles | 12,550 survive the inventory cutoff. Geometry excludes every one at 1,651. |
| Uniform random sample of 2,048 surviving inventories | No board reaches 1,651. Direct adjacency processed 308,501,854 placements. Median 18,358.5 per bag, mean 150,636, maximum 8,013,785. |

For a word segment X–A–Y, suppose the endpoints are already placed, the physical middle tile is still unplaced, and every common neighbor of the endpoints is occupied. The segment cannot occur using those physical tiles. The experimental kernel applies this test when the second endpoint is placed. Looking up impossible endpoint pairs by occupied-square mask avoids a separate path search. Code mode 0 applies ordinary nonedges, mode 1 tests for a geometric common neighbor ignoring occupancy, and mode 2 requires an available common neighbor. Distinct tiles outside the word can occupy potential middle squares.

| Workload, threshold 1,651 | Direct nonedges | Static two-step cut | Available common neighbor |
|---|---:|---:|---:|
| Winning inventory, testing all ties | 20,411,228 nodes / 5.15 s | 17,326,653 / 4.63 s | 13,303,837 / 3.18 s |
| Ten hardest of the 250 neighbors, selected by direct node count | 247,379,971 / 38.69 s | 203,382,088 / 39.90 s | 141,005,673 / 26.71 s |
| Every 64th bag in the random sample, 32 bags | 5,129,070 / 1.00 s | 4,331,305 / 1.12 s | 2,861,059 / 0.78 s |

On all 2,048 sampled survivors, the direct kernel processed 308,501,854 placements in 31.86 seconds and the available-common-neighbor kernel processed 160,600,054 in 21.78 seconds. The two full-process runs were sequential on the same pinned core. Both completely excluded a 1,651-point board in this sample. Peak resident memory rose from 55.8 MiB to 88.9 MiB.

The zero-seed and all-ties runs use different tile orders and pruning thresholds. Their times answer different questions. No full unrestricted geometry search of all 3,556,076 surviving 3×4 inventories was undertaken. The 1,651 unrestricted maximum was previously proved by Vanderkam.

```sh
./inventory "$DICT" 12 1651 surviving-34.txt
./adjacency fixed "$DICT" 3 4 straeeilnpds
python3 src/neighbors.py "$DICT" neighbors.txt
./cuts34 "$DICT" neighbors.txt 0 1 2
head -20 neighbors.txt > hx.txt
./cuts34 "$DICT" hx.txt 0 1 2 --maximize
python3 src/sample.py surviving-34.txt .
./cuts34 "$DICT" sample.txt 0 1 2
./cuts34 "$DICT" doublex.txt 0 1 2
```

The first 20 one-tile replacements are the H/X sets. The random sample uses seed 5451651 and the documented census traversal order. The optional vowel-mask benchmark uses `./vowel_union "$DICT" 3 adeelprst 545 astrplde`. For the full unrestricted 3×4 geometry phase, `./cuts34 "$DICT" surviving-34.txt 0 1 2 > proof34.log` would check every surviving inventory. To divide the same work among J processes, pass distinct shard indices 0 through J−1 and J in place of 0 and 1. Verify that every shard exits successfully and that the aggregate inventory count equals 3,556,076 before interpreting the union of hits.

These commands may change run times with processor and compiler. Work counts for a fixed solver and cutoff are deterministic. The sample implies roughly 5.36 × 10^11 placements for a full 3×4 survivor search with the direct kernel if its mean transfers. The measured distribution is strongly skewed. A time extrapolation of the measured 21.78-second common-neighbor sample gives about 10.5 single-core hours for the 3×4 survivor stage on the benchmark virtual CPU. Neither extrapolation is a completed run.

## Other partition choices

Spatial regions require accounting for words that cross region boundaries and for the same word appearing wholly inside two different regions. A single set of weighted word IDs or a canonical witness can handle duplicates. Neither the speed of a general region partition nor the cost of this bookkeeping was measured here. Splitting on a target word is an exact present/absent disjunction. Splitting on its individual paths requires retaining an absent branch or assigning a canonical witness. The tested PESTLE split improved its parent bound by nine points. A best-first or A* traversal is compatible with these bounds. With a fixed threshold and a fixed branching tree, changing traversal order alone leaves the set of admissible-bound failures to be certified the same. Finding the first incumbent is a different workload.

## References

- Dan Vanderkam, [A Computational Proof of the Highest-Scoring Boggle Board](https://arxiv.org/abs/2507.02117), and the [reference implementation](https://github.com/danvk/hybrid-boggle).
- Dan Vanderkam, [Orderly trees and cell-choice synchronization](https://www.danvk.org/2025/02/21/orderly-boggle.html).
- Ihler, Flerova, Dechter and Otten, [Join-graph based cost-shifting schemes](https://proceedings.mlr.press/r10/ihler12a.html), for the general cost-shifting approach to bounds.

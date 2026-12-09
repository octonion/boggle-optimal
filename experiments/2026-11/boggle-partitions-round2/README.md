# Boggle partition experiments, second round

The question was whether changing the subproblem itself could make an exact Boggle proof faster. The main experiments compared partitions by tile inventory, shared inventory stems, geometric regions, and word score. They also compared two different choices of which columns to fix in 4×4.

All searches use unrestricted tile types and [Vanderkam's unmodified ENABLE2K](https://github.com/danvk/hybrid-boggle/blob/0c53977ac3cfc7513d870d8afd5ab78a6e44565f/wordlists/enable2k.txt), SHA-256 `f1e9b50e535a31d0d8451f7b373bb7966637d225e256a7c485983a0c7545fcd3`. Q stands for one Qu tile. A word uses a simple path of king moves and counts once regardless of its number of paths. Written lengths 3–4, 5, 6, 7 and 8+ score 1, 2, 3, 5 and 11. The full inventory census reads the original unique word list. Board strings use row-major order.

## Full 3×4 computation

The mixed computation recovered one maximizing rectangular symmetry class. Its representative PERS/LATE/SIND scores **1,651 on 600 words**. Over both disjoint stages the solvers visited **8,910,077,114 partial column assignments** and passed **1,385,017 candidate-specific column allocations to exact scoring**. One board reached the inclusive cutoff. The archived independent DFS checks its spelling score. This reproduces the published global optimum with a different search.

Elapsed time from dispatch of the first geometry batches to completion of the last was **11 minutes 43 seconds**, with up to nine proof workers on this shared EPYC VM. This includes switching to the grouped kernel and overlaps several development tests. The original full inventory sieve took about 32 seconds separately. A uniform end-to-end timing against Vanderkam's 3×4 solver on this machine was not taken. The second stage recorded 2,900.94 process CPU seconds; the first stage recorded wall time per shard, so a single total CPU time for the mixed execution is unavailable.

The first stage sums word weights over all submultisets of each board inventory. It retains 3,556,076 of the 1,852,482,996 twelve-tile inventories at the inclusive cutoff of 1,651. Every root inventory bound is independently recomputed and checked while building its geometric search.

The geometry phase used two implementations. The first searched 694,550 surviving inventories individually in their column classes. The second assigned the remaining 2,861,526 inventories to disjoint stem groups and searched up to four choices of the last letter together. The split reflects the intermediate benchmark which showed that related inventories shared substantial work. The hash manifest, output records, counts and exact replay instructions are in `proof/`.

### Why it covers all boards

1. Every board has one tile multiset. The inventory-only sum counts every possible word on that board.
2. For a retained inventory, name the physical tiles, including duplicate letters. A spelling witness injects word positions into compatible physical tiles. In the column search, assigning two consecutive tiles of a witness to columns more than one apart removes that witness. Every word with a surviving witness contributes once to the class bound. This overestimates the score because different words can require incompatible row orders.
3. Each column holds three tiles. The search partitions the inventory by its column assignments, with equivalent placements of identical tiles coalesced. Horizontal reflection allows one canonical column orientation. The first kernel checks this at the end, and the grouped kernel can resolve the orientation earlier as letter types are assigned.
4. Within a complete surviving column class there are at most $(3!)^4/2=648$ labeled row orders up to vertical reflection. One bit represents each order. For each pair of tile slots a lookup gives the orders in which they are adjacent. Intersect these masks along each trie path. Union masks for paths that reach the same word before adding its score. This final step computes exact scores and handles duplicate spellings.
5. In the family search, delete a singleton tile and allow its value to vary among letters absent from the common stem. Each completed board belongs to one option. Let the common word score be C and the score of words using candidate a be P(a). A candidate letter occurs exactly once, so every word involving it is private to that option. A class has the valid upper bound `U(C) + max_a U(P(a))`. The private bounds preserve the candidate's identity. When searching for ties the code prunes only below the cutoff. If an inventory has no eligible singleton, it is searched individually.
6. The result is an exhaustive computational verification. The supplied checker verifies the partition, input and output hashes, and work counts. Replaying the searches checks geometric exclusion. Trial programs with deliberately lower cutoffs exercised positive results, including 684 matching canonical 3×4 board/score pairs, repeated letters and Qu.

## Which partitions paid off

### Spatial regions on 3×4

On the winning inventory ADEEILNPRSST, all 575 inequivalent two-region shapes were tested up to geometric symmetry and exchange of the two regions. All their classes survived at 1,651. Four corners against the rest gave the lowest mean word-union bound. On the 3×3 winning inventory, corners against the rest was the only one of 50 binary shapes to prune anything. It eliminated 21.43% of arrangements.

On ADEELPRST the three parallel 3-cell rows were the best of 42 inequivalent balanced three-region partitions and removed 60.24% of oriented arrangements. Four separate 3-cell columns removed 91.70% of arrangements of the 3×4 winning inventory before exact scoring. Three 4-cell rows removed 6.37%. A four-region checkerboard split removed about 0.12%. The distinction is geometric. A word cannot jump over a column. In addition, cutting a rectangular board perpendicular to its long axis leaves fewer orderings per region.

| Same 1,024 fresh 3×4 survivors, inclusive cutoff 1,651 | Exact classes tested | Lanes per surviving class | Wall seconds |
|---|---:|---:|---:|
| Three rows | 156,727 | 6,912 | 198.4 |
| Four columns | 693 | 648 | 1.97 |

These orientation timings are single pinned-core runs on a shared virtual machine. The initially simpler four-column implementation gave 2.31, 2.45 and 2.60 seconds on the same set. The four-column solver recovered the champion in about 0.52 seconds from its full inventory, with all 119,750,400 layouts allowed. On the same champion inventory, the row version took 9.26 seconds. Among selected difficult and repeated-letter inventories, both conventional geometric search and column search reproduced the individual maxima 713, 858 and 866.

### Sharing column work between inventories

Inventories sharing eleven tiles are formed by removing their lowest-priority singleton in a fixed rarity order. The group size cap controls the cost of maintaining separate private word scores per node. For capping, sort choices by decreasing inventory bound and break ties by letter. These benchmarks used a new sample of 384 full families (1,720 inventories). The separate training sample had 128 families (581 inventories). All options were allowed to occupy any square.

| Maximum choices sharing a search | Partial column assignments | Median CPU seconds |
|---|---:|---:|
| Independent column solver | 7,246,480 | 3.875 |
| 1, matched family implementation | 7,265,020 | 3.649 |
| 2 | 4,198,348 | 3.057 |
| 4 | 2,709,772 | 2.843 |
| 8 | 2,004,524 | 2.566 |
| No cap | 1,704,296 | 2.900 |

Figures are medians of three interleaved, single-core runs, including dictionary loading, word-witness construction, search and exact completion. Group formation added about 0.047 s on this set. All rows submitted the same 1,283 candidate-specific column allocations to exact scoring. Eight was fastest both on training and on test. Four was used in the full proof, which was already in progress when the cap-of-eight comparison finished. The production engine keys word multisets by products of distinct primes, using an exact unsigned 128-bit product. The largest possible product on 12 tiles is at most 101 to the twelfth power. The profiled string-key sibling is also included.

On 3×3, four-option sharing in the column solver reduced 10,849,728 partial assignments to 4,087,451. CPU time fell from 14.11 to 9.90 s across all 36,577 surviving inventories. The simpler cell-position family solver also recovered 545 in the full 3×3 search and was competitive at that size.

### Word partitions

A search of 7,325 rule descriptions found an exact balanced unshifted split on ADEELPRST. For each word, count consecutive-letter pairs whose two letters both belong to D, E, L, counting positions along the word. The even group has maximum 302, the odd group maximum 243. DES/LAT/PER attains both. Independent enumeration of all 181,440 oriented boards found 8 even maximizers, 16 odd maximizers, and 8 simultaneous maximizers.

The split was selected on that particular bag. On 64 other 3×3 inventories containing D, E and L, its median excess was 35 points and it was exact once. On the 3×4 winning inventory it gave 1,854. Solving the two blocks from scratch on ADEELPRST cost 2.90 ms, compared with 2.06 ms for maximizing the direct score. The simpler rule that tests whether the alphabetically lesser endpoint belongs to A,E gave 547 on the winning bag, median excess 11.5 on the 64 test bags and exact bounds on nine.

Staged scoring is a different use of a word partition. Compute the high-value group at the child, add the remaining group's cached upper bound from the parent, and evaluate the remaining group at the child only when necessary. Counting words worth at least three points first gave a 1.17× speedup on 64 held-out 3×4 inventories while preserving the exact search tree. A suffix-alphabet partition that precomputed exact scores for the final 4–6 tiles cut 0.39–1.89% of nodes on a 3×3 sample. The largest table increased runtime.

### Geometry-aware branching

In the tile-position solver, selecting the next letter from the weighted adjacent and distance-two pairs in the bag's eligible words worked best with a multiplicity penalty. Repeated letters leave alternative physical witnesses alive. Grouping identical tiles geometrically and checking how many still-required neighbors fit around a pivot reduced the 1,024-bag 3×4 tree from 90,898,215 to 30,266,265 placements. Paired mean wall time fell from 13.86 to 7.69 seconds. That was a gain within the tile-position approach. The column partition was faster on this workload.

Replacing the simple column bound by a tighter two-step vacancy check again reduced nodes but increased typical wall time. The exact same 693 classes survived. See `experiments/column-cuts.md` for the ablation. In the separate X experiment, all 340,458 surviving 3×4 inventories containing X were excluded at 1,651 using 81,231 stem families. This upper bound applies to every X-containing 3×4 board.

## 4×4 transfer tests

The geometric domains below fix the letter multiset in each column. The placement within each column remains free. These are subproblems of unrestricted 4×4.

On the column inventories LPST/AEEI/NRRT/EGSS from PERS/LATG/SINE/TERS, 41,472 distinct oriented arrangements are possible. The two maximizers are vertical reflections, and the sum of scores over all arrangements is 59,601,880. The following comparisons included setup and scored every board with a zero cutoff.

| Partition | Median seconds | Live trie prefixes |
|---|---:|---:|
| Fix middle columns 2 and 3, batch both outside columns | 0.180 | 2,885,908 |
| Fix columns 2 and 4 | 0.264 | 5,737,804 |
| Split every column into upper/lower pairs | 0.365 | 8,544,882 |
| Fix columns 3 and 4 | 0.447 | 9,792,170 |
| Fix both outside columns, batch the middle columns | 0.668 | 16,531,410 |
| Optimized separate-board trie DFS | 1.157 | — |

Columns above are indexed from the left starting at one. Fixing the middle two creates 144 classes of 288 boards. Fixing 2 and 4 or 3 and 4 gives classes of the same sizes, so the location of the conditioned columns changes the amount of shared trie work. Conditioning on the middle also leaves two nonadjacent outside strips. Words can cross the middle columns, so their scores still have to be combined by exact occurrence masks. At the 3,625 cutoff all 384 upper/lower pair classes survived. The main measured benefit was shared traversal rather than early elimination.

Twelve further fixed-column inventories used the same repeat pattern in every column. Each choice of a pair to fix gave exactly 144 classes of 144 boards. Middle-first visited fewer viable prefixes than outside-first on all twelve and was faster on eleven. The median per-case wall-time ratio was 1.84 against outside-first and 3.38 against the scalar solver. All maxima, multiplicities and score checksums matched exhaustively. Scores on this panel ranged from 76 to 720; the near-record experiment above remains a separate data point.

## Run it

Use GNU C++20 on Linux. The measured systems reported an AMD EPYC 9V74 virtual CPU and GCC 14.2.0. Several experiments ran concurrently. CPU and elapsed times are labeled separately in the results. Compilation is excluded.

```sh
make -j4
DICT=/path/to/enable2k.txt
./inventory "$DICT" 12 1651 all34.txt
./group all34.txt groups34.txt 8
./family_columns "$DICT" groups34.txt 1651 group
```

For a parallel run of the same search, the driver in `proof/run_tail.py` takes an executable, the dictionary, the family input, an existing output directory, the number of workers and the number of whole-family shards. Supply absolute paths or prefix local executable names with `./`. This computes the complete proof through the family-column engine alone. To verify the archived two-engine run, reproduce its division of the work as follows:

```sh
python3 proof/remainder.py all34.txt proof/head_ids.txt remainder.txt
./group remainder.txt remainder-families.txt 4
python3 proof/audit.py all34.txt remainder-families.txt proof
```

The archived 50 head batches are residue classes, zero-based, modulo 256 of the original census in exact output order. Use `columns_original DICT HEAD_INPUT 1651` to replay one. For the second engine, assign successive family lines to new shards modulo 256. The archive records complete work counts and hits. It is normal for wall-clock times to change on replay. Input hashes refer to raw bytes, including line endings. Raw logged output hashes include recorded wall times and check the distributed logs.

Further commands:

```sh
make -j4 experiments
./group results/bags12-test.txt family8.txt 8
./family_columns_profiled "$DICT" family8.txt 1651 group
./pivots "$DICT" results/hold1024.txt 0 1 2 0 1651
SHAPE=2 ./pivots "$DICT" results/hold1024.txt 0 1 4 9 1651
./four "$DICT" directfast 0
./four "$DICT" cols12 0
python3 tools/rescore.py "$DICT" PERS/LATE/SIND
```

The source and output tables for the auxiliary experiments are included separately. Vanderkam's [reference code and published maxima](https://github.com/danvk/hybrid-boggle) and [computational proof](https://arxiv.org/abs/2507.02117) define the external comparison. The head-to-head timings here compare partition variants; they do not establish a full 3×4 runtime ratio against his solver.

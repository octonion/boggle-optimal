# Column-inventory Boggle solver

`band_search.cpp` runs a complete cutoff search or finds a fixed inventory's maximum. The dictionary is the 173,528-word ENABLE2K file with hash `f1e9b50e535a31d0d8451f7b373bb7966637d225e256a7c485983a0c7545fcd3`. Each line of the inventory input file gives an alphabetically sorted tile multiset (a `q` tile denotes `qu`) and the sum of classic Boggle points for dictionary words playable on the inventory if geometry is ignored. The solver checks that sum. Use alphabetic lowercase word lists with one entry per distinct word, one word per line. The score uses spelling length and counts each word once per board.

```sh
g++ -O3 -march=native -std=c++20 band_search.cpp -o band_search
printf 'adeeilnprsst 10243\n' > champion.txt
./band_search enable2k.txt champion.txt 1651
ROW_BANDS=1 ./band_search enable2k.txt champion.txt 1651
./band_search enable2k.txt champion.txt 1651 --maximize
```

The threshold mode lists qualifying boards up to two reflections. On a square, transpose-equivalent boards may both be reported. Maximize mode reports the largest attainable score and may skip ties after establishing the incumbent. It does not list all boards reaching a lower cutoff. Each board line is row-major in the original orientation.

## Why the bound and completion are sound

Assign named copies of each letter to whole columns, from most common letters first. A branch has a quota of three tiles per column (four for the transposed comparison). An injective token sequence spelling a word dies when two consecutive tokens have assigned columns at distance greater than one. After each placement, OR the surviving witnesses of each word and sum the corresponding distinct-word weights. Every completion can play only these words. Upper bounds below cutoff can be discarded. Ordering copies of an identical letter by column avoids duplicate assignments. Compare the column sequence for each letter to its reflected sequence and retain its first differing canonical direction.

At terminal columns, enumerate all within-column permutations as bits. Their number is `(3!)^4 / 2 = 648` for the rectangle in the preferred orientation. Fix the first column's orientation to break the vertical flip. A trie enumerates injective named-token paths, intersecting an ordering mask with the mask of orders for which each consecutive pair is a king move. At each terminal word take the union of all such ordering masks. The sum of these per-word bits times their scores gives the exact score for each ordering, including repeated-letter boards. For 3×3, there are 108 lanes. In the transposed 3×4 comparison there are `(4!)^3/2 = 6,912` lanes.

## Crosschecks

* All 36,577 remaining 3×3 inventories at threshold 545 produced two oriented hits in the same dihedral orbit, with 10,849,728 column placements visited and 86,303 terminal classes scored. Both are equivalent to DES/LAT/PER.
* On ADEEILNPRSST at threshold 1651, both orientations obtained the same single hit equivalent to PERS/LATE/SIND. The column search visited 116,888 placements and scored 3,928 terminal classes. Row search visited 21,663 placements but scored 6,209 much wider terminal classes. Independently checking all 1,296 arrangements in the champion's own full column class gave maximum 1651 and class word union 3873; the geometric path-signature oracle independently returned the same union. The analogous 3×3 class gave 545 maximum and 732 union across 216 arrangements.
* Full maximize calls on ACCEOQRRSSTT, DEEILNPRSSTX and AEEIRRRSSTTT gave 713, 858 and 866, matching the prior exact named-tile engine.
* On the seeded 1,024 held-out 3×4 inputs all were excluded at 1651; the early-reflection search visited 3,775,049 placements and scored 693 exact classes. A separate 10 difficult negative bags required 20,151 exact classes. These runs do not certify every 3×4 inventory.
* Conditioning on three full 4-cell rows on the same 1,024 inputs visited 3,260,857 partial placements and scored 156,727 exact classes, taking 198.391s versus 1.969s with four 3-cell columns. Both runs excluded every input. Report wall time only as indicative on a shared machine.

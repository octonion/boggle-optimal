from pathlib import Path
import json
root=Path(__file__).resolve().parent
r=json.loads((root/'bounds-gcc15.json').read_text())
s=json.loads((root/'stage-costs.json').read_text())
l=json.loads((root/'leaf-costs.json').read_text())
t=json.loads((root/'two-blank-costs.json').read_text())
u=json.loads((root/'two-blank-repeated.json').read_text())
def ms(t): return 1000*t['seconds']/t['repeat']/t['boards']
rows=[]
for v in r['variants']:
 z=v['timing']; rows.append(f"| {v['name']} | {sum(x<=3625 for x in v['bounds'])} | {ms(z):.3f} | {z['table_bytes']/1048576:.2f} | {z['setup_seconds']:.3f} |")
control_ms=ms(s['control_timing'])
stages=[]
for x in s['stages']:
 stages.append(f"| {x['baseline']} → {x['candidate']} | {x['survivors']} | {x['additional_pruned']} | {x['ms_per_additional_prune']:.1f} |")
leaves=[]
for v in l['variants']:
 leaves.append(f"| {v['name']} | {v['pruned']}/144 | {ms(v['timing']):.3f} |")
med=u['median_seconds_per_corpus']; savings={k:100*(1-v/med['exact']) for k,v in med.items()}
leaf_exact_ms=1000*l['exact_timing']['seconds']/l['exact_timing']['repeat']/len(l['sample_indices'])
report=f'''# Review of boggle-optimal PR #2

Prepared November 16, 2026 (America/New_York).

The GCC 15 failure is fixed locally with a checked array write. No reachable
overflow was found at that instruction under the current supported input path.
The production patch preserves the bound, tests, benchmark scripts, and warning
flags. It also removes two unused private fields to allow the requested Clang
build with the same warnings-as-errors policy. No commit, push, PR comment, or
merge was performed.

The performance evidence supports testing forced window 4 as a selective
near-leaf stage. It does not support enabling expensive fragment checks at every
node, nor a claim to beat Vanderkam's prover.

## Scope and source

- [PR #2](https://github.com/octonion/boggle-optimal/pull/2)
- Inspected and tested head: `31ad52e53ebd15ca5c3614f2fc68e1f4877c7daf`.
- [Existing Actions run](https://github.com/octonion/boggle-optimal/actions/runs/41181509681).
- The head was rechecked after implementation; it was unchanged, open, unmerged.
- The second PR commit adds simultaneous one-cell synchronization (`--force`),
  so raw and synchronized bounds were evaluated separately.

## Smallest correction and safety argument

The only executable change needed for the GCC diagnostic is:

```diff
-                symbols_[id][j] = static_cast<uint8_t>(strings[id][j] - 'a');
+                symbols_[id].at(j) = static_cast<uint8_t>(strings[id][j] - 'a');
```

Two comment lines record the length invariant. The standalone patch is
`01-checked-fragment-write.patch`; this change alone compiled successfully with
GCC 15 under the previously failing flags.

The source-level invariant is:

1. `Dictionary::normalize` accepts only alphabetic normalized tile strings,
   folds `qu` into one `q`, requires at least three written letters, and permits
   at most 25 tiles. A valid normalized word therefore has at least two tiles.
2. The constructor validates a window of 2 through 6 before fragment generation
   and skips words longer than the grid (at most 16 cells).
3. `grams` uses `k = min(word.size(), size_t(length))`. Its substring loop uses
   `i + k <= word.size()`, so every generated fragment has exactly `k` symbols,
   with `2 <= k <= 6`. The small word-size limits also rule out index addition
   overflow here.
4. Reversal canonicalization, sorting, deduplication, interning, and copying
   into `strings` preserve fragment length.
5. `symbols_.resize(strings.size())` makes every outer `id` valid. The source
   read is guarded by `j < strings[id].size()`, and the preceding invariant gives
   `j < 6` for every write.

Thus the compiler diagnostic does not exhibit a reachable overflow in this
current path: GCC has lost the interprocedural length fact by the storage loop.
The original code nevertheless relies on that distant fact. `std::array::at`
checks the actual destination capacity and throws `std::out_of_range` before an
invalid destination reference is returned. In the inspected GCC 15 standard
library header, it explicitly tests `__n >= _Nm` before returning the element.
It makes the write safe even if the length assumption is later broken. It does
not purport to validate every earlier use of a hypothetical malformed fragment;
`patterns(gram)` also relies on the existing invariant.

For all valid fragments, the assigned bytes, IDs, orientations, requirements,
postings, paths, and score totals are identical. Nothing is truncated or
silently omitted. Consequently the mathematical bound
`U_k(P) = sum_w points(w) I(w,P) product_(g in G_k(w)) Q(g,P)` is unchanged.
The proof that each realizable word passes inventory and every required fragment
therefore still gives `score(B) <= U_k(P)` for every completion B. The forced
bound `max_a U_k(P[i=a])` is also unchanged. The added checks occur only during
construction, never during bound queries.

Clang 21 independently rejected the original `Scorer::rows_` and `cols_` fields
as unused under `-Werror`. `02-clang-unused-fields.patch` removes those two
members and their initializers. Constructor parameters still validate dimensions
and construct the same adjacency. This is a separate cleanup, not part of the
fragment algorithm fix. `boggle-optimal-pr2-fix.patch` combines both patches.

## Executed validation versus prior reports

All following results were executed in this review, not inferred from PR text:

| Configuration | Result |
|---|---|
| Original head, GCC 15.3.1, optimized strict warnings | Reproduced offset-6 `-Werror=stringop-overflow` |
| Checked-write fix alone, GCC 15.3.1 | Optimized compilation passed |
| Original head, Clang 21.1.8, optimized strict warnings | Failed on the two unused private fields |
| Combined patch, GCC 15.3.1 | Full `make test` passed |
| Combined patch, GCC 14.2.0 | Full `make test` passed |
| Combined patch, Clang 21.1.8 | Full `make test` passed |
| Combined patch, Clang ASan + UBSan | Full `make test` passed, leak detection disabled |
| LeakSanitizer enabled | Environment limitation: fatal ptrace error |
| Patch applicability and whitespace | Passed |

Optimized flags were `-O3 -std=c++17 -Wall -Wextra -Wpedantic -Werror`.
Sanitizers used `-O1 -g`, the same warnings, `-fsanitize=address,undefined`,
`-fno-omit-frame-pointer`, and `-fno-sanitize-recover=all`. No warning was disabled.
The local GCC 15 version is recorded exactly; the historical CI log shows GCC
15 headers but does not establish its exact compiler patch release.

Each full test run retained and passed the existing 15,625 exact 2×3 board
comparisons, 250 partial-bound checks, 729 independent synthetic-dictionary
scores, and all 4,096 partial boards at all five window lengths. It also passed
admissibility, both monotonicities, reflection checks, Qu/repeated-letter tests,
unknown symbols, invalid inputs, 26 simultaneous-letter comparisons, workspace
isolation, generation wraparound, and 4×4 path geometry. The synthetic dictionary
already includes six-tile fragments, so the upper capacity boundary is exercised.
No new test was needed merely to restate the standard `array::at` contract.

Separately, the existing GitHub run reported successful ENABLE2K verification
and benchmarking, a failed optimized build, and a successful sanitizer test step
inside a cancelled job. The PR description's earlier GCC 14.2/sanitizer reports
are historical claims; the new matrix above is independent execution. No fresh
GitHub Actions run was triggered.

## Reproducible performance evidence

Single-thread portable GCC 15 build in a virtual AMD EPYC 9V74 environment;
these are not measurements on the 5950X or Xeon Phi. ENABLE2K was fetched by the
unchanged repository script, with Git blob
`83bd20c6bc4fabe90d32cd6d84a91a27310f9499` and SHA-256
`{r['dictionary_sha256']}`. The incumbent scored 3,625.

The unchanged benchmark used seed 451800, 64 samples per family/depth, windows
4/5/6, and five repetitions. Incumbent one-blank masks are capped at 16, giving
1,104 distinct sampled patterns. Every pattern, bound, checksum, binary hash,
and timing is saved in `bounds-gcc15.json`. Pruning means bound <= 3,625, excluding
strict improvements but allowing ties.

| Method | Patterns pruned / 1,104 | Mean ms/query | Index + postings MiB | First setup seconds |
|---|---:|---:|---:|---:|
{chr(10).join(rows)}

The all-depth timing pass was exploratory: one short control compilation
 overlapped part of it. The subsequent survivor, leaf, and interleaved timing
passes ran sequentially. Timings are approximate, not statistical confidence
intervals. Reported table bytes exclude dictionary, geometry, requirements,
symbols, and workspace, so they are not total RSS. Window 6 setup also varied
across later runs, reaching approximately 5.2 seconds.

A separate experimental build bypassed fragment matching while retaining the
same sparse inventory loop. Its 1,104 values were asserted identical to inventory;
it took {control_ms:.3f} ms/query. This shows that much of the advantage over the
repository's dense inventory loop is an implementation advantage. Fragment
rejection can also avoid later inventory work, so its net query cost need not
be positive on every corpus. This control is not included in the production patch.

All tested methods pruned zero cases at 6, 8, or 10 fixed cells, and zero sampled
incumbent restrictions at every depth. Most gains came from uniform/common-letter
boards at 14 or 15 fixed cells. Thus aggregate pruning percentages substantially
overstate usefulness on difficult early classes.

The survivor timing experiment measures the cost of adding an entire stage after
the named baseline; it does not assume reuse of its previous intermediate work:

| Baseline → added stage | Survivors evaluated | Additional pruned | Stage ms / additional prune |
|---|---:|---:|---:|
{chr(10).join(stages)}

For an added filter costing T over a set and eliminating d survivors, it pays
only if the downstream work avoided on those d survivors exceeds T (plus
amortized setup). `T/d` is a break-even average, not an estimate of actual search
cost. This all-depth table argues for gating by depth/class rather than running
all stages everywhere.

## Exact completion near the leaves

For the 144 one-blank cases, all 3,744 completions were independently scored by
the production exact scorer. Every fragment bound was checked against its exact
completion maximum. Exact completion eliminated all 144 classes and took
{leaf_exact_ms:.3f} ms per parent, versus:

| Filter | Parents pruned | ms/parent |
|---|---:|---:|
{chr(10).join(leaves)}

Exact completion was both faster and stronger here. In particular, it settled
the incumbent restrictions that none of the fragment variants could settle.
The exact timing includes scoring all completions; Python's grouping into each
parent's maximum is outside the timed loop.

For 192 two-blank cases, all 129,792 completions were scored and all 192 exact
maxima were <= 3,625. The forced window-4 and window-5 filters eliminated 105 and
112 parents respectively; the remaining parents were completed exactly.
Three interleaved trials (three repetitions within each timed call) gave:

| Strategy | Median seconds / 192 parents | Change versus exact alone |
|---|---:|---:|
| Exact 676-completion evaluation | {med['exact']:.3f} | baseline |
| Forced window 4, then exact survivors | {med['patterns-4-forced']:.3f} | {savings['patterns-4-forced']:.1f}% faster |
| Forced window 5, then exact survivors | {med['patterns-5-forced']:.3f} | {savings['patterns-5-forced']:.1f}% faster |

These exclude setup and process startup. On the initial two-blank pass, raw
windows 4/5/6 and forced window 6 did not save evaluation time versus exact alone.
The repeated test therefore concentrated on the two promising cheap filters.
The small difference between forced windows 4 and 5 is not compelling evidence
for window 5, especially with its approximately 17-fold index/posting storage.
Table construction must be amortized across many parents; these timings alone
do not justify constructing a table for one small batch.

## Assessment

Keep the implementation available as an optional, selectively invoked bound.
The current evidence favors testing forced window 4 at two remaining blanks,
then using exact completion of survivors, and using exact completion directly
at one remaining blank. Window 5 gives no convincing practical advantage over
window 4 in the repeated comparison. Window 6 is not justified as a default by
its extra pruning, evaluation time, and roughly 1.54 GiB index/posting footprint.

No full-search speedup is established. The corpus is seeded synthetic sampling,
not the survivor distribution of an implemented optimality prover; letter-class
branching, incremental updates, cache behavior, and better exact residual
solvers could change the result. No Vanderkam comparison was run. The next useful
integration experiment is a complete small search or a frozen set of real proof
frontier classes, measuring total work with the selective filter on and off.

See `REPRODUCE.md`, the separate production and experimental patches, raw JSON,
source hashes, compiler versions, and logs for the full audit trail.
'''
(root/'REVIEW.md').write_text(report)

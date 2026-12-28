# Status and handoff

Last updated 2026-12-27, measured at `2ecf472` (`main`). Priorities and scope are in [GOALS.md](GOALS.md). This file records where things stand and what to do next. Update it when you finish an item or re-measure.

## Rules for this work

- **Keep Rosetta results local.** Do not pass `--upload` to `rosetta bench`, and do not use `rosetta/adapters/luacid.sh` (it posts bytecode to a remote service). Nothing from Verdance should be sent to the Rosetta developer's server.
- Work on a branch and open a pull request against `main` in `bllryy/Verdance`.
- Fix general causes, never a benchmark program. Every correctness fix needs a regression test that fails without it.

## How to measure

Rosetta must be checked out next to this repository (or set `ROSETTA_DIR`). The script rebuilds both and never uploads.

```sh
scripts/rosetta.sh correct            # or hostile | recovery | malformed
scripts/rosetta.sh correct --quick    # about 150 round trips, for a fast check
scripts/rosetta.sh correct --gallery  # also save failing programs and outputs
ctest --test-dir cmake-build-release  # after building all targets
```

Results land in `cmake-build-release/rosetta-results/`. The `O2g1+k590` and `O1g2+k663` profiles need the old compilers built once: in `rosetta/compilers`, run `./build.sh 0.7.0+luau590 0.12.3+luau663`.

Upstream Fission's published results are in `rosetta/site/results/fission-<tier>.json`. They use the same suite hash, so they can be compared test by test.

## Results

Public programs only, with no private seed. These are not comparable with the ranking percentages in `GOALS.md`, which include private programs.

Settings: Release build, `Verdance.CLI --vanilla-file <file> -o /dev/stdout`, default flags, Rosetta `d3c6f7f`, Luau 0.748.
Hardware: AMD Ryzen AI Max+ 395 (32 threads), 62 GiB, Debian 13, Clang 19.1.7.

| Tier | Passed | Wrong output | Refused | Fission 1.0.11-beta passed / wrong |
| --- | --- | --- | --- | --- |
| correct | 1123/1168 (96.1%) | 39 | 6 | 1074 / 94 |
| hostile | 722/1561 (46.3%) | 97 | 742 | 609 / 214 |
| recovery | 529/840 (63.0%) | 44 | 10 | 393 / 146 |
| malformed | 454/456 (99.6%) | 0 | 2 | 456 / 0 |

Recovery also has 257 outputs that behave correctly but miss the readability or type requirement. No program crashes or times out in any tier.

All 1462 tests pass in the Release build, apart from `Corpus: rosetta generated programs keep parity`, which is skipped.

## Done today

| Pull request | Change |
| --- | --- |
| #3 | `DeadArmPruner` no longer overflows the stack on long chains of writes to one local (`limits_jumps` segfaulted). Added `scripts/rosetta.sh`. |
| #4 | `print(s:match(p))` no longer becomes `local v = s:match(p); print(v)`. A Luau type hint on the method call's object was read as a typed local. |

CI: GitHub Actions passed for #3. The runs for the #3 merge, for #4 and for the #4 merge were cancelled by the repository owner, so #4 has only been verified locally.

## To do

Listed in suggested order. Counts are from the run above. "Cause" is stated only where it was traced.

1. **Extra `table.pack` / `table.unpack` reads (23 of 39 wrong answers in `correct`).** The output reads a `table` global the original never touched, which shows when a script watches or replaces globals. Cause: the variadic `SETLIST` fallback for `{ a, f() }` (`ASTLifter.cpp`, search `__r = table.pack(f())`) and the boxed-closure wrapper (search `local __box`). Simple constructors do not reproduce it; take a failing program from the gallery (`nasty30494`, `limits_upvalues`). The fix is probably to get these folded back into constructors, so it is not a small one.
2. **`table.concat` read early (4 wrong answers in `correct`).** Not investigated.
3. **Lying bytecode hints.** `O2g1+s4` passes 2 of 196 with 29 wrong. This profile makes several hints lie (`GETIMPORT` path, `FORGPREP` kind, capture mode, closure and table hints). Only one case was checked, a `GETIMPORT` path lie (`print` came out as `warn`). A wrong answer costs half a pass in the ranking and a refusal does not, so refusing when hints disagree, or trusting the one the VM uses, would help.
4. **`vector_imports` (all tiers except malformed).** `(vector.one).Dot` is printed as `vector.one.Dot`, which recompiles to a single import and changes function identity. The parentheses need to be kept.
5. **`debug_observable` (all tiers except malformed).** A function comes back renamed (`made` to `made_2`, `fact` to `fact_19`), which `debug.info` exposes. Cause not traced.
6. **`string_pack` in `hostile` (3 wrong).** #4 fixed it in `correct` and `recovery`. The hostile failures were not investigated.
7. **Refusals that upstream does not have.** `nested_inlining` (`B14 is shared by more paths than copies of it are allowed for`, also the two `malformed` losses), and `mut1-748`.
8. **Hostile coverage.** `O2g2+x7` passes 3 of 194, and `s1`, `s3` and `s4` are mostly refusals.
9. **Readability and types in `recovery`.** Of the 257 misses, the largest group is parameter and upvalue types not coming back, then token count, numeric `for` loops, nesting depth and added endless loops.
10. **Ask the Rosetta and Luaudit maintainers how to submit** (see `GOALS.md`). This is a question for the repository owner; do not submit anything without being asked.

Not done today: a Debug build, `clang-format` (not installed on that machine), and Luaudit.

## Debugging notes

- **Match the CLI's flags in tests.** The CLI defaults to `InferTypes | RecoverInline | RerollLoops`. `kProductionFlags` in `RosettaIntegrationRegressions.cpp` is `0`, and the #4 bug did not reproduce with it.
- `Verdance.CLI --decompile-test <file> --opt 2 --debug 2 --debug-notes` prints why the lifter kept some values as statements. Not every early return in `ASTLifter::MustMaterialize` logs a reason.
- `--disable-rewriter <name>` tells a rewriter bug from a lifter bug.
- `--decompile-test` writes `ir_out.txt` in the current directory, so run it from a scratch directory.
- The gallery truncates long sources, so large `limits_*` programs cannot be copied out of it.

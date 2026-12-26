# Goals

Verdance aims to be a serious, general-purpose Luau decompiler: correct first, readable second, fast third. Roblox bytecode is one supported input format, not the identity of the project.

## 1. Get on the leaderboards

Submit Verdance to [Luaudit](https://luaudit.pages.dev/#top) and [Rosetta](https://rosetta.wtf/leaderboard).

Upstream Fission is already listed on both. These are **upstream's** scores, not Verdance's, and they are the numbers to beat. Read on 2026-12-25.

| Benchmark | Fission 1.0.11-beta | Best listed |
| --- | ---: | ---: |
| Luaudit overall (V1.2) | 72.2% | 84.7% (Aster) |
| Rosetta correct | 89.49%, 7th of 10 | 99.64% (sunberry) |
| Rosetta hostile | 31.66%, 5th of 10 | 98.88% (sunberry) |
| Rosetta recovery | 38.33%, 8th of 10 | 87.85% (composite) |
| Rosetta malformed | 100% | 100% (several tied) |

- [ ] Get a clean Release build and a passing test suite on Linux.
- [ ] Run Rosetta locally. Its suite is public, and its `adapters/fission.sh` is a starting point for a Verdance adapter.
- [ ] Record Verdance's own scores here, with the commit and settings used.
- [ ] Ask each maintainer how to submit. Neither site documents a process for outside entries.
- [ ] Submit as "Verdance, a fork of Fission", once it scores differently from upstream. A renamed copy of the same decompiler is not a useful entry.

## 2. Clean up the repository

- [x] Remove executor scripts and anti-cheat material.
- [x] Remove the unpinned build bootstrap and disable inherited workflows.
- [x] Remove RbxCli branding from decompiled output.
- [x] Add a README and remove scratch files and dead documentation links.
- [ ] Make plain Luau the default everywhere, with Roblox naming and types opt-in. Roblox type inference is opt-in for the CLI and server. Roblox naming remains to be reviewed.
- [ ] Move Roblox-specific code behind one clear boundary (decoder, type inference, renamers) so the core does not depend on it.
- [ ] Rename or regroup Roblox-named samples and tests that really cover general Luau behaviour.
- [ ] Work through `CHECK_PENDING.MD`: turn what is still broken into issues and drop what is fixed.
- [ ] Make the build pass with GCC as well as Clang.
- [ ] Review and re-enable a minimal test workflow with pinned actions and read-only permissions.

Keep the Roblox decoder and environment support. Rosetta runs its programs in a Roblox-like environment, so deleting that support would hurt goal 1.

## 3. Get better benchmarks

Priorities come from where upstream loses points:

1. **Wrong output.** Rosetta takes half a pass away for each wrong answer but not for a refusal. Fission 1.0.11-beta had 308 wrong answers in the hostile tier, 199 in recovery and 117 in correct. Fix the cause where possible, and refuse cleanly where correctness cannot be established.
2. **Control flow.** Luaudit's CFA category is 25.7%, down from 52.3% in 1.0.10-beta. The two versions may have run different test sets, so confirm a regression before chasing one.
3. **Optimized code.** Luaudit's Optimization category is 50.6%.
4. **Names and recovery.** Luaudit's Renaming category is 12.7% and Recovery is 62.7%.
5. **Speed.** Continue `docs/DecompilerPerformancePlan.md`. Speed work must not change output.

Rules:

- Fix general causes. Never special-case a benchmark program; both sites use private tests to catch that.
- Every correctness fix gets a regression test that fails without it.
- Report the commit, settings and hardware with every number.

## 4. Support more reverse-engineering tools

The current plugin targets Binary Ninja. The aim is to replace it with IDA Pro if practical, or add Ghidra.

- [ ] Separate the tool-independent parts of `Verdance.BinaryNinja` (image layout, constants, naming) from the Binary Ninja API.
- [ ] Prototype **Ghidra** first. It is free and open source, so anyone can build and test it. Start with a loader and disassembly, and get decompiled text from the Verdance CLI or local server.
- [ ] Add **IDA Pro** next: a loader, a processor module and a pseudo-Luau view. This needs a licensed copy with SDK access to develop and test.
- [ ] Decide whether to retire the Binary Ninja plugin only after a replacement covers loading, disassembly and pseudo-Luau.

## Out of scope

- Script executors, injectors, cheats and anti-cheat bypasses.
- Bundling other people's game scripts without permission.
- Sending bytecode to remote services. The server stays bound to loopback.

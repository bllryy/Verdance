# AGENTS.MD, Verdance Project Init

## Project Init

- **Type**: native-lib + cli-tool (C++23, CMake 3.31+)
- **Lang**: C++23, Luau 0.748
- **Build (Release)**: `cmake -S . -B cmake-build-release -DCMAKE_BUILD_TYPE=Release && cmake --build cmake-build-release --target Verdance.CLI`
- **Build (Debug)**: `cmake -S . -B cmake-build-debug -DCMAKE_BUILD_TYPE=Debug && cmake --build cmake-build-debug --target Verdance.Tests`
- **Test**: `cmake --build cmake-build-debug --target Verdance.Tests && ctest --test-dir cmake-build-debug --output-on-failure`
- **Lint/format**: No scripts. Manually: `clang-format -i <file>`, `clang-tidy -p cmake-build-debug <file>`
- **CI**: `.github/workflows/ci.yml` builds and tests on GitHub-hosted Ubuntu 24.04 runners for pushes to `main` and `ci/**`, pull requests, and manual runs. The inherited workflows remain disabled.
- **Build toggles**: `CMakeLists.txt:10-24` (`USE_CCACHE`, `USE_MIMALLOC`, `PRODUCTION_BUILD`, `USE_LTO`, `ENABLE_ASAN`/`ENABLE_UBSAN`, `ENABLE_PGO_*`, `DEBUG_*`). Sanitizers and mimalloc change build behavior; check these before chasing a build-only difference.

Fresh builds use local dependency sources by default. To allow dependency downloads from the configured upstream repositories, add `-DVERDANCE_FETCH_DEPENDENCIES=ON` to the configure command. For offline builds, supply prepared sources with CMake’s `FETCHCONTENT_SOURCE_DIR_<UPPERCASE_NAME>` options.

## Command Order + Verification

1. `cmake -S . -B cmake-build-debug -DCMAKE_BUILD_TYPE=Debug` — configure, verify no CMake error
2. `cmake --build cmake-build-debug --target Verdance.Tests` — compile, verify no compile error
3. `ctest --test-dir cmake-build-debug --output-on-failure` — all tests pass
4. Format: `clang-format -i <changed files>` before commit
5. Tidy: `clang-tidy -p cmake-build-debug <changed files>` — verify no new warnings

## Architecture + Structure

- Pipeline: Deserializer → BytecodeLifter → ControlFlowAnalyzer → SSABuilder → ASTLifter → AST rewriters (`Verdance.Decompiler/include/Rewriters/`) → SourceGenerator. AST-to-AST rewrites go in a rewriter pass, not in ASTLifter.
- CMake targets: Verdance.Common (static) → Verdance.Decompiler (static) → Verdance.CLI (exe); Verdance.Server (static) + Verdance.Server.CLI (exe); Verdance.Fuzzing (exe, BUILD_FUZZING); Verdance.Tests (exe, BUILD_TESTING); Verdance.Batch + Verdance.Batch.Worker (exe, always built, Boost::json)
- Entry: `Decompiler::CommonDecompilerEntry` in `Verdance.Decompiler/src/Decompiler.cpp:573`
- Hot paths: `Verdance.Decompiler/include/Deserializer.hpp`, `src/BytecodeLifter.cpp`, `src/ASTLifter.cpp`, `src/ASTLifterInlining.cpp`, `src/ASTLifterInlineRegions.cpp`, `src/ASTLifterExpressions.cpp`, `src/ASTLifterConditions.cpp`
- No DLL exports — all static libs

## Conventions + Quirks

- `m_` prefix members, `k` prefix statics, `lp` prefix on Hungarian-lite params (e.g. `lpDeserialized`)
- PascalCase for types/fns, `#pragma once` in headers
- Error: ASSERT (libassert) for invariants, std::optional, DecompileResult enum. Malformed bytecode and budget overruns throw `Verdance::DecompilerError` (`BytecodeLifter.cpp:286`, `ControlFlowAnalyzer.cpp:91`, `SafetyGuard.hpp:38`), caught at the entry boundary. Hostile-input handling relies on this; do not convert those paths to return codes.
- Ownership: shared_ptr for AST tree, raw ptr for non-owning backrefs, value+vector for IR/CFG
- **Load-bearing FFlag**: the CLI's `main.cpp` enables all Luau-prefixed FValue<bool> flags (need for integer literal deserialization)
- **DenominatorAnalysis** = dominator analysis (`Verdance.Decompiler/include/DenominatorAnalysis.hpp`; non-standard naming)
- **Roblox bytecode**: opcode * 203, truncated to a byte (mod 256), via RobloxClientDecoder (`InstructionDecoder.hpp:21`)
- **Loop/CF fragility**: Fixing one pattern often breaks another. Always regress-check Samples/ after modifying CFA/SSABuilder/ASTLifter

## Project documents

- `GOALS.md`: priorities and scope
- `STATUS.md`: latest benchmark results, open work and debugging notes. Read it before picking a task
- `HARDFORK.md`: differences from upstream Fission
- `CHECK_PENDING.MD`: known decompilation bugs

## Unwritten Rules

- **Test gaps accepted**: V7-V8 decode untested (V9 covered by the loop in `Verdance.Tests/Decoding/BytecodeV10V12Decoding.cpp`); Roblox decoder untested end-to-end; error paths partly untested — don't assume coverage.
- **Production builds**: PRODUCTION_BUILD strips strings/functions. Changes affecting output verbosity must guard behind `#ifndef PRODUCTION_BUILD`
- **No codegen**: GetLuauBuiltinName (`BytecodeLifter.cpp:9`, 200+ switch) hand-maintained — add new ops there when extending LiftedOperation
- **const_cast hack**: `BytecodeLifter::LiftFunctionBytecodeInternal` (`BytecodeLifter.cpp:290`) and `ControlFlowAnalyzer.cpp:88` use `const_cast` to store `DeserializedFunction*` / leaders — intentional workaround, not a cleanup target
- **Inlining effect order**: `ASTLifterInlining.cpp:1254` — inlining must not move throws or effects past a staying statement. Check this before touching ASTLifter inlining.
- **Static lib only**: no DLL visibility macros ever — all targets are STATIC or EXE

## Testing strategy

Prefer integration tests for new features and regressions. Unit-only tests can mirror implementation details, enforce incorrect behavior, and pass while adjacent pipeline stages fail. At Verdance's scale, shared integration fixtures are simpler to maintain and provide stronger evidence than duplicating isolated setup and internal assertions across many unit tests.

Decompilation coverage should compile real Luau, run the production decompiler, recompile its output, and execute both versions in the real Luau VM. Compare observable results, mutations, call order, and errors using deterministic fixtures. Exercise relevant optimization and debug levels. Successful fixtures must execute successfully and produce observable evidence; matching empty traces, matching timeouts, or skipped comparisons do not establish correctness.

Test public behavior and stage contracts rather than incidental AST layouts, generated names, or node counts. Keep exact source assertions when source presentation is the contract, including `const` for immutable bindings and `local` for mutable bindings. Do not widen expectations to accept incorrect output, normalize away regressions, or change expected behavior merely to make tests pass. Preserve a failing regression before fixing its cause.

Do not construct isolated AST, IR, CFG, SSA, or rewriter fixtures. Produce inputs with the real Luau compiler or bytecode encoder, drive public stage APIs, and validate with the real consumer or an independent oracle. Decoder metadata tests should feed recovered metadata into an actual compiler/decompiler consumer. Malformed-input tests should exercise rejection through the public decompiler or request API.

Call returned functions when testing behavior. Observe table fields and identity explicitly rather than treating opaque or aliased serialization as evidence. Keep independent SSA/CFG invariants and historical bytecode contracts as component integration tests. Syntax and presentation tests establish compiler interoperability or output contracts; they do not establish execution parity. Calibrate test oracles using real compiled programs, including intentional divergent candidates and actual compiler errors. Avoid mocking the compiler, decompiler, rewriters, or VM.

> Minimize thinking tokens. Reason only as much as necessary. Do not loop, re-evaluate correct ideas, or generate long theoretical discussions. Prefer action and verification over endless deliberation. Be concise in both thinking and final response.

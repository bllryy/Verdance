# Verdance

Verdance is a Luau decompiler written in C++23. It turns compiled Luau bytecode back into readable Luau source.

It is an independent fork of [Fission](https://github.com/SecondNewtonLaw/Fission) by SecondNewtonLaw. See [HARDFORK.md](HARDFORK.md) for what changed and [GOALS.md](GOALS.md) for where it is going.

## Components

| Directory | Purpose |
| --- | --- |
| `Verdance.Decompiler` | Core library: lifting, control flow, SSA, AST rewriting and source generation |
| `Verdance.Common` | Shared bytecode reading and instruction decoding |
| `Verdance.CLI` | Command-line decompiler |
| `Verdance.Server` | HTTP server, bound to `127.0.0.1` only |
| `Verdance.Batch` | Batch and worker processing |
| `Verdance.BinaryNinja` | Optional Binary Ninja plugin |
| `Verdance.Fuzzing`, `Verdance.Tests` | Fuzzer and regression tests |

## Build

Linux x86_64, CMake 3.31 or newer, and Clang. GCC 14 currently stops on false-positive `-Warray-bounds` warnings, which the build treats as errors.

```sh
cmake -S . -B cmake-build-release -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DVERDANCE_FETCH_DEPENDENCIES=ON
cmake --build cmake-build-release --target Verdance.CLI
```

Dependency downloads are off by default. `VERDANCE_FETCH_DEPENDENCIES=ON` allows them; see [AGENTS.MD](AGENTS.MD) for offline builds.

## Use

```sh
# Decompile standard Luau bytecode
Verdance.CLI --vanilla-file script.luauc -o script.luau

# Compile source, then decompile it
Verdance.CLI --decompile-test script.luau
```

Run `Verdance.CLI --help` for every mode and option. Roblox-encoded bytecode is supported through separate input modes.

## Responsible use

Use Verdance on code you wrote or have permission to analyse, for example to recover lost source, study compiler output or do security research. It is not a script executor and contains no cheating or injection features.

## License

MIT. See [LICENSE](LICENSE). Original copyright belongs to SecondNewtonLaw.

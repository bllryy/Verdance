# Hard fork notes

Verdance is a hard fork of [Fission](https://github.com/SecondNewtonLaw/Fission), developed independently. The upstream MIT license and copyright notice are kept in [LICENSE](LICENSE).

## Differences from upstream

- **Name:** directories, namespaces, headers, targets and binaries are renamed to Verdance.
- **Platform:** developed on Linux x86_64 and built in CI on FreeBSD. Windows scripts and non-Linux release targets are removed.
- **CLI:** Windows-only calls are replaced with standard C++, so the CLI builds on Linux.
- **Content:** executor scripts, an anti-cheat dump and unused encoded Roblox samples are removed. An obfuscated fixture containing executor APIs is replaced with generated Luau.
- **Build:** the unpinned CPM bootstrap is replaced with CMake FetchContent, and dependency downloads are off by default.
- **Automation:** inherited GitHub workflows are disabled until they are reviewed. One new workflow builds and tests on FreeBSD.
- **Behaviour:** the CLI no longer runs Graphviz through a shell, and building the Binary Ninja plugin no longer installs it.
- **Branding:** decompiled output no longer mentions RbxCli.

## Kept on purpose

The Roblox bytecode decoder, type inference and related tests remain. They are one supported input format alongside standard Luau.

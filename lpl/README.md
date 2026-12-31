# Limitless Prototype Language (LPL)

LPL is a new language being developed for the Limitless Prototype ecosystem. Its syntax and semantics are designed independently; C++ is used only to implement its tools.

## Development status

This is the first implementation scaffold:

- A C++20 structural checker for early LPL content files.
- A written record of the syntax and rules established so far.
- A place to develop the parser, language runtime, and later tools.

The checker is **not yet a complete LPL interpreter or engine**. It currently checks structural delimiters and recognizes known declaration headers. It does not decode media payloads or execute instructions.

## Build

Requirements: CMake 3.20+ and a C++20 compiler.

From this directory:

```sh
cmake -S . -B build
cmake --build build
```

## Check an LPL file

```sh
./build/lpl-check path/to/file.lpl
```

On Windows, run `build\Debug\lpl-check.exe` or the corresponding configuration output.

## Design principles

- LPL has its own syntax; it is not C++ with renamed keywords.
- LPL must remain compatible with digital file types even when they do not have dedicated content structures.
- The `.lpl` extension is for program-readable LPL files.
- The `.lp` extension is for human-readable files.
- The LP engine is intended to read Data Paths (DP) directly when needed.
- User-defined syntax and rules are recorded before implementation decisions are made.

See [the current language notes](spec/v0.1.md).

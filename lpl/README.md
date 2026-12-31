# Limitless Prototype Language (LPL)

LPL is a language being developed for the Limitless Prototype ecosystem. It has its own syntax. C++20 is used to implement the LPL engine; it is not the language written inside .lpl files.

## Current engine

Version 0.2.0 introduces the first LPL parser. It reads .lpl files and builds an in-memory structure from the syntax currently defined.

Currently recognized structures:

- CONTENT entries containing TEXT, IMAGE, or AUDIO payloads.
- VIDEO entries containing numbered FRAME payloads.
- Nested FOLDER and ARCHIVE containers using SUBCONTENT.
- Folder names written with , NAME "..." .
- Payload blocks are retained as text and are not interpreted as media bytes.

The parser follows the examples in the current language notes (spec/v0.1.md). It does not invent rules for undefined LPL features.

## Run the engine

Requirements: CMake 3.20+ and a C++20 compiler.

From this directory:

```sh
cmake -S . -B build
cmake --build build
./build/lpl-engine path/to/file.lpl
```

On Windows, run the generated lpl-engine.exe from the build configuration directory.

The engine reports whether the file parsed and prints a structure summary.

## What is not implemented yet

- Executing LPL commands (the command syntax and execution rules are not defined yet).
- Decoding image, audio, or video payloads.
- Reconstructing 3D content.
- LP AI agent execution.
- Reading every possible digital format through a finalized general representation.

## File roles

- .lpl: program-readable LPL file used by the LP engine.
- .lp: human-readable file.
- DP: Data Path, handled directly by the LP ecosystem when that functionality is implemented.

LPL remains a separate language. C++ is only the implementation language of this engine.

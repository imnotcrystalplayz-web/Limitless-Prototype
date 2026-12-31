# Limitless Prototype

Experimental research into new approaches to digital information representation, storage, and exact reconstruction.

## Main implementation

The Limitless Prototype Centre is implemented in **C++20** and built with **CMake**.

### Build

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build --build-config Release --output-on-failure
```

The current code is an initial research scaffold. It does not claim unlimited storage capacity or completed lossless reconstruction.

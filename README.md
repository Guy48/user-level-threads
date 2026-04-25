# User-Level Threads Library

A lightweight user-level threading library implemented in C++ for Linux.

The library provides cooperative user-space threads with:

- thread creation and termination
- blocking and resuming threads
- sleeping for a fixed number of quantums
- thread ID reuse
- quantum accounting
- small demo programs and a basic test harness

## Supported environment

This implementation is Linux-oriented and targets **x86_64** with GNU-compatible toolchains.
It relies on POSIX signal/timer APIs and the internal layout used by `sigjmp_buf` on this platform.

## Repository layout

```text
.
├── CMakeLists.txt
├── demos
│   ├── demo_itimer.c
│   ├── demo_jmp.c
│   └── demo_singInt_handler.c
├── include
│   └── uthreads.h
├── src
│   └── uthreads.cpp
└── tests
    ├── CMakeLists.txt
    └── uthreads_tests.cpp
```

## Build

```bash
cmake -S . -B build
cmake --build build
```

This creates:

- `build/lib/libuthreads.a`
- `build/bin/demo_itimer`
- `build/bin/demo_jmp`
- `build/bin/demo_singInt_handler`
- `build/tests/uthreads_tests`

## Run tests

```bash
cd build
ctest --output-on-failure
```

The current test binary runs several scenarios in one executable, from basic initialization checks through thread blocking, sleeping, and TID reuse.

## Run demos

After building:

```bash
./build/bin/demo_itimer
./build/bin/demo_jmp
./build/bin/demo_singInt_handler
```

## Notes

- The library is designed for a small fixed maximum number of threads.
- The implementation uses `SIGVTALRM` and virtual-time scheduling.
- The demos are intentionally minimal and meant to illustrate the low-level APIs used by the library.

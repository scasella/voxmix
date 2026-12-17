# Security and Supported Inputs

`voxmix` is research-grade scientific compression software wrapping a frozen C++17 integer codec (`MixLab` / `ContextLab`). Use it on **trusted local arrays, OME-Zarr stores, and working directories**.

## Trust boundaries
- **Not hardened for untrusted network input:** Neither the Python wrapper nor the standalone C++17 reader (`voxmix/_frozen/read_mb.cpp`) has undergone a third-party security audit for hostile or fuzz-crafted streams. Do not expose `voxmix` as a public decompression service for untrusted uploads.
- **Local C++ compilation:** On first use per `(platform, compiler, source-hash)`, `voxmix` compiles the bundled frozen C++17 sources using `$CXX` (default `c++`) and caches the shared library under `~/.cache/voxmix` (override with `VOXMIX_CACHE_DIR`). Verify the repository before installing or running code.
- **Supported formats:** Unsigned `uint8` and little-endian `uint16` 3D `(Z, Y, X)` or 4D `(C, Z, Y, X)` arrays on little-endian CPUs. Maximum per-frame / per-chunk raw size is `128 MiB` (`1..65,535` per spatial axis, `1..8` channels for standalone frames; unlimited array size when chunked in OME-Zarr v0.5).
- **Integrity vs. authenticity:** Per-channel and outer CRC-32 checksums detect accidental corruption and bit flips. They do not provide cryptographic authenticity or tamper resistance.

## Reporting issues
If you discover a crash, memory-safety bug, or bit-exactness discrepancy, please open an issue on [github.com/scasella/voxmix/issues](https://github.com/scasella/voxmix/issues) with a minimal synthetic reproduction (never attach private or restricted microscopy data).

# voxmix

**Zero-weight, online adaptive lossless compression for 3D microscopy and [OME-Zarr v0.5](https://ngff.openmicroscopy.org/0.5/).**

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Docs: CC BY 4.0](https://img.shields.io/badge/Docs-CC%20BY%204.0-lightgrey.svg)](LICENSE-DOCS)
[![Python 3.11+](https://img.shields.io/badge/python-3.11%2B-blue.svg)](pyproject.toml)

[**Interactive Showcase & 14-Lab Chronicle**](https://scasella.github.io/voxmix/) · [**Launch Essay**](launch/ESSAY.md) · [**Data & Provenance**](DATA_AND_CREDITS.md) · [**Security & Limits**](SECURITY.md)

`voxmix` packages the frozen **MixLab** and **ContextLab** C++17 codecs as a multithreaded OME-Zarr v0.5 (Zarr v3) chunk serializer and standalone NumPy compressor. Every channel learns its own 3D spatial predictor, brightness-conditioned noise model, and sparse 16-bit intensity distribution **on the fly** using deterministic integer arithmetic—with **zero pretrained weights, zero GPUs, zero transmitted tables**, and an **82-line standalone C++17 decoder** ([`read_mb.cpp`](voxmix/_frozen/read_mb.cpp)).

---

## Headline Benchmarks

### 1. External Domain Frontier (`mix14` — 14 strictly unseen 3D microscopy volumes, 23.35 MB)
Across **42 fixed codec policies** (`FrontierAudit`, 1,827 bit-exact round trips), `MixLab` ranked **#1 in size** and beat every tested bioimaging, image, and video compressor on **14/14 holdout volumes** (and **30/30** including the `ctx16` cohort)—while **encoding 2.6× faster than lossless JPEG XL effort 9**:

| Codec | `mix14` Bytes | Without Allen (10 vols) | MixLab Saves | Single-Thread Enc / Dec |
|---|---:|---:|---:|---:|
| **`voxmix` (`MixLab`)** | **7,384,588** | **3,974,079** | — | 3.04 / 2.81 MiB/s |
| **`voxmix` (`ContextLab`)** | 7,460,996 | 4,027,329 | 1.02% | 5.53 / 4.77 MiB/s |
| JPEG XL lossless (effort 9, RGB) | 9,301,414 | 4,371,945 | **20.61%** *(23.20% fluor)* | 1.16 / 40.56 MiB/s |
| FFV1 v3 (GOP 24) | 9,751,095 | 4,664,018 | **24.27%** | 52.44 / 44.70 MiB/s |
| JPEG-LS (RGB) | 9,934,899 | 4,717,890 | **25.67%** | 113.16 / 140.07 MiB/s |
| JPEG 2000 lossless | 9,955,455 | 4,871,674 | **25.82%** | 26.01 / 26.32 MiB/s |
| Blosc2 Zstd-9 (byte shuffle) | 10,442,719 | 4,335,951 | **29.28%** *(8.35% w/o Allen)* | 10.71 / 1,501.48 MiB/s |
| HTJ2K lossless | 10,514,580 | 5,131,736 | **29.77%** | 182.20 / 294.39 MiB/s |
| Blosc2 Zstd-9 (bitshuffle) | 10,902,447 | 4,681,194 | **32.27%** | 17.96 / 1,691.22 MiB/s |
| TIFF Predictor 2 + Zstd-19 | 12,555,847 | 5,178,607 | **41.19%** | 9.23 / 619.84 MiB/s |

- Also beat **WebP (−7.09%)**, **H.264 QP 0 (−15.18%)**, and **HEVC lossless (−16.01%)** on all 6 eligible 8-bit volumes, and beat archival **ZPAQ 7.15 method 5** by **3.70%** across a 6-volume entropy-floor probe.
- **Modeled 1-PB cloud economics vs. Blosc2 bitshuffle** (\$0.023/GB-mo S3, \$0.09/GB egress, \$0.04/core-hr): avoids **150.7 TB** (**\$3,466/mo** storage, **\$13,561** per full egress) with **0.84-month cold break-even** (`0.39 months` for `ContextLab`).

### 2. Multithreaded OME-Zarr v0.5 Integration (`ZarrLab` — 11 brand-new unseen volumes, 29.20 MB)
Chunked `12 × 96 × 96` (1 physical channel per chunk, including Zarr v3 metadata, 5,852 bit-exact full/ROI/reader verifications, **0 worker-dependent byte differences**):

| Codec | Stored Bytes | Ratio | Saved vs. Blosc2 | 8-Worker Write / Read | ROI p50 (`6×64×64`, 8w) | Peak RSS (8w) |
|---|---:|---:|---:|---:|---:|---:|
| **`voxmix` (`MixLab`)** | **9,014,148** | **3.239×** | **33.18%** *(17.35% w/o Allen)* | **20.38 / 19.20 MiB/s** | **13.39 ms** *(p95 47.5 ms)* | 160.2 MiB |
| **`voxmix` (`ContextLab`)** | 9,107,884 | 3.206× | **32.48%** | **37.26 / 33.37 MiB/s** | **8.54 ms** *(4w)* | 161.7 MiB |
| Blosc2 Zstd-9 (byte shuffle) | 13,489,276 | 2.164× | — | 52.88 / 650.11 MiB/s | 0.69 ms *(4w)* | 173.7 MiB |
| Blosc2 Zstd-9 (bitshuffle) | 13,925,700 | 2.097× | −3.24% | 67.41 / 740.17 MiB/s | 0.58 ms *(4w)* | 167.9 MiB |

- **Linear parallel scaling:** `6.97×` decode speedup at 8 workers (`7.18` CPU-s/s), with **40.29% savings on Allen fluorescence**, **28.74% on COSEM EM**, **17.35% without Allen**, and **9.06% on SOCR**.
- `ContextLab` at 8 workers writes within **1.4× of Blosc2 Zstd-9’s write speed** (`37.3` vs. `52.9 MiB/s`) while shrinking archive size by **32.5%**.

> **Independent-instrument & full-scale generalization (`GeneralizeAudit` — 🟠 SCOPED PASS):** Tested frozen, unmodified on **6 independent acquisitions outside COSEM, Allen, and SOCR** (205.44 MiB across OpenCell live-cell confocal, Myers & Maître light-sheet, Royer Dragonfly spinning disk, CREMI-A serial-section TEM, and CLEM HeLa FIB-SEM; 5 large stacks up to `1250×1250` XY).

### 3. Independent Instruments & Full-Scale Stacks (`GeneralizeAudit` — 6 unseen volumes, 205.44 MiB)
8-worker OME-Zarr v0.5 stores (`16 × 128 × 128` chunks, including metadata) plus single-threaded whole-volume comparisons against the external champions:

| Codec | OME-Zarr (`16×128×128`, 8w) | Write / Read (8w) | Peak RSS | Whole-Stream (1t) | MixLab Saves (1t) | Strict Wins |
|---|---:|---:|---:|---:|---:|---:|
| **`voxmix` (`MixLab`)** | **102,435,332 B** (`2.103×`) | 14.82 / 13.44 MiB/s | **296.9 MiB** | **101,932,768 B** | — | — |
| **`voxmix` (`ContextLab`)** | 102,517,474 B (`2.101×`) | **27.91 / 24.00 MiB/s** | 299.6 MiB | 101,983,325 B | +0.05% *(+0.08% Zarr)* | 6/6 |
| JPEG XL lossless (effort 9, RGB) | — | — | — | 107,688,452 B | **+5.34%** *(1.7× faster enc)* | **6/6** |
| FFV1 v3 (GOP 24) | — | — | — | 113,480,764 B | **+10.18%** | **6/6** |
| HTJ2K lossless | — | — | — | 116,273,464 B | **+12.33%** | **6/6** |
| Blosc2 Zstd-9 (byte shuffle) | 123,675,050 B (`1.742×`) | 66.15 / 1,512.48 MiB/s | 310.6 MiB | 123,037,933 B | **+17.15%** *(+17.17% Zarr)* | **6/6** |
| Blosc2 Zstd-9 (bitshuffle) | 129,420,156 B (`1.665×`) | 85.54 / 1,534.17 MiB/s | 308.5 MiB | 129,355,261 B | **+21.20%** *(+20.85% Zarr)* | **6/6** |

- **Why `SCOPED PASS`:** `MixLab` won **6/6** individual volumes against every tested baseline (surviving leaving out any single stack), beat Blosc2 by **+17.17%** (`+31.88%` EM, `+11.60%` fluorescence; `+12.32%` omitting CREMI-A), and kept peak RSS at **296.9 MiB** (lower than Blosc2’s `310.6 MiB`!). Its pooled margin over JPEG XL effort 9 (`+5.34%`: `+6.09%` fluorescence, `+2.68%` EM) fell below our preregistered 10% `STRONG PASS` target, so we scope claims strictly to the measured acquisitions and modalities.
- **Key practical finding:** On these dense full-frame stacks, **`ContextLab` came within 0.08% of `MixLab` while writing 1.88× faster (`27.9 MiB/s`), reading 1.79× faster (`24.0 MiB/s`), and cutting `12×96×96` median ROI latency to `42.5 ms`** (vs. `70.3 ms` for `MixLab` and `165.0 ms` on `16×128×128`). Use `method="context"` as the general full-frame archival workhorse and `method="mix"` when maximum ratio on sparse 16-bit stacks matters.

---

## Quick Start

Requires Python 3.11+, a C++17 compiler (`c++`), and a little-endian CPU (tested on macOS arm64 and Linux x86-64 CI). On first use, `voxmix` compiles the frozen C++17 core once and caches it under `~/.cache/voxmix`.

```bash
pip install -e .
```

### Write and read an OME-Zarr v0.5 store
```python
import numpy as np
import voxmix

voxmix.set_workers(8)

# CZYX uint8 or little-endian uint16 array (3D ZYX is auto-promoted to C=1)
vol = np.zeros((2, 24, 192, 192), dtype="<u2")

# Choose method="mix" (smallest archive) or method="context" (~1.8x faster, ~1% larger)
voxmix.write(
    "sample.ome.zarr",
    vol,
    chunks=(12, 96, 96),
    method="mix",
    name="sample",
    spacing=(0.5, 0.25, 0.25),  # optional Z, Y, X micrometers
)

# Lazy random-access ROI read (opens seamlessly with plain `zarr.open_group` too)
arr = voxmix.open_image("sample.ome.zarr")
roi = arr[1:2, 10:14, 80:112, 80:112]
np.testing.assert_array_equal(roi, vol[1:2, 10:14, 80:112, 80:112])
```

### Standalone NumPy API & CLI
```python
blob = voxmix.compress(vol, method="mix")   # Standard MB01 frame (decodable by read_mb.cpp!)
restored = voxmix.decompress(blob)
assert np.array_equal(restored, vol)
```

```bash
voxmix encode volume.npy volume.ome.zarr --method mix --chunks 12 96 96 --workers 8
voxmix info volume.ome.zarr
voxmix decode volume.ome.zarr roi.npy --box 0 10 80 80 1 4 32 32 --workers 8
```

### Standalone 82-Line C++17 Decoder (Zero Python Required)
Any standalone `MB01` frame emitted by `voxmix.compress(..., method="mix")` decodes directly with zero external libraries:
```bash
c++ -O3 -std=c++17 voxmix/_frozen/read_mb.cpp -o read_mb
./read_mb frame.mb > restored.vox
```

---

## When to Use `voxmix` (and When Not To)

| Workload | Best Choice | Why |
|---|---|---|
| **General full-frame archival microscopy (recommended default)** | `voxmix` (`method="context"`, `12×96×96`, 8w) | Within **0.08–1.0%** of MixLab at **~1.8× higher speed** (27.9–37.3 MiB/s write, 24.0–33.4 MiB/s read; 42.5 ms full-scale ROI) |
| **Max compression on sparse 16-bit / cold archives** | `voxmix` (`method="mix"`, `12×96×96`, 8w) | Smallest lossless files across all 47 held-out stacks (−17–33% vs. Blosc2, −5.3–20.6% vs. JXL-9; 0.84-mo S3 break-even) |
| **Storage-conscious random 3D ROI access** | `voxmix` (`method="context"` or `"mix"`, `6×64×64`, 8w) | 8.5–13.4 ms median ROI on medium stacks (42.5–70.3 ms on full-frame `12×96×96`) while saving ~17–30% vs. Blosc2 |
| **Real-time microscope ingest / sub-ms interactive slicing** | `Blosc2` (`shuffle` or `bitshuffle`) | 650–1,690 MiB/s decode and ~0.5–0.9 ms warm ROI latency |

**Current boundaries:** Unsigned 8-bit and little-endian 16-bit integer arrays only (no `float32` support yet); stores require `voxmix` installed to decode custom Zarr v3 serializers; prototype is intended for trusted scientific inputs (see [`SECURITY.md`](SECURITY.md)).

---

## How It Works (and How We Got Here)

`voxmix` did not start as a microscopy codec. It started from a skeptical test of a viral geometric-compression post (**Owl Academy / SHD-CCP**) and evolved across **15 preregistered, SHA-256-frozen experiments** pairing **Codex (GPT-6)** with **Gemini 4 Neon (XHigh)** as an independent design reviewer—testing every hypothesis on unseen public data and publishing every failure:

1. **Causal 3D Integer OLS Predictor (`DeltaLab`):** Full-word 8/16-bit online ridge-OLS predictor using 2D neighbors plus the aligned `z−1` plane, with adaptive bias correction.
2. **Context-Adaptive Residual Entropy & Soft Sign Cues (`ContextLab`):** Seven hashed geometric context families + online integer logistic mixer; predicting the *sign* of prediction errors supplied ~64% of the geometric context gain.
3. **Adaptive Specialist Mixing (`MixLab`):** Combines two online specialists over the original intensity domain—a **brightness-conditioned logistic noise model** (empirical shot-noise width without camera calibration) and an **exact online Fenwick-tree sparse intensity prior** ($O(\log 65536)$ per decision, 1/1024 unseen-code pseudocount)—hedged against `ContextLab` via counterfactual log-likelihood ratios starting at −4 bits prior odds (worst regression across 14 holdout volumes: **1 byte**).
4. **Honest Negative Results Along the Way:** The literal 4-bit loom lost **63–0** to Zstd-9; explicit 48-symmetry cube folding inflated files by **+3.3–7.0%**; local displacement maps cost more bits than they saved; decoder-inferred motion (`TraceLab`) saved only **49 bytes** across 17.8 MB; and pre-launch headroom probes falsified further cross-channel (−0.037%) and single-channel bit-position (+0.058%) modeling before we wasted time building them.

Read the complete narrative in [`launch/ESSAY.md`](launch/ESSAY.md) or explore every round interactively at **[scasella.github.io/voxmix](https://scasella.github.io/voxmix/)**.

---

## Verify Locally

```bash
python -m unittest -v tests/test_voxmix.py

# Optional ASan/UBSan native stress suite (800 randomized round trips + Fenwick boundary audit)
c++ -std=c++17 -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all \
    voxmix/_frozen/sanitize.cpp -o sanitize_test && ./sanitize_test
```

## License & Citation

- Code: [MIT License](LICENSE) — Copyright (c) 2026 Stephen Casella.
- Reports, essay, and figures: [CC BY 4.0](LICENSE-DOCS).
- Upstream microscopy datasets retain their original licenses and are never redistributed here; see [`DATA_AND_CREDITS.md`](DATA_AND_CREDITS.md).

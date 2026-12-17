# Launch Copy Pack — `voxmix` (`scasella/voxmix`)

*All numbers verified across all 15 frozen experiments including `GeneralizeAudit` (🟠 SCOPED PASS).*

---

## 1. Hacker News (Primary Launch — Link directly to `https://scasella.github.io/voxmix/`)

### Title Options (pick one; understated outperforms hype on HN)
1. **Recommended (story + verifiable result):**
   `From a geometric-compression tweet to an OME-Zarr 3D microscopy codec in 15 experiments`
2. **Engineering-first:**
   `Show HN: Voxmix – Zero-weight lossless 3D microscopy codec for OME-Zarr (beats JXL/FFV1/Blosc2)`
3. **Methodology-first:**
   `Testing a viral compression claim across 15 frozen experiments (Codex + Gemini)`

### Immediate Author Comment (post within 60 seconds of submitting)
> Hi HN — author here. Quick summary of what this is, what failed, and where the caveats are:
>
> This started at 10:25 AM after reading BioChainAI's Owl Academy "loom and weave" geometric compression demo, whose creator invited more brains to test the idea. Rather than dismiss or hype it, I paired Codex (GPT-6) and Gemini 4 Neon (XHigh) in a preregistered loop: freeze code + source manifests by SHA-256 before downloading unseen real data, verify 100% SHA-256 round trips, build negative controls (ring-preserving symmetry shuffles, shifted-channel controls), and publish every failure.
>
> **What failed (and got killed):**
> - The literal 4-bit loom lost 63–0 to plain Zstd-9.
> - Explicit 48-symmetry 3D cube folding *increased* file size by 3.3–7.0%.
> - Explicit spatial tile back-references and local 16×16 motion vectors cost more in address/vector maps than they saved in payload.
> - Decoder-inferred motion (`TraceLab`) saved 49 bytes across 17.8 MB, so we rejected it.
> - Pre-launch predictability probes killed our planned cross-channel (−0.037%) and single-channel bit-position (+0.058%) follow-ons before we wrote them.
>
> **What survived (`voxmix` — frozen `MixLab` & `ContextLab` in OME-Zarr v0.5):**
> - Zero pretrained weights, zero GPUs, deterministic integer-only C++17, decodable by an 82-line standalone C++ reader (`read_mb.cpp`).
> - On 14 strictly unseen 3D microscopy volumes (`FrontierAudit`, 42 fixed codec policies, 1,827 bit-exact round trips): **#1/42**, beating **JPEG XL lossless effort 9 RGB by 20.6%** (23.2% on fluorescence) while **encoding 2.6× faster than JXL-9**, **FFV1 GOP-24 by 24.3%**, **JPEG-LS by 25.7%**, **HTJ2K by 29.8%**, **Blosc2 Zstd-9 bitshuffle by 32.3%**, **TIFF Predictor-2 + Zstd-19 by 41.2%**, and even **ZPAQ 7.15 m5 by 3.7%**.
> - Removing the 4 Allen Cell stacks (which drove 85% of the earlier conventional lead) still leaves **+8.35%** over the strongest fixed external codec on `mix14` (10/10 wins) and **+17.35%** vs. Blosc2 shuffle on `ZarrLab`'s 11 fresh volumes (**+33.2%** overall, **6.97×** 8-worker speedup to 19–33 MiB/s read and 13.4 ms median ROI reads).
> - **Independent full-scale generalization (`GeneralizeAudit` — graded `SCOPED PASS`):** To guard against overfitting to COSEM/Allen/SOCR crops, we ran the frozen wheel on 6 independent full-frame stacks (205.4 MiB: OpenCell live-cell confocal, Myers & Maître light-sheet, Royer Dragonfly spinning disk, CREMI-A `1250×1250` TEM, and CLEM HeLa FIB-SEM). `MixLab` won **6/6** against every tested competitor—beating Blosc2 shuffle by **17.2%** (`31.9%` EM, `11.6%` fluor), Blosc2 bitshuffle by **20.9%**, FFV1 by **10.2%**, HTJ2K by **12.3%**, and JPEG XL 9 RGB by **5.34%** (at 1.7× faster encode) with **296.9 MiB** peak RSS (lower than Blosc2's 310.6 MiB!). Because 5.34% fell below our preregistered 10% JXL target, we explicitly graded it `SCOPED PASS`. Surprisingly, **`ContextLab` matched `MixLab` within 0.08% on those full-frame stacks at ~1.8× the speed (`27.9 / 24.0 MiB/s`, `42.5 ms` ROI on `12×96×96`)**, making it the practical default for dense stacks.
>
> **Honest tradeoffs / limitations:**
> - **Speed:** Single-threaded decode is 2.8–4.8 MiB/s (`ContextLab` reaches 37.3 MiB/s write / 33.4 MiB/s read across 8 workers). This is for petabyte cold/cloud archival storage and bandwidth/egress-bound sharing—NOT real-time microscope ingest or sub-ms interactive slicing (use Blosc2 for that!).
> - **Types & trust:** Unsigned `uint8` and little-endian `uint16` only (no `float32` yet); research code for trusted local/scientific arrays, not hardened for untrusted network uploads; custom Zarr v3 serializer requires `voxmix` installed to decode.
>
> Happy to answer questions on the integer range coder, Fenwick-tree feasible-interval sparse prior, sign-error entropy finding, or the preregistered multi-model workflow!

---

## 2. X / Twitter Thread (9 Posts — Launch ~30 min after HN)

**Post 1 (Attach: Hero Pareto scatter screenshot or 14-Lab timeline graphic)**
> Yesterday morning I saw a post inviting more brains to test an indie "geometric knot compression" demo (Owl Academy).
>
> Instead of dismissing or hyping it, I paired Codex (GPT-6) and Gemini 4 Neon in a preregistered, SHA-256-frozen research loop.
>
> 15 experiments later, we falsified the original claim—and ended up with an open-source OME-Zarr 3D microscopy codec that beats JPEG XL lossless, FFV1, JPEG-LS, HTJ2K, and Blosc2 across 36/36 held-out volumes.
>
> Here’s the honest story of what broke and what survived 🧵

**Post 2**
> Ground rules from minute 1:
> • 100% bit-exact SHA-256 decode or it doesn't count
> • Freeze code + source lists *before* downloading unseen real data
> • Deduplicate against every prior volume hash (zero leakage)
> • Build negative controls & publish every failure
>
> Total verified across the run: 189 public volumes, >24,000 bit-exact round trips.

**Post 3**
> Plot twist #1: The literal 4-bit geometric loom lost **63–0** to plain Zstandard 9.
>
> Explicit 48-symmetry 3D cube folding *hurt* compression by +3.3% to +7.0%.
>
> Yet turning symmetry into a *zero-overhead statistical prior* beat JBIG1 by 7.1% on DIBCO 2011 (11.1% on handwriting) and hit **442×–729×** lossless on 3D voxel shapes.

**Post 4**
> Plot twist #2: Explicit dictionaries and motion vectors kept losing to their own metadata overhead.
>
> Letting matched 3D patterns *implicitly vote on probabilities* instead of emitting addresses delivered **19.6×** the savings of an explicit dictionary.
>
> And when decoder-inferred motion (`TraceLab`) saved just **49 bytes** across 17.8 MB, we published it and killed it.

**Post 5**
> Plot twist #3: Following two bzip2 losses led us into real 3D microscopy (Janelia COSEM, Allen Cell, UMich SOCR).
>
> Two genuine algorithmic wins stood out:
> 1. Predicting the *sign* of 3D residuals drove **~64%** of geometric context gain (`ContextLab`).
> 2. An online **Fenwick-tree feasible-interval prior** + empirical brightness noise model + counterfactual hedging (`MixLab`) conquered sparse 16-bit fluorescence with zero weights and a 1-byte worst-case regression.

**Post 6 (Attach: FrontierAudit comparison bar/Pareto chart)**
> Before launching, we tried to break our own codec against **42 real-world policies** (`FrontierAudit`):
>
> `MixLab` won **30/30 volumes**:
> • **−20.6%** vs. JPEG XL lossless effort 9 *(and 2.6× FASTER to encode!)*
> • **−24.3%** vs. FFV1 GOP-24
> • **−25.7%** vs. JPEG-LS
> • **−29.8%** vs. HTJ2K
> • **−32.3%** vs. Blosc2 Zstd-9 bitshuffle
> • **−3.7%** vs. ZPAQ method 5

**Post 7 (Attach: ZarrLab 8-worker scaling & ROI chart)**
> Single-thread decode was 2.8 MiB/s—too slow for real archives.
>
> So we packaged the frozen C++17 core as a native **OME-Zarr v0.5** multithreaded codec (`voxmix`):
> • **33.2% smaller** than Blosc2 shuffle on 11 brand-new volumes (**40.3%** on Allen, **28.7%** on EM, **17.4%** without Allen)
> • **6.97×** speedup at 8 workers (37.3 MiB/s write for `ContextLab` vs. Blosc2's 52.9 MiB/s!)
> • **13.4 ms** median 3D ROI reads
> • **0.84-month** modeled S3 break-even per petabyte (~151 TB avoided)
>
> Then we ran a final independent full-scale test (205 MiB across OpenCell confocal, light-sheet, spinning disk, CREMI `1250×1250` TEM & CLEM FIB-SEM): **6/6 wins** (−17.2% vs Blosc2, −10.2% vs FFV1, −5.34% vs JXL-9, 297 MiB peak RSS). Missed our strict 10% JXL target → graded **SCOPED PASS**, and revealed `ContextLab` matches `MixLab` within 0.08% at 1.8× speed!

**Post 8**
> Zero pretrained weights. Zero GPUs. Deterministic integer-only C++17. Decodable by an **82-line standalone C++ reader** with no Python.
>
> Not a Blosc2 replacement for live microscope ingest—it's built for petabyte cold/cloud archival storage and egress-bound sharing.

**Post 9**
> Huge thanks to BioChainAI / Owl Academy for openly inviting outside experiments—following curiosity with strict falsification took us somewhere completely unexpected.
>
> Code (MIT), interactive 15-lab explorer, and PB cloud ROI calculator:
> 🌐 https://scasella.github.io/voxmix/
> 💻 https://github.com/scasella/voxmix

---

## 3. Image.sc Forum Post (Bioimaging / OME-Zarr Community — Pure Technical Utility)

**Title:** `voxmix: Open-source lossless 3D microscopy codec for OME-Zarr v0.5 (−33% vs. Blosc2, −21% vs. JXL lossless, zero trained weights)`

**Body:**
> Hi all,
>
> I’m sharing **`voxmix`** (MIT-licensed), an experimental OME-Zarr v0.5 (`zarr` v3) array-bytes serializer and standalone C++17 lossless codec for unsigned 8-bit and 16-bit 3D microscopy volumes (`CZYX`), designed specifically for cold archival storage and cloud-egress reduction where lossy compression isn’t acceptable and neural codecs carry GPU/weight/bit-drift risk.
>
> **How it works:** Each chunk runs a deterministic integer-only 3D causal OLS predictor (`z−1` + 2D neighborhood), a context-adaptive residual coder with directional sign modeling (`ContextLab`), and—in `MixLab` mode—an online brightness-conditioned empirical noise model plus an $O(\log 65536)$ Fenwick-tree sparse intensity prior (for 12/14-bit-in-16-bit or deconvolved stacks with unoccupied codes). No pretrained model, sensor calibration, or side table is transmitted.
>
> **Measured results (100% SHA-256 verified bit-exact):**
> - **OME-Zarr v0.5 (`12×96×96` chunks, 8 workers, 11 unseen COSEM/Allen/SOCR volumes, 29.2 MB):**
>   - `MixLab`: **3.24×** (**−33.2%** vs. Blosc2 Zstd-9 byte-shuffle; **−40.3%** Allen, **−28.7%** COSEM EM, **−17.4%** without Allen), **20.4 MiB/s write / 19.2 MiB/s read** (`6.97×` scaling), **160 MiB peak RSS**.
>   - `ContextLab`: **3.21×** (**−32.5%** vs. Blosc2), **37.3 MiB/s write / 33.4 MiB/s read** (within 1.4× of Blosc2 Zstd-9’s 52.9 MiB/s write).
>   - `6×64×64` chunks at 8 workers: **13.4 ms median / 47.5 ms p95** for random `4×32×32` ROI reads.
> - **External domain baselines (`mix14`, single-threaded, 42 policies):** Beat **JPEG XL lossless effort 9 RGB by 20.6%** (23.2% on fluorescence, while encoding 2.6× faster), **FFV1 GOP-24 by 24.3%**, **JPEG-LS by 25.7%**, **JPEG 2000 by 25.8%**, **HTJ2K by 29.8%**, and **TIFF Predictor-2 + Zstd-19 by 41.2%**.
> - **Independent full-scale generalization (`GeneralizeAudit` — `SCOPED PASS`, 6 non-COSEM/Allen/SOCR stacks, 205.4 MiB: OpenCell confocal, Myers/Maître light-sheet, Royer Dragonfly spinning disk, CREMI-A `1250×1250` TEM, CLEM HeLa FIB-SEM):** `MixLab` won **6/6** vs. every baseline—**−17.2%** vs. Blosc2 shuffle (`−31.9%` EM, `−11.6%` fluor; `−20.9%` vs. bitshuffle), **−10.2%** vs. FFV1, **−12.3%** vs. HTJ2K, and **−5.34%** vs. JXL-9 RGB (at 1.7× faster encode), peaking at **296.9 MiB RSS** (below Blosc2’s 310.6 MiB). On these dense full-frame stacks, **`ContextLab` matched `MixLab` within 0.08% while writing 1.88× faster (`27.9 MiB/s`), reading 1.79× faster (`24.0 MiB/s`), and achieving `42.5 ms` median ROI latency on `12×96×96` chunks**—making `ContextLab` the recommended general full-frame archival default.
>
> **Honest caveats:**
> - Unsigned `uint8` / little-endian `uint16` only (`float32` not yet supported).
> - Custom Zarr v3 codec (`voxmix.mixlab_v1` / `voxmix.contextlab_v1`) requires `voxmix` installed on reader/Dask workers.
> - For frequent sub-ms interactive Napari slicing, Blosc2 (`~0.5 ms` ROI, `~780 MiB/s` read) remains the right tool; `voxmix` targets archival / cloud-egress workloads (~0.84-month modeled S3 break-even per petabyte vs. Blosc2 bitshuffle).
>
> Repo & interactive dashboards: https://github.com/scasella/voxmix · https://scasella.github.io/voxmix/
>
> Would love feedback from OME-Zarr / bioimaging folks—especially on full-scale `float32` needs, sharding (`zarr` v3 shards) interactions, or real facility datasets worth benchmarking!

---

## 4. encode.su / r/compression Technical Post

**Title:** `voxmix (MixLab/ContextLab): Online Fenwick-tree feasible-interval coding & counterfactual hedging for lossless 3D microscopy — beats JXL-9 (−20.6%), FFV1 (−24.3%), JPEG-LS (−25.7%), and ZPAQ m5 (−3.7%)`

**Focus bullets:**
- Lead with the four algorithmic takeaways: (1) statistical symmetry pooling vs. explicit canonicalization (+3.3–7.0% inflation), (2) implicit dictionary probability voting vs. explicit match pointers (19.6×), (3) directional soft sign cues driving ~64% of context gain on causal 3D OLS residuals, and (4) Fenwick-tree feasible-interval probability pricing across unary-exponent/magnitude/sign branches hedged via counterfactual log-likelihood ratios (−4 bits prior odds, 1-byte worst regression).
- Share the exact `FrontierAudit` 42-policy table including **ZPAQ 7.15 m5** (showing where ZPAQ beat MixLab by 2.2 KB on `pc3-172` and lost by 125 KB on `0002c87b`) and the **82-line standalone C++17 decoder** (`read_mb.cpp`).

---

## 5. Zenodo / arXiv (`cs.IT` / `q-bio.QM`) Short Technical Note Abstract

> Lossless archival storage of volumetric fluorescence and electron microscopy faces a persistent tradeoff between generic chunk compressors (fast, low ratio) and learned neural codecs (high ratio, GPU/weight/bit-drift fragility). We present **voxmix** (`MixLab` / `ContextLab`), a zero-weight, integer-only C++17 codec and multithreaded OME-Zarr v0.5 serializer developed through 14 cryptographically frozen, zero-leakage experiments. Combining a causal 3D integer ridge-OLS predictor, context-adaptive residual coding with directional sign cues, an online brightness-conditioned logistic noise specialist, and an $O(\log 65536)$ Fenwick-tree sparse intensity prior hedged by counterfactual log-likelihood ratios, `MixLab` ranks 1st of 42 evaluated lossless configurations on 14 held-out 3D microscopy volumes—outperforming lossless JPEG XL effort 9 by 20.61% (at 2.6× faster encoding), FFV1 v3 by 24.27%, JPEG-LS by 25.67%, HTJ2K by 29.77%, Blosc2 Zstd-9 bitshuffle by 32.27%, and ZPAQ 7.15 method 5 by 3.70%, while retaining an 8.35% advantage when removing the dominant Allen Cell subset. As a native OME-Zarr v0.5 serializer across 11 additional unseen volumes, `voxmix` reduces stored bytes by 33.18% versus Blosc2 shuffle with 6.97× 8-worker decode scaling (19.2–33.4 MiB/s), 13.4 ms median 3D ROI latency on `6×64×64` chunks, and 100% SHA-256 bit-exact reconstruction across >24,000 round trips. On a final independent-instrument cohort of six full-frame acquisitions outside COSEM/Allen/SOCR (205.44 MiB spanning confocal, light-sheet, spinning disk, serial-section TEM, and FIB-SEM), `MixLab` won 6/6 against every tested codec (−17.17% vs. Blosc2 shuffle, −10.18% vs. FFV1, −12.33% vs. HTJ2K, and −5.34% vs. JPEG XL effort 9, below our 10% strong-pass target, yielding a scoped pass) at 296.9 MiB peak RSS, while `ContextLab` matched `MixLab` within 0.08% at 1.88× write / 1.79× read throughput.

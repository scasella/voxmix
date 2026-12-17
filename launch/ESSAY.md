# From a Viral Geometric-Compression Tweet to an OME-Zarr 3D Microscopy Codec in 15 Preregistered Experiments

*By Stephen Casella (`@scasella`) · December 2026*

At 10:25 AM on December 16, 2026, I pasted a link to a curious web demo into a coding session. The post—from an indie geometric-computing project called **Owl Academy**—described compressing 64-bit cubes with "Fox–Artin weaves" and a "loom" symmetry rule, ending with an open invitation: *"I've been trying to figure out how to do this, would be cool to get some help. I'm almost there but I'd love more brains on this."*

Ordinarily, an engineer glances at a wild compression claim, mutters *pigeonhole principle*, and scrolls on. Instead, I wondered what would happen if we took the geometric intuition seriously—not to hype it and not to dunk on it, but to **stress-test it under strict scientific hygiene** using two frontier AI models from rival labs: **Codex (GPT-6)** writing C++17/Python codecs and running local benchmarks, paired with **Gemini 4 Neon (XHigh)** acting as an adversarial design partner proposing mathematical pivots and falsification controls.

We set four non-negotiable rules from Round 1:
1. **Bit-exact or it doesn't count:** Every single encoded file must decode back to the exact input SHA-256, with all headers, selectors, and metadata charged to the total.
2. **Pre-download SHA-256 freezes:** Lock the code, parameters, and target source list *before* downloading unseen real-world data—and deduplicate every new volume and physical channel against every prior volume hash so zero test leakage creeps in.
3. **Mandatory negative controls:** Whenever a mechanism looks promising, build a scrambled or shifted control to prove *why* it worked.
4. **Publish every failure:** If an idea loses, record the exact byte count and kill it.

Fifteen experiments, **189 verified public volumes**, and **>24,000 bit-exact SHA-256 round trips** later, we falsified almost every piece of the original claim—and ended up with **`voxmix`**, an installable, multithreaded **OME-Zarr v0.5 lossless 3D microscopy codec** that beats **JPEG XL lossless effort 9** across every tested holdout (**−20.6%** on `mix14` at **2.6× faster encoding**; **−5.34%** across 6 independent full-frame instruments at **1.7× faster encoding**), beats **FFV1** (**−10.2% to −24.3%**), beats **HTJ2K** (**−12.3% to −29.8%**), and shrinks **Blosc2 Zstd-9 OME-Zarr stores by 17.2% to 33.2%**—with zero pretrained weights, zero GPUs, and an 82-line standalone C++17 decoder.

Here is the honest map of what died, what survived, and why it worked.

---

## Act I: Falsifying the Loom, Finding Real Geometry (Rounds 1–5)

**Round 1 (`SymmetryLab`)** tested the literal Owl Academy 4-bit mirror loom on real files (Canterbury corpus, GNU Unifont, DIBCO document masks, Kodak photos). **It lost 63–0 to plain Zstandard 9.**

Instead of stopping, Gemini proposed reframing geometric symmetry from a *lossy folding rule* into a **zero-overhead statistical prior**: predict pixels on a coarse-to-fine checkerboard and pool probability counts across all 8 dihedral symmetries (D4 rotations and reflections) plus polarity inversion—then verify the claim against **five ring-preserving shuffled controls** that keep bucket sizes identical while breaking real geometry.

The result surprised us. On 16 held-out **DIBCO 2011** binary page masks, `SymmetryLab` achieved **23.08× lossless compression**, beating **JBIG1 (ITU-T T.82)** by **7.07% overall** and **11.10% on handwritten pages**, and beating every shuffled control 16/16. Isolated symmetry sharing contributed 0.92% on top of the multiscale checkerboard predictor.

**Round 2 (`CubeLab`)** pushed the exact same question into 3D using 4×4×4 voxel kernels and all **48 symmetries of the cube**. This produced our first major negative law:
- **Explicit geometric folding** (rotating each cube into canonical form and transmitting its orientation tag) **expanded files by +3.26% to +6.95%**.
- **Statistical symmetry sharing** (zero orientation bits transmitted) beat every conventional baseline on **23 of 24** held-out 3D volumes, reaching **442.4×** on sparse voxelized shapes (**34.6% smaller than JBIG1**) and **6.20×** on CT/grayscale scans.

**Rounds 3–5 (`ScaleLab` → `AdaptLab` → `FieldLab`)** extended 48-symmetry prediction across four spatial scales (`32³→16³→8³→4³`), measuring **41.33% cross-scale exact geometric recurrence** (3.37× above random chance) and hitting **729×** on 256³ voxel shapes. Then `AdaptLab` uncovered our second reusable algorithmic insight:
- An **explicit 48-symmetry 3D dictionary** found 268,992 exact/near-exact tile matches, but forcing matches **inflated files by +230 KB** and economical pointers saved just **1,788 bytes**.
- Letting matched dictionary entries **implicitly vote on the next bit’s probability**—transmitting zero dictionary addresses—saved **35,090 bytes (19.6× more)**.

By Round 5 (`FieldLab`), adding online integer probability mixing beat every conventional compressor on 10 of 12 unseen volumetric datasets—except for two embarrassing losses to `bzip2` on 3D microscopy (*Chromosome* and *Fly brain*).

---

## Act II: Following Two Losses Into 3D Microscopy (Rounds 6–12)

Those two losses sent the entire project down a rabbit hole into real petabyte-scale bioimaging archives: **Janelia COSEM** (8-bit FIB-SEM electron microscopy), **Allen Institute for Cell Science** (3-channel 16-bit hiPSC fluorescence), and **University of Michigan SOCR** (confocal PC3 & fibroblast stacks).

- **Rounds 6–8 (`RankLab` → `ChannelLab` → `EchoLab`)** diagnosed the losses (sparse intensity alphabets and cross-channel correlation) and tested per-channel mode selection plus exact repeated-plane/tile back-references. On a yeast dataset with 10 duplicated Z-slices, exact plane detection slashed size by **39.27%**—but on 12 fresh primary microscopy volumes, 6,800 exact tile matches saved 15,364 payload bytes at a **24,178-byte map penalty**. Another confirmation of our metadata law: on noisy microscopy, explicit back-reference addresses almost always lose.
- **Round 9 (`DeltaLab`)** broke out of the slow byte-lane bitplane architecture with a clean pivot: a **full-word 8/16-bit causal raster integer-OLS predictor** (11 taps across causal 2D neighbors and the aligned `z−1` plane) coding exact signed residuals. Single-pass encoding jumped **58× faster** (`21.4 MiB/s`) while shrinking total size **11.48%** below the best conventional baseline. Local 16×16 motion vectors again failed the metadata test (19,628 B of motion maps to save 5,353 B of payload).
- **Round 10 (`TraceLab`)** tested whether the decoder could *infer* sub-pixel displacement from causal neighbors with zero transmitted motion maps. Mathematically it worked—and across 17.8 MB of held-out microscopy it saved **49 bytes (0.00078%)**. We published the result and rejected it as a default.
- **Round 11 (`ContextLab`)** kept `DeltaLab`’s exact predictor and signed residuals completely unchanged and upgraded only the residual entropy coder: seven hashed geometric context families, a recursive local error-scale surface, and continuous **soft sign cues** mixed via online integer logistic regression. On 16 unseen microscopy volumes, `ContextLab` cut **8.12%** off identical residuals across **24/24 physical channels**, beating the best conventional per-file baseline by **17.65%**. The surprise: **predicting the *sign* of prediction errors accounted for ~64% of the geometric context gain**—directional overshoot across cell boundaries and PSF blur is strongly predictable even when error magnitude looks symmetric.
- **Round 12 (`MixLab`)** targeted `ContextLab`’s remaining weakness on sparse 16-bit confocal stacks (where camera ADC scaling and deconvolution leave 50–70% of 16-bit codes empty). Keeping the predictor identical, `MixLab` added two online zero-weight specialists evaluated over the exact feasible intensity intervals of every residual branch:
  1. **Empirical fluorescence noise model:** Learns signed drift and width across 8 bins per brightness octave without knowing camera gain.
  2. **Online Fenwick-tree sparse intensity support:** Exact $O(\log 65536)$ cumulative counts of previously seen intensities with a 1/1024 unseen-code pseudocount so novel values remain legal anywhere in the stream.
  3. **Counterfactual log-likelihood hedging:** Starts at −4 bits prior odds favoring `ContextLab` and keeps training both models even when one receives near-zero weight. Across 14 unseen volumes, `MixLab` improved **10/10 fluorescence volumes** (saving 2.46% on PC3 and 19.19% vs. best conventional overall) while holding worst-case regression on dense EM controls to **1 byte**.

---

## Act III: Trying to Break Our Own Codec (`MixLab-diagnostic` → `FrontierAudit` → `ZarrLab`)

At the end of Round 12, we stopped celebrating and tried to **falsify our own release candidate**. A forensic audit of 27 CSVs across all 12 labs revealed two glaring vulnerabilities:

1. **Corpus concentration:** Four Allen Cell volumes supplied **85.08%** of `MixLab`’s 19.19% lead over conventional compressors (removing Allen dropped the gap to **6.18%**).
2. **Missing real-world baselines:** Since Round 2, we had only compared against general-purpose byte codecs (`gzip`, `bzip2`, `xz`, `zstd`, `Lorenzo+zstd`) and `ZFP`—never against actual bioimaging, 2D image, or 3D slice-video standards!

So we preregistered **`FrontierAudit`**—freezing 42 codec configurations and strict GREEN / AMBER / RED stopping rules before running 1,827 bit-exact round trips on the 14 `MixLab` holdout volumes (`mix14`) and 16 `ContextLab` volumes (`ctx16`):

| Codec | `mix14` Bytes | Without Allen | MixLab Saves | Single-Thread Enc / Dec |
|---|---:|---:|---:|---:|
| **`MixLab`** | **7,384,588** | **3,974,079** | — | 3.04 / 2.81 MiB/s |
| **`ContextLab`** | 7,460,996 | 4,027,329 | 1.02% | 5.53 / 4.77 MiB/s |
| JPEG XL lossless (effort 9, RGB) | 9,301,414 | 4,371,945 | **20.61%** *(23.20% fluor)* | 1.16 / 40.56 MiB/s |
| FFV1 v3 (GOP 24) | 9,751,095 | 4,664,018 | **24.27%** | 52.44 / 44.70 MiB/s |
| JPEG-LS (RGB) | 9,934,899 | 4,717,890 | **25.67%** | 113.16 / 140.07 MiB/s |
| JPEG 2000 lossless | 9,955,455 | 4,871,674 | **25.82%** | 26.01 / 26.32 MiB/s |
| Blosc2 Zstd-9 (byte shuffle) | 10,442,719 | 4,335,951 | **29.28%** *(8.35% w/o Allen)* | 10.71 / 1,501.48 MiB/s |
| HTJ2K lossless | 10,514,580 | 5,131,736 | **29.77%** | 182.20 / 294.39 MiB/s |
| Blosc2 Zstd-9 (bitshuffle) | 10,902,447 | 4,681,194 | **32.27%** | 17.96 / 1,691.22 MiB/s |
| TIFF Predictor 2 + Zstd-19 | 12,555,847 | 5,178,607 | **41.19%** | 9.23 / 619.84 MiB/s |

The audit returned a unanimous **GREEN**:
- `MixLab` ranked **#1 of 42**, winning **14/14** on `mix14` and **30/30** across all 30 volumes—**and encoded 2.6× faster than lossless JPEG XL effort 9** (`ContextLab` encoded **4.8× faster** than JXL-9 while remaining 19.8% smaller).
- Even without Allen, `MixLab` beat every tested fixed domain codec by **+8.35%** (10/10 wins, 95% clustered CI `+5.96% to +13.34%`).
- Even heavy archival **ZPAQ 7.15 method 5** was **3.70% larger** than `MixLab` across the 6-volume probe.
- Crucially, our pre-registered headroom probes **saved us from chasing dead Round-13 tweaks**: the least-significant magnitude bit across the 8 heaviest channels averaged **0.9904 bits/decision** (forward conditioning recovered just +0.058%), rank-space maps incurred a −31.5 KB net penalty, and shifted-controlled cross-channel conditioning on Allen yielded **−0.037%**. The remaining bottleneck wasn't compression math—it was **throughput and bioimaging ecosystem packaging**.

So in **`ZarrLab`** we wrapped the exact untouched frozen C++17 codecs into a native **OME-Zarr v0.5 (Zarr v3)** multithreaded serializer and benchmarked **11 brand-new unseen volumes** (29.20 MB, 5,852 full/ROI/reader checks):
- **33.18% smaller** than Blosc2 Zstd-9 shuffle (`3.239×` vs. `2.164×`), **40.29% smaller on Allen**, **28.74% smaller on EM**, and **17.35% smaller without Allen**.
- **6.97× decode scaling at 8 workers** (`20.4 / 19.2 MiB/s` for `MixLab`; **`37.3 / 33.4 MiB/s` for `ContextLab`**, within 1.4× of Blosc2’s 8-worker write speed!) with **zero worker-dependent byte differences** and ~160 MiB peak RSS.
- **13.39 ms median** random 3D ROI latency on `6×64×64` chunks at 8 workers.

---

## Act IV: Independent Instruments & Full-Scale Reality Check (`GeneralizeAudit` — 🟠 SCOPED PASS)

One legitimate objection remained: from Round 9 through `ZarrLab`, every microscopy test came from small crops (`160×160×24` or `192×192×24`) drawn from the same three repositories (COSEM, Allen, SOCR). Would the frozen wheel hold up on **completely different labs, microscopes, and full-frame volumes**?

We froze **`GeneralizeAudit`** before downloading **6 completely independent acquisitions (205.44 MiB uncompressed)** across five distinct modalities—**OpenCell** live-cell confocal (`2×32×600×600`, 16-bit), **Myers** light-sheet (`1×48×773×665`, 16-bit), **Royer** Dragonfly spinning disk (`3×75×444×331`, 16-bit), **Maître** light-sheet (`1×15×729×729`, 8-bit), **CREMI-A** serial-section TEM (`1×24×1250×1250`, 8-bit), and **CLEM HeLa** FIB-SEM (`1×32×512×512`, 8-bit)—deduplicated against all 183 prior records (excluding `UroCell` cleanly as `float32`) and scored against strict preregistered thresholds (`≥15%` vs. Blosc2, `≥10%` vs. JXL-9, `≥75%` JXL wins, `<512 MiB` peak RSS):

- **What passed:** `MixLab` won **6/6** individual volumes against **every** tested competitor (and stayed ahead of both Blosc2 and JXL even when omitting any single acquisition!). In 8-worker OME-Zarr v0.5 stores (`16×128×128`), it beat **Blosc2 shuffle by +17.17%** (`+31.88%` EM, `+11.60%` fluorescence; `+20.85%` vs. Blosc2 bitshuffle) while peaking at **296.9 MiB RSS**—*less* memory than Blosc2 (`310.6 MiB`) even on `1250×1250` full-frame stacks! In whole-stream single-thread comparisons, it beat **FFV1 GOP-24 by +10.18%** and **HTJ2K by +12.33%** (6/6 each).
- **What humbled us (and earned `SCOPED PASS`):** Against **JPEG XL effort 9 RGB**, `MixLab` still won **6/6** (and encoded **1.7× faster**), but its pooled margin narrowed from `20.6%` on `mix14` to **`+5.34%`** (`+6.09%` fluorescence, `+2.68%` EM)—missing our preregistered 10% `STRONG PASS` threshold. Leaving out `CREMI-A` also narrowed the Blosc2 store advantage to `+12.32%`. So we keep claims honestly scoped to the measured modalities rather than declaring universal dominance.
- **The surprise practical hero (`ContextLab`):** On these dense full-frame stacks, **`ContextLab` matched `MixLab` within 0.08%** (`102.52` vs. `102.44 MB`!) while writing **1.88× faster (`27.9 MiB/s`)**, reading **1.79× faster (`24.0 MiB/s`)**, encoding **3.2× faster than JXL-9**, and cutting `12×96×96` median ROI latency to **`42.5 ms`**. That clarifies the exact real-world guidance: **`ContextLab`** is the default archival workhorse for dense full-frame stacks; **`MixLab`** earns its extra compute on sparse 16-bit fluorescence (like SOCR PC3); and **`Blosc2`** remains unbeatable for sub-millisecond interactive slicing.

---

## What Actually Matters Here

1. **For petabyte-scale bioimaging archives:** Scientists cannot risk lossy artifacts on primary microscopy data, and neural lossless codecs carry GPU dependencies, multi-hundred-MB weights, and 20-year bit-drift risk. `voxmix` shows you can get **online per-volume statistical adaptation** with pure deterministic integer CPU math and an 82-line C++ decoder—avoiding **~151 TB per petabyte** relative to Blosc2 bitshuffle (a modeled **0.84-month S3 break-even**, or **0.39 months** with `ContextLab`).
2. **For lossless codec designers:** Four portable ideas stood up across 14 frozen benchmarks—**statistical symmetry priors over explicit canonicalization**, **implicit probability voting over explicit dictionary addresses (19.6×)**, **soft residual-sign context modeling (~64% of context gain)**, and **online Fenwick-tree feasible-interval coding with counterfactual LLR hedging**.
3. **For how AI-assisted R&D can work without fooling itself:** Most "AI scientist" demos fail because one model overfits toy benchmarks and narrates victory. Pairing two models adversarially—one building and running, one designing falsification controls—inside a cryptographically frozen, zero-leakage loop let us go from a skeptical morning tweet to an OME-Zarr v0.5 codec that beats JPEG XL, FFV1, HTJ2K, and Blosc2, while throwing out every tempting idea that failed the numbers.

Try the package, audit every SHA-256 checkpoint, or explore the 15-stage interactive showcase at **[github.com/scasella/voxmix](https://github.com/scasella/voxmix)** and **[scasella.github.io/voxmix](https://scasella.github.io/voxmix/)**.

*Thank you to BioChainAI / Owl Academy for openly inviting outside brains to explore geometric compression—even though the path led somewhere completely unexpected, the spark was real.*

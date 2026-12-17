# Data, Provenance, and Credits

## Licensing separation
- **Source code:** MIT License — Copyright (c) 2026 Stephen Casella (see [`LICENSE`](LICENSE)).
- **Prose, technical reports, essay, and original figures:** CC BY 4.0 (see [`LICENSE-DOCS`](LICENSE-DOCS)).
- **Upstream microscopy datasets:** Never redistributed in this repository. Every public dataset referenced by benchmark manifests remains governed solely by its original provider terms and license below.

## Research origin and attribution
This project grew out of an open-minded empirical investigation inspired by reading BioChainAI’s [Owl Academy loom and weave page](https://biochainai.github.io/Owl-Academy/Library/Department%20V/Fractal_Processing/Loom_Weave.html), whose creator invited outside brains to test geometric compression ideas. Our first experiment tested the literal 4-bit loom (which lost 63–0 to Zstandard 9), then followed the empirical evidence across 14+ preregistered, hash-frozen experiments (`SymmetryLab` → `MixLab` → `FrontierAudit` → `ZarrLab`). `voxmix` makes no claim of compatibility with SHD-CCP and makes no performance claim about that protocol.

### Human and AI collaboration
- **Project lead & experimental direction:** Stephen Casella (`@scasella`)
- **Cross-lab preregistered research loop:** Implementation, frozen benchmarking, and verification were executed with **Codex (GPT-6)** paired with **Gemini 4 Neon (XHigh)** via the `agy` CLI as an independent design reviewer and adversarial control designer (proposing ring-preserving symmetry shuffles, implicit dictionary probability voting, feasible-interval Fenwick coding, counterfactual hedging, and audit controls). Every measurement comes exclusively from deterministic local code execution; runtime compression and decompression have zero AI or network dependencies.

## Public dataset providers (no pixels redistributed)
All real microscopy evaluations download pinned byte ranges or public objects directly from upstream archives and verify SHA-256 digests locally. Review upstream provider terms before downloading for your own use case:

- **Janelia Research Campus — COSEM on AWS:** Cell Organelle Segmentation in Electron Microscopy (`recon-1/em/fibsem-uint8/s0`), accessed December 2026. [Registry](https://registry.opendata.aws/janelia-cosem/) · [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
- **Allen Institute for Cell Science:** *hiPSC Single-cell Image Dataset* (2021), Allen Cell Imaging Collections on AWS (variance-project raw OME-TIFFs), accessed December 2026. [Registry](https://registry.opendata.aws/allen-cell-imaging-collections/) · [Citation policy](https://www.allencell.org/citation-policy.html) · [Terms of use](https://www.allencell.org/terms-of-use.html). *Note: Allen Institute terms describe research and noncommercial use; no commercial license for Allen Institute content is conveyed by this project.*
- **University of Michigan — SOCR 3D Cell Morphometry Project:** Confocal PC3 and fibroblast stacks. Copyright 2016– Regents of the University of Michigan, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Kalinin et al. (2018), *3D cell nuclear morphology*, [DOI: 10.1109/CVPRW.2018.00304](https://doi.org/10.1109/CVPRW.2018.00304).
- **Earlier research lineage corpora (Rounds 1–8):** Canterbury Corpus, GNU Unifont 18.0.02, DIBCO 2009 & 2011, Kodak PhotoCD, VolGallery & IAPR TC-18, ImageJ/Fiji/PyVista/scikit-image, Digital Rock Physics Benchmarks, Image Data Resource (IDR OME-NGFF), and Cell Tracking Challenge 3D.
- **Independent-instrument generalization cohort (`GeneralizeAudit`, 6 acquisitions, 205.44 MiB, accessed 17 December 2026):**
  - **CZ Biohub OpenCell (`OpenCell-AAMP`):** Leonetti lab live-cell confocal (`2×32×600×600`, 16-bit). [AWS Registry](https://registry.opendata.aws/czb-opencell/) · [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/) · Cho et al., *Science* 2022 (`10.1126/science.abi6983`).
  - **Myers lab Tribolium (`Myers-Tribolium`):** Light-sheet (`1×48×773×665`, 16-bit via Zenodo Aydin catalog). [Zenodo 18686251](https://zenodo.org/records/18686251) · CC0 1.0 (CARE) · Weigert et al., *Nature Methods* 2018 (`10.1038/s41592-018-0216-7`).
  - **Royer lab Zebrafish (`Royer-Zebrafish`):** Dragonfly spinning-disk confocal (`3×75×444×331`, 16-bit). [Zenodo 18686251](https://zenodo.org/records/18686251) · [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
  - **Maître lab Mouse Blastocyst (`Maitre-Blastocyst`):** Time-lapse light-sheet (`1×15×729×729`, 8-bit). [Zenodo 18686251](https://zenodo.org/records/18686251) · CC BY-NC-SA 4.0 (file-specific) · Dumortier et al., *Science* 2019 (`10.1126/science.aaw7709`).
  - **CREMI Sample A (`CREMI-A`):** TEMCA2 adult fly brain serial-section TEM (`1×24×1250×1250`, 8-bit). [CREMI](https://cremi.org/data/) · CC BY-NC 4.0 (FAFB raw EM) · Zheng, Lauritzen et al., *Cell* 2018 (`10.1016/j.cell.2018.06.019`).
  - **CLEM HeLa (`CLEM-HeLa`):** Peddie, Domart, Collinson FIB-SEM (`1×32×512×512`, 8-bit, Krentzel subset from EMPIAR-10819). [Zenodo 7936982](https://zenodo.org/records/7936982) · [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
  - *Note:* `UroCell` was excluded pre-scoring as `float32` (NIfTI type code 16). Three fluorescence examples share the Zenodo Aydin catalog deposit; all 6 were used strictly as deposited integer grids with no pixels redistributed.

## Runtime and optional dependencies
`voxmix` requires only `numpy`, `zarr>=3.0`, and a C++17 compiler (`c++`). Optional benchmark/comparison dependencies (`blosc2`, `tifffile`, `imagecodecs`, `zstandard`, `zfpy`, `Pillow`, `ffmpeg`, `zpaq 7.15`) are not vendored and retain their own upstream licenses.

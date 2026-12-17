# Pre-Push Publish Checklist (`scasella/voxmix`)

All 15 frozen experiments—including `GeneralizeAudit` (`🟠 SCOPED PASS`, 6/6 wins across 205.44 MiB independent full-frame stacks)—are integrated and verified in `work/voxmix/`.

## Ready-to-Run Git & GitHub Pages Steps

```bash
cd path/to/voxmix
git init -b main
git add .
git commit -m "Initial public release: voxmix v0.1.0 (frozen MixLab/ContextLab OME-Zarr v0.5 codec + 15-experiment chronicle)"
```

1. **Create public repository** `https://github.com/scasella/voxmix` and push `main`.
2. **Confirm GitHub Actions CI passes green** on both `ubuntu-latest` (including ASan/UBSan stress suite) and `macos-latest` across Python 3.11 and 3.13.
3. **Enable GitHub Pages:** Settings → Pages → Source: `Deploy from a branch` → `main` / `/docs` → verify `https://scasella.github.io/voxmix/` and all 9 bundled dashboards load cleanly.
4. **Create GitHub Release `v0.1.0`:** Attach the frozen reproducible experiment ZIPs (`SymmetryLab.zip` through `MixLab.zip`, `MixLab-diagnostic.zip`, `FrontierAudit.zip`, `ZarrLab.zip`, `GeneralizeAudit.zip`) as permanent release assets (~7 MB total) and optionally archive the release on Zenodo for a citable DOI.
5. **Rollout sequence (midweek ~8:30–9:30 AM ET):**
   - Submit `https://scasella.github.io/voxmix/` to **Hacker News** and post the Day-1 author comment from `launch/LAUNCH_COPY.md` within 60 seconds.
   - Post the **9-post X/Twitter thread** (~30 min later), tagging BioChainAI / Owl Academy graciously.
   - Post tailored technical summaries on **Image.sc** (OME-Zarr / bioimaging) and **encode.su / r/compression** (Days 1–2).

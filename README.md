# Strata `v1.12` — AMD RX 7000 Series (`gfx11`) + Qwen4 Edition

Performance-focused Windows x64 fork of [Niko1221/Strata](https://github.com/Niko1221/Strata) (`v0.2.42` / engine `0.1.94`) stripped down and specialized exclusively for **AMD Radeon RX 7000 Series (RDNA3: `gfx1100`, `gfx1101`, `gfx1102`)**, **AMD Zen 3 (`-march=znver3`)**, and **Qwen4 (`q4_lite`)**.

> **Scope:** All non-AMD / non-Qwen4 backends, models, and unused quant templates have been removed (~1.89M lines pruned, `strata.exe` cut from **617.7 MB -> 70.2 MB**). Built for Windows x64 + AMD RX 7000 (`gfx11`) + AVX2/BMI2/FMA CPUs.

## Regular-Use Desktop Benchmark — Tested on RX 7700 XT 12 GB (`gfx1101`)

Tested on **AMD Radeon RX 7700 XT 12 GB (`gfx1101`) + Ryzen 7 5700X3D + 48 GB DDR4-3200 (Windows 11)** under **regular desktop use (normal apps open)**, Qwen4-35B-A3B `GSQ-RCO-Q3_K` + `DFlash2`, deterministic `--temperature 0`, zero manual env vars. Every new version is re-benchmarked on this card and replaces the previous row/column below.

| Metric | OG Strata `v0.2.41` (`0.1.93`) | `v1.11` (`RX 7700 XT`) | **`v1.12` (`RX 7700 XT`)** | Gain vs OG |
|---|---|---|---|---|
| **Binary Size (`strata.exe`)** | 617.7 MB | 70.2 MB | **70.3 MB** (`21.7 MB` zipped) | **8.8x smaller** |
| **GPU Expert Cache** | 3,105 slots (3.57 GiB) | 4,386–4,407 slots (5.05 GiB) | **4,908 slots (5.63 GiB)** | **+1,803 slots (+58.1%)** |
| **16K Prefill (`16,073` tok)** | 1,286.1 tok/s (12.50 s) | 2,339.6 tok/s (6.87 s) | **2,359.7 tok/s (6.81 s)** | **+83.5% faster** |
| **16K TTFT** | 13.04 s | 7.70 s | **7.63 s** | **-5.41 s (-41.5%)** |
| **16K Decode (`256` tok)** | 29.39 ms/win (90.8 tok/s) | 22.00 ms/win (107.7 tok/s) | **21.74 ms/win (109.5 tok/s)** | **+35.2% faster/win** |
| **16K CPU Expert Misses** | 4.87/layer (8.71 ms/rd) | 2.07/layer (3.66 ms/rd) | **1.76/layer (2.96 ms/rd)** | **-63.9% misses / -66.0% CPU** |
| **Short Prefill (`870` tok)** | — *(338 tok: 287.6)* | 804.0 tok/s | **779.1 tok/s (peak 886.2)** | — |
| **Short Decode (`384` tok)** | 28.03 ms/win (106.1 tok/s) | 22.33 ms/win (137.5–140.8 tok/s) | **22.06 ms/win (144.6 tok/s, peak 148.6)** | **+27.1% faster/win** |
| **DFlash2 Draft Stage** | 2.60 ms/rd (410 MiB) | 2.23–2.29 ms/rd (356 MiB) | **2.20–2.28 ms/rd (356 MiB)** | **-13.8% time / -54 MiB** |

## What Is Baked In by Default on `gfx11`

All RX 7000 optimizations are baked into `engine/include/strata/core/gfx11_extra.hpp` and `generate.cpp` (every switch remains overridable via environment variables):

- **RX 7000-Only Engine Customizations (`v1.12` — `v0.2.42` / `0.1.94` base):**
  - **Upstream `v0.2.42` (`0.1.94`) engine + server sync:** conversation spill SSD cap preservation across restarts, `ple_raw_dev` VRAM accounting & `ple_copy` relayout sync, lent expert slot restore in partial prefill layout, `DFlash2` `loop_tap_pass` gate, serve STOP/batch window fixes, HTTP/1.1 chunked SSE framing, XML/number tool-arg & closed-thinking content fixes
  - **In-place packed Q8_0 dense weights (`STRATA_Q8_INPLACE=1`)** — packs all 110 Q8_0 decode matrices in-place for `+0.0 MiB` VRAM instead of `+1,275.0 MiB`, unlocking **4,908 GPU-resident expert cache slots** (`5.63 GiB` on 12 GB RX 7700 XT at `--vram-reserve-mib 960`)
  - Tuned free PCIe-miss VRAM admission (`STRATA_ADAPT_FETCH=2`, `STRATA_ADAPT_FETCH_MIN=0.5`, `STRATA_ADAPT_FETCH_MARGIN=0.25`) — cuts CPU expert misses by over half at 16K
  - Built-in Windows real-time scheduler guard (`WinRtGuard`: `HIGH_PRIORITY_CLASS` + `timeBeginPeriod(1)` via `winmm.dll`, opt-out via `STRATA_WIN_RT=0`) — eliminates desktop-app preemption jitter (`+13%` faster window with apps open)
  - Pruned `iq_kernels.cu` template instantiations to Qwen4 GGUF/pack formats only (`Q2_K`, `Q3_K`, `Q4_0/1`, `Q4_K`, `Q5_0/1`, `Q5_K`, `Q6_K`, `Q8_0`, `IQ4_XS`, `Q4_S`)
  - Host-wide `STRATA_CPU_OPT_ZNVER3=ON` across `strata_kernels_cpu`, `strata_quant`, and `strata_engine` (`-march=znver3 -mtune=znver3 -mbmi2 -mfma -mf16c`)
  - 0-ULP AVX2 Zen 3 multi-token & `nt=1` `Q2_K`/`Q3_K`/`Q5_K` CPU expert kernels, surgical RDNA3 KQP decode/sampler unlock, async DFlash2 context overlap, dynamic `STRATA_PCIE_BALANCE=1`, `STRATA_Q6_PACKED=0` (`#11202`)
  - Engine audit fixes: `run_layer_major` ring-slot wrap clobber fix + Windows WDDM 1.2 s TDR escape guards on all 4 GPU spin-wait kernels
- **Upstream `v0.2.41` + Stacked RDNA3 / HIP Fixes:**
  - `#11185` (`Q2_K`/`Q3_K` FP16 WMMA fused prefill), `#11268` (Windows HIP verify-graph submit), `#11313` (copy-pool deadlock), `#11196` (`!m.f16_io` `ldx` guard), `#10911` (mixed-slot residency restore), `#10884` (DFlash2 prefix image key), `#11228` (conversation spill), `#11314` (per-turn reasoning restore), `#11229` (Web chat reload), plus `#10777–10779`, `#10787`, `#10818–10819`, `#11153`, `#11157–11159`, `#10584`, `#11204`.

## Downloads

Grab prebuilt Windows x64 (`gfx1101` RX 7700 XT / RX 7800 XT) zips from [Releases](https://github.com/Gilgusi/Strata/releases):
- **`exe-only` zip (~20 MB):** Fast drop-in if you already have Strata / ROCm 10.2 DLLs.
- **`win64` zip (~645 MB):** Full standalone bundle including ROCm 10.2 runtime DLLs.

## Building on Windows (ROCm 10.2 + Clang + Ninja)

```powershell
cmake -S engine -B build -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_HIP_ARCHITECTURES=gfx1101 `
  -DSTRATA_ENABLE_HIP=ON `
  -DSTRATA_GEOMETRY=q4_lite `
  -DSTRATA_CPU_OPT_ZNVER3=ON
cmake --build build --target strata -j
```

*(Use `gfx1100` for RX 7900 XT/XTX or `gfx1102` for RX 7600/XT; set `-DSTRATA_CPU_OPT_ZNVER3=OFF` on non-Zen-3 CPUs.)*

## Recommended Launch Flags (12 GB RX 7700 XT)

```text
--host-core last --aux-cpus auto --vram-reserve-mib 960 --kv-resident 16384 --prefill 8192 --draft dflash2 --spec 6 --draft-cap 5 --draft-conf 0.25 --lookup-chain 2
```

*(Omit `--pcie-frac` so `STRATA_PCIE_BALANCE=1` auto-tunes. Keep `--vram-reserve-mib 960` (or `1024` with heavy GPU apps) on 12 GB Windows WDDM cards so `dflash2` weights stay resident in VRAM alongside the expanded `STRATA_Q8_INPLACE=1` expert cache.)*

## Contributing, Benchmarking & AI Agents

- **Contributors & Pull Requests:** PRs are welcome! See [CONTRIBUTING.md](CONTRIBUTING.md) for commit guidelines, test checks, and the consistent ABBA benchmarking protocol.
- **AI Coding Agents:** Read [AGENTS.md](AGENTS.md) before making changes (repo scope, build flags, rejected levers, and release rules).

## License & Credits

MIT License. Based on [Niko1221/Strata](https://github.com/Niko1221/Strata) and its community contributors.

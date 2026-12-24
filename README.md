# Strata — AMD RX 7000 Series (`gfx11`) + Qwen4 Edition

Performance-focused Windows x64 fork of [Niko1221/Strata](https://github.com/Niko1221/Strata) (`v0.2.41` / engine `0.1.93`) stripped down specifically for **AMD Radeon RX 7000 Series (RDNA3: `gfx1100`, `gfx1101`, `gfx1102`)** and **Qwen4 (`q4_lite`)** with **AMD Zen 3 (`-march=znver3`)** host tuning.

> **Scope:** All non-AMD / non-Qwen4 backends and models (Apple Metal, Intel SYCL, NVIDIA CUDA, Desktop Electron app, Muse-Glimmer, NemoChonk, DeepSeek-V4.1, Hy4-Flash, Ling-3.2, Inkling-2) have been removed to keep the codebase lean, fast to build, and tuned solely for AMD RDNA3 + Qwen4.

## Key Optimizations (Baked In by Default on `gfx11`)

All benchmark-proven RX 7000 settings are baked into `engine/include/strata/core/gfx11_extra.hpp` (and remain overridable via environment variables):

- **Upstream `v0.2.41` base (`b931c3063`):** `#11036` unified single-pass disk startup, `#11104` mid-PCIe CPU-miss threshold fix, `#11116` slow-SSD spill watchdog heartbeat, `#11129` Windows HIP `/DELAYLOAD`, redesigned Web UI + Hebrew RTL KaTeX fix, `POST /v1/completions`, config `max_tokens` cap.
- **Stacked RDNA3 / HIP PRs & Fixes:**
  - `#11185`: `Q2_K`/`Q3_K` FP16 WMMA fused prefill for `gfx11`
  - `#11268`: Immediate `cudaStreamQuery(stream)` in Windows HIP `LaunchWorker` / `HostGraphLaunch` (`#9144` WDDM verify graph submit stall fix)
  - `#11313`: Windows HIP `conversation_copy.hpp` copy-pool mutex deadlock fix
  - `#11228`: Persistent conversation spill equal-length snapshot retention
  - `#11196`: Guard `ldx` with `!m.f16_io` in `prefill.cpp` (prevents FP16/BF16 clash between `STRATA_HIP_PROMPT_F16=1` and `STRATA_PF_HCDOWN=1`)
  - `#10911` & `#10884`: Full GPU expert residency restore after elastic KV trim + DFlash2 prefix-reuse image key matching
  - `#11314` & `#11229`: Per-turn `_restore_reasoning` prefix-cache fix + Web chat reload persistence
  - `#10777`, `#10778`, `#10779`, `#10787`, `#10818`, `#10819`, `#11153`, `#11157`, `#11158`, `#11159`, `#10584`, `#11204`
- **Custom RX 7000 + Zen 3 Engine Optimizations:**
  - `STRATA_CPU_OPT_ZNVER3=ON` by default across `strata_kernels_cpu`, `strata_quant`, and `strata_engine` (`-march=znver3 -mtune=znver3 -mbmi2 -mfma -mf16c`)
  - 0-ULP AVX2 Zen 3 multi-token & `nt=1` `Q2_K`/`Q3_K`/`Q5_K` CPU expert kernels (`STRATA_KQ256=1`, `STRATA_KQ256_ZEN3=1`, `STRATA_KQ256_NT1=1`, `STRATA_Q2_BITPLANE=1`)
  - Surgical RDNA3 KQP decode/sampler unlock (`STRATA_HIP_KQP_DEC=1`, `STRATA_HIP_KQP_SAMPLER=1`) + async DFlash2 context overlap (`STRATA_DF2_OVERLAP_CTX=1`)
  - Dynamic PCIe/CPU miss balancing (`STRATA_PCIE_BALANCE=1`), free PCIe-miss VRAM admission (`STRATA_ADAPT_FETCH=2`, cuts CPU misses `-15%` to `-18%`), and `STRATA_Q6_PACKED=0` (`#11202`)
  - Engine audit fixes: `run_layer_major` multi-group ring-slot wrap clobber fix + Windows WDDM 1.2 s TDR escape guards on all 4 GPU spin-wait kernels

## Measured Performance (RX 7700 XT 12 GB `gfx1101` + Ryzen 7 5700X3D, Qwen4-35B-A3B GSQ-RCO-Q3_K)

Deterministic `--temperature 0` bracketed A/B runs (`--vram-reserve-mib 640 --kv-resident 16384 --prefill 8192 --draft-conf 0.25`, zero manual env vars):

| Metric | `v0.2.40` + `#11185` | `v0.2.41` Super V2 Base | **RX 7000 Edition (Final)** | Gain vs `v0.2.40` |
|---|---|---|---|---|
| **GPU Expert Cache** | 3,672 slots | 3,672 slots (4.21 GiB) | **4,022 slots (4.62 GiB)** | **+350 slots** |
| **16K Prefill (`16,073` tok)** | 1,541 tok/s | 2,081 tok/s | **2,322 tok/s** | **+50.7%** |
| **16K Decode Window** | 27.63 ms/win | 26.58 ms/win | **22.69 ms/win** (`107.5 tok/s`, `2.53` CPU exp/layer) | **+21.8% faster/win** |
| **Short Decode (`338 -> 256` tok)** | 93.9 tok/s | 121.7 tok/s | **132.4 tok/s** (`22.75 ms/win`) | **+41.0%** |
| **CPU Expert Pool** | 27.5 GB/s | 34.4 GB/s | **36.0 GB/s** (`4.47 ms/round` @ 16K) | **+30.9%** |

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

*(Change `-DCMAKE_HIP_ARCHITECTURES` to `gfx1100` for RX 7900 XT/XTX or `gfx1102` for RX 7600/XT; set `-DSTRATA_CPU_OPT_ZNVER3=OFF` on non-Zen-3 CPUs.)*

## Recommended Launch Flags (12 GB RX 7700 XT)

```text
--host-core last --aux-cpus auto --vram-reserve-mib 640 --kv-resident 16384 --prefill 8192 --draft dflash2 --spec 6 --draft-cap 5 --draft-conf 0.25 --lookup-chain 2
```

*(Omit `--pcie-frac` so `STRATA_PCIE_BALANCE=1` dynamically balances GPU vs CPU expert misses.)*

## License & Credits

MIT License. Based on [Niko1221/Strata](https://github.com/Niko1221/Strata) and its community contributors.

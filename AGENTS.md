# AGENTS.md — AI Coding Agent Guide

Context and hard rules for AI coding agents working in `Gilgusi/Strata`.

## Repository Scope
- **Target hardware:** Windows x64, AMD Radeon RX 7000 Series (`gfx1100`, `gfx1101`, `gfx1102`), AVX2/Zen 3 CPUs (`-march=znver3`).
- **Target model:** Qwen4 (`q4_lite` geometry, `Q2_K`/`Q3_K`/`Q4_0`/`Q4_1`/`Q4_K`/`Q5_0`/`Q5_1`/`Q5_K`/`Q6_K`/`Q8_0`/`IQ4_XS`/`Q4_S`) + `DFlash2`.
- Non-AMD backends (`metal`, `sycl`, `spark`), other model families, `app/`, `docs/`, and `tools/` have been stripped. Do not reintroduce them.

## Key Files
- `engine/include/strata/core/gfx11_extra.hpp` — Baked RX 7000 defaults (`STRATA_Q8_INPLACE=1`, `STRATA_Q6_PACKED=0`, `STRATA_ADAPT_FETCH=2`, `STRATA_PCIE_BALANCE=1`, `STRATA_HIP_KQP_DEC=1`, `STRATA_HIP_KQP_SAMPLER=1`, `STRATA_DF2_OVERLAP_CTX=1`, `STRATA_KQ256*`, etc.). Every switch must stay overridable via environment variables.
- `engine/src/program/generate.cpp` — `WinRtGuard` (`HIGH_PRIORITY_CLASS` + `timeBeginPeriod(1)`, opt-out `STRATA_WIN_RT=0`).
- `engine/src/kernels/cuda/iq_kernels.cu` — Pruned to the 12 Qwen4 quant formats (`2, 3, 6, 7, 8, 10, 11, 12, 13, 14, 23, 42`).
- `engine/src/prefill/` — Fused FP16 WMMA prefill (`moe_f16_kq.cu`, `prefill.cpp`, `gemm.cu`).
- `engine/cmake/backends/cuda.cmake` — Required even on HIP builds (defines `strata_configure_moe_provider`). Do not delete.
- `terminal/` — Python OpenAI-compatible server (`serve/server.py`) and Web UI.

## Build (Windows, ROCm 10.2 + Clang + Ninja)
```powershell
cmake -S engine -B build -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_HIP_ARCHITECTURES=gfx1101 `
  -DSTRATA_ENABLE_HIP=ON `
  -DSTRATA_GEOMETRY=q4_lite `
  -DSTRATA_CPU_OPT_ZNVER3=ON
cmake --build build --target strata -j
```
- Keep `-DSTRATA_BUILD_TESTS=OFF` (root `tools/` check scripts were removed).

## Already Tested & Rejected (Do Not Re-Test Without New Evidence)
- `STRATA_HC_Q8=0` (-6.7 tok/s)
- `--spec 7` (-10.6% at 16K)
- `--vram-reserve-mib 512` (loses to 640/960; under 960 with `STRATA_Q8_INPLACE=1` causes WDDM to page `dflash2` weights to PCIe: `2.3 ms -> 11.5 ms/rd`)
- `STRATA_SCORES_THREAD_F16=1` at 16K
- `STRATA_ADAPT_MID=1`, `STRATA_ADAPT_ASYNC=1`, `STRATA_ADAPT_TINYLFU=1`, `STRATA_ADAPT_FETCH_DMA=1`, `STRATA_KV_TAIL_EXPERTS=1`
- `STRATA_Q4_ARCH=1`, `STRATA_Q4_ARCH_EXACT=1`, `STRATA_HIP_KQP_WMMA_DENSE=1`, `STRATA_HIP_KQP_WMMA_MOE=1`, `STRATA_ATTN_CHUNK=1`, `STRATA_KQ_SPLIT=1`, `STRATA_GR_FUSED=1`, `STRATA_DF2_PRIO=1`, `STRATA_B6_MMVQ_ROWS=2`, `STRATA_LAUNCH_SPIN_US=500` (steals CPU core from MoE pool, -14% decode)

## Hard Rules
1. **No upstream timeline pings:** Never put `#<number>` issue/PR references in commit messages on this fork.
2. **Versioning:** Small releases increment by `+0.01` (`v1.11` -> `v1.12`); major releases increment by `+0.1` (`v1.11` -> `v1.20`).
3. **Verify before keeping:** Every performance change must win a bracketed ABBA benchmark (see `CONTRIBUTING.md`), preserve coherent `--temperature 0` output, and pass `terminal/serve` unit tests plus a live `/v1/chat/completions` smoke test.
4. **Update `README.md` and release notes on every release:** Re-benchmark on the reference card (RX 7700 XT 12 GB / `gfx1101`), swap the latest version into the `README.md` table, and format the benchmark stats as a Markdown table on the GitHub Release page itself.
5. **Cleanroom:** No `ggml`, `llama.cpp`, or MMQ code or symbols.

# Contributing & Benchmarking Guide

Contributions and PRs are welcome for AMD RX 7000 (`gfx1100`, `gfx1101`, `gfx1102`) and Qwen4 (`q4_lite`) performance, stability, and Windows/ROCm fixes.

## How to Contribute
1. Fork `Gilgusi/Strata` and create a focused branch (`fix/...` or `feat/...`).
2. Keep changes scoped to one problem or optimization per PR.
3. Keep all new defaults in `engine/include/strata/core/gfx11_extra.hpp` overridable by environment variable.
4. **Cleanroom rule:** Do not copy code from `ggml`, `llama.cpp`, or MMQ kernels.
5. **Commit messages:** Do not include `#<number>` references to upstream issues/PRs (avoids pinging upstream timelines).
6. **Before opening a PR:**
   - Build `strata.exe` cleanly for `gfx1101` (or your `gfx11xx` card).
   - Run Python server unit tests from `terminal/serve`:
     ```powershell
     $env:PYTHONPATH = "terminal;terminal\tools"
     python -m unittest test_frontend test_muse_dialect test_opencc_filter test_restore_reasoning
     ```
   - Verify a live `/v1/chat/completions` request returns HTTP 200 with coherent output.
   - Include before/after benchmark numbers using the protocol below for any performance change.

---

## Consistent Benchmarking Protocol

Use this exact methodology so results are comparable across commits, versions, and RX 7000 cards.

### 1. Required Conditions
- **Deterministic decoding:** Always pass `--temperature 0`.
- **Zero manual env vars:** Test baked defaults out of the box (clear any leftover `STRATA_*` env vars before each run).
- **Fixed prompts:** Use the same pre-tokenized `--tokens-file` inputs for both sides:
  - **16K prompt** (~16,000 tokens) with `--max-new 256`
  - **Short prompt** (~300–900 tokens) with `--max-new 384`
- **Bracketed ABBA order:** Run `Baseline_1 -> Candidate_1 -> Candidate_2 -> Baseline_2` back-to-back in the same session. Single runs are noisy on Windows; ABBA catches thermal throttling and background drift. Never compare columns from different sessions with different free VRAM / expert cache slot counts.
- **Disclose environment:** State exact GPU (`RX 7700 XT 12 GB / gfx1101`, `RX 7800 XT 16 GB / gfx1101`, etc.), CPU, RAM, OS/driver, model quant, and whether desktop apps were open ("regular desktop use") or closed ("clean run").

### 2. Standard Command
```powershell
.\strata.exe `
  --pack <PACK_DIR> `
  --native <TRUNK_GGUF> `
  --native-dense-gguf <TRUNK_GGUF> `
  --ple-gguf <NGRAM_GGUF> --ple-io direct `
  --expert-profile terminal\data\qwen4_strp_ranks.bin `
  --expert-cache auto `
  --vram-reserve-mib 960 `
  --host-core last --aux-cpus auto `
  --max-context 262144 --kv q4_0 --kv-resident 16384 `
  --adapt-every 2 --adapt-decay 0.97 --adapt-swaps 48 `
  --prefill 8192 `
  --draft dflash2 --draft-model <DFLASH2_PACK> --draft-tap block-input `
  --mtp-draft-vocab terminal\data\draft_vocab.bin `
  --spec 6 --draft-cap 5 --draft-conf 0.25 --lookup-chain 2 `
  --temperature 0 `
  --tokens-file <PROMPT_TOK_FILE> `
  --max-new 256
```

### 3. Metrics to Report & Watch For
Record these lines from stdout/stderr for every run in the ABBA sequence:
- **GPU Expert Cache:** `expert cache <N> slots, <X> GiB`
- **Prefill:** `prefill <N> tokens in <ms> -> <tok/s> (time to first token <ms>)`
  - *Check `PLE <ms>` on stderr:* Disk/OS cache jitter on `--ple-io direct` can swing `PLE` between ~140 ms and ~420 ms. Subtract `PLE ms` before claiming small prefill gains.
- **Decode:** `decode <N> tokens in <ms> -> <tok/s>` **and** `ms/round` (`decode_ms / rounds`), plus `verify window` (`wait for rings`, `pool`, `CPU experts distinct/routed`).
  - *Why `ms/round` matters:* Speculative acceptance (`tokens per round`) can vary slightly between runs; `wait for rings` and `pool` in `ms/round` show the true compute delta.
- **DFlash2:** `dflash2 <ms>/round drafting`
  - **WDDM spill check (12 GB cards):** `dflash2` should stay at **~2.2–2.5 ms/rd**. If it jumps to **~11 ms/rd**, Windows WDDM paged `dflash2` weights into system RAM over PCIe — increase `--vram-reserve-mib` (e.g. `960` -> `1024`) and re-run.
- **Output parity:** Confirm `--temperature 0` output stays coherent and matches expected answers.

Ittiam libavc 95ad054b52b657257915a2d3ed05d7cb10999853 (Apache-2.0, see LICENSE and NOTICE).
https://github.com/ittiam-systems/libavc
R11 edits for SH4 GCC 3.3.5: portable bit operations and bounded string length,
single-threaded software decode, no per-picture SEI export, reduced parameter set
and slice budgets, smaller bit buffers, exact CABAC initialization from compact
coefficients. The generic C selector is used. No encoder or SIMD files needed.

## Local changes

- 2026-12-28, `common/ih264_inter_pred_filters.c`: `ih264_inter_pred_luma_copy` copies whole rows with `memcpy`; `ih264_inter_pred_chroma` copies whole rows when dx = dy = 0 and uses two terms when one of them is 0. Same output: 405 pictures of a recorded iPhone stream hash the same before and after (`carplay/hosttest/bench/run.sh`). Original file: `carplay/backup/libavc-20261228/`.

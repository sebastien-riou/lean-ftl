This file will be used once we reach v1.0.0

Template:
- [Fix issue X in feature Y](https://github.com/sebastien-riou/lean-ftl/pull/XXX) (by [YYY](https://github.com/YYY))

Next
---------------------
- The flash accessors have one home, the board support packages of
  [lean-bsp](https://github.com/sebastien-riou/lean-bsp) (`src/bsp_nvm.c`); `target/stm32` is removed. **Breaking** for
  users of the `stm32u5` and `stm32l5` libraries of a release:
  - they are replaced by the device libraries `stm32u5a5xj` and `stm32l552xe`, named after the part, because the bank
    size is now built in (4 MB and 512 KB of flash); another part of the family needs its own build;
  - the erase and program functions run from the section `.RamFunc` instead of `.flash_write_funcs`;
  - `liblean-ftl-test` is no longer built for boards by CMake: a board builds the test suite through lean-bsp.
- New device library `m5531h2ljae` (APROM bank 1 of the M5531H2LJAE), and a header `lftl-device.h` next to each device
  library, with the geometry and the prototypes of the accessors.
- `./fetch-bsps` clones the BSPs a release is built from, at the commits of `lean-bsp/bsps.lock`.
- The write callbacks of the `stm32u5a5xj` and `stm32l552xe` device libraries (lean-bsp contract 1.3) stop at the first
  write unit the flash refuses, and return `LFTL_NVM_STATUS_REFUSED` only for a refusal (PROGERR); any other flash
  error, in a write or an erase, is now a failure of its own, 7 on the STM32U5A5 and 8 on the STM32L552 (6 before).
  R9 now says what a refused write may leave: nothing programmed at or above the refused unit.
- EWLF areas are now called small areas, and what belongs to the log they share with large areas is named after the
  log. **Breaking**: the names change, without aliases; values, structure layouts and the on-flash formats do not.

  | Up to v0.5.1 | Now |
  |---|---|
  | `LFTL_AREA_EWLF` | `LFTL_AREA_SMALL` |
  | `lftl_register_area_ewlf`, `lftl_get_ctx_ewlf`, `lftl_is_ewlf` | `lftl_register_area_small`, `lftl_get_ctx_small`, `lftl_is_small` |
  | `LFTL_AREA_TYPE_EWLF` | `LFTL_AREA_TYPE_SMALL` |
  | `LFTL_ERROR_EWLF_TRANSACTION_UNSUPPORTED` | `LFTL_ERROR_SMALL_TRANSACTION_UNSUPPORTED` |
  | `LFTL_EWLF_RECORD_SIZE`, `LFTL_EWLF_RECORDS_PER_PAGE`, `LFTL_EWLF_FLAG_SIZE`, `LFTL_EWLF_META_SIZE` | `LFTL_SMALL_RECORD_SIZE`, `LFTL_SMALL_RECORDS_PER_PAGE`, `LFTL_SMALL_FLAG_SIZE`, `LFTL_SMALL_META_SIZE` |
  | `LFTL_EWLF_CERTIFICATES`, `LFTL_EWLF_LOG_UNITS`, `LFTL_EWLF_RESERVED_PAIRS` | `LFTL_LOG_CERTIFICATES`, `LFTL_LOG_UNITS`, `LFTL_LOG_RESERVED_PAIRS` |
  | `lftl_ewlf_log_unit_t`, `lftl_ewlf_state_t` | `lftl_log_unit_t`, `lftl_log_state_t` |
  | members `ewlf_certificates`, `ewlf` of `lftl_ctx_t` | `log_certificates`, `log` |

  In the repository, `test/ewlf-only` is now `test/small-large-only` and `test/ewlf-model` is `test/log-model`
  (`ewlf_model.py` is `log_model.py`); the documentation anchors `design-ewlf*` are `design-small*`.
- The log of a small or a large area can be a ring of `M` log units, a power of two from 2 to 128: generation `g` lives
  in unit `g mod M`, each switch enters the next unit, and the log endures `M` / 2 times the commits of two units.
  Declare the area with `LFTL_AREA_SMALL_RING` or `LFTL_AREA_LARGE_RING` and set the new member `log_units` of
  `lftl_ctx_t` to the same number; registration refuses one that is not a valid number of log units. `M` is part of
  the on-flash format, like `log_certificates`. `LFTL_AREA_SMALL`, `LFTL_AREA_LARGE` and `log_units` left at 0 mean
  2 log units, the format up to v0.5.1, unchanged: the library writes it operation for operation as before. The scan
  reads every log unit once and keeps the readings of two. `log_units` follows `log_certificates`, so that an
  initializer that ends there leaves it at 0; `lftl_ctx_t` grows by 4 bytes on Arm EABI (68 to 72), not on x86-64.
  The design is model checked on rings of 3 and 4 units (`test/log-model`, `--warmup`, `V4_GENMOD`, `V4_CHECK`).



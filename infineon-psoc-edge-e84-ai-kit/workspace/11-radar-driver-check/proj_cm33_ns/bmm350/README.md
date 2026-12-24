# Vendored Bosch BMM350 SensorAPI

- Source: https://github.com/boschsensortec/BMM350_SensorAPI
- Tag: v1.4.0 (`@version v1.4.0` in bmm350.c). This is the version Infineon's sensor-orientation-bmm350 release-v1.1.0 pins.
- Files: `bmm350.c`, `bmm350.h`, `bmm350_defs.h`, `LICENSE` (copied unchanged except for the patches below).
- License: BSD-3-Clause in the source file headers. The repository `LICENSE` file carries Bosch's disclaimer text and is kept next to the sources.
- Used by `proj_cm33_ns/mag.c` (PDL I3C glue). No `deps/*.mtb` is used. ModusToolbox picks this folder up automatically, the same way as `../bmi270`.

## Local patches (search for `e84-shell patch`)

1. `bmm350_init()`: the internal soft reset was removed completely. That covers the `soft_reset` variable, the `bmm350_set_regs(BMM350_REG_CMD, &soft_reset, 1, dev)` write, and its `BMM350_SOFT_RESET_DELAY` wait. Over I3C, that reset makes the sensor drop its dynamic address and I3C mode, so init fails ([Bosch issue #3](https://github.com/boschsensortec/BMM350_SensorAPI/issues/3)).
   - Infineon's `bmm350_fix.bash` only comments out the assignment, so it still writes an uninitialised stack byte to CMD (0x7E). This patch removes the write itself.
   - The power-on start-up delay (`BMM350_START_UP_TIME_FROM_POR`) is kept.
   - `mag.c` does the soft reset itself before calling `bmm350_init()`. It writes CMD = 0xB6, waits 24 ms, then re-assigns the I3C address (RSTDAA, SETDASA, ENTDAA).
2. `read_otp_word()`: the OTP `CMD_DONE` poll was unbounded. It is now capped at 100 polls x 300 us, about 30 ms, and returns `BMM350_E_OTP_UNDEFINED` when the cap is hit. A sensor that never reports done can no longer freeze the bare-metal shell.

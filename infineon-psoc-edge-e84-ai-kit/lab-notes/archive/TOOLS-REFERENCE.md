# Tools: the easy way to program and control the kits

Three pieces that work together:

| Piece | What it is | Where |
|---|---|---|
| **e84-shell firmware** | Runs on the board (CM33). Turns the KitProg3 serial port into a command interface: `read all`, `led 1 1`, `rgb 1 0 1`, `stream 50 imu`, `i2cscan` … and every reply is one JSON line | Local lab workspace `workspace/e84-shell` |
| **`e84` CLI + Python API** | Finds kits, flashes, builds, opens a console, streams to CSV, resets, backs up/restores. `from e84 import Board` for scripts | [e84.py](e84.py) and [local launcher](e84.cmd) |
| **Browser dashboard** | Live charts (IMU, pressure), environment readouts, LED/RGB buttons, console, link-speed selector (115200 / 1M / 2M baud). Uses the launcher’s local COM picker. Chrome/Edge Web Serial is also available | [dashboard.html](dashboard.html), opened with `e84 dashboard` |

All tested on kit 1920038900212400 on 2026-12-08: flash via the CLI, `info`, `i2cscan` (finds 0x18 DAC, 0x44 SHT40, 0x68 BMI270, 0x77 DPS368), `read all`, 50 Hz streaming, LEDs, Python API. The dashboard's UI and data path were tested with recorded board output; the new launcher COM picker was verified on hardware at all three speeds.

## Quick start

### Dashboard

1. Plug the kit into J1. Run `.\tools\e84.cmd kits` and `.\tools\e84.cmd cmd info -k SERIAL`. The reply should identify `e84-shell`. A kit with the factory demo or another example can still be used with its own serial console.
2. Close other programs using that COM port. Run `.\tools\e84.cmd dashboard`. Open the printed loopback URL if your browser does not open automatically. For headless use, add `--no-browser`. If the port is busy, use `--port 8485`.
3. Pick the board by its COM port and serial suffix, then click **Connect**. Leave Link at 115200 for the first check. Expect the firmware version and changing sensor readings. Try LED1 once and look for its command acknowledgement.
4. Click **Disconnect** before using the CLI on that port. Stop the launcher with Ctrl+C. Keep the server on the local machine and use the default **Board** picker. The **Browser serial picker** is a separate Chrome/Edge option.

If no board appears, run `kits` and check the J1 cable, then use **Refresh ports**. If the port is present and silent, verify the board's firmware. If the sensors work at 115200, try the negotiated fast link only when the project needs it.

### Command line

Open PowerShell in the kit folder. Run this once per terminal to use the local tools. It leaves Windows settings unchanged.

```powershell
Set-Alias e84 (Resolve-Path .\tools\e84.cmd).Path
e84 kits
```

With several boards connected, add `-k COM9` or the full serial to each board command. Check the current port first. For a new board, take a backup before programming. The examples without `-k` assume a single board.

```powershell
e84 kits                    # show each connected serial, COM port and probe firmware
e84 cmd info                # expect e84-shell on a provisioned kit
e84 cmd "read all"          # {"t":3733,"acc":[0.206,-0.175,9.779],"gyr":[...],"temp":34.57,"rh":21.52,"press_hpa":909.58,...}
e84 cmd "rgb 1 0 1"         # magenta
e84 shell                   # interactive: type help, info, stream 10 env, stream off ...
e84 stream 50 imu --csv motion.csv   # log training data (Ctrl+C to stop)
e84 stream 100 all --baud 1000000    # full sensor set at 100 Hz over a faster link (see "Serial speed")
e84 dashboard               # browser UI → select Board → Connect
```
With several kits plugged in, add `-k <serial-prefix>` or `-k COM9` to any command.

## Program any firmware
```powershell
e84 examples radar                          # list Infineon examples for KIT_PSE84_AI matching "radar"
e84 new mtb-example-psoc-edge-ml-deepcraft-deploy-radar 10-radar   # create in workspace/10-radar
e84 build 10-radar --program                # make build + flash
e84 monitor                                 # raw serial output
e84 flash some_firmware.hex                 # flash any hex (DEEPCRAFT streaming fw, ...)
e84 code 10-radar                           # open the app in VS Code (Infineon extension: Build / Program / F5 Debug)
e84 micropython                             # download + flash Infineon's MicroPython (REPL on the COM port)
e84 reset
e84 restore -k COM9 --check-only                    # factory-demo image (see ../backups)
```

## Python
```python
from e84 import Board
import itertools
with Board() as b:                 # Board("1920") or Board("COM8") with several kits
    print(b.info())
    b.rgb(1, 0, 0); b.led(2, 1)
    print(b.read("env"))           # {'temp': 34.7, 'rh': 21.5, 'press_hpa': 909.58, 'alt_m': 901.2, ...}
    for s in itertools.islice(b.stream(50, "imu"), 500):   # 10 s of 50 Hz IMU
        print(s["acc"])

with Board(baud=1000000) as b:     # or b.set_baud(1000000); raises e84.BaudError if the speed can't be used
    ...                            # close() switches the board back to 115200
```

## e84-shell command reference
| Command | Reply |
|---|---|
| `help` | command list |
| `info` | firmware version, uptime, which sensors initialised, link speed `baud`, UART receive error counters `rx_frame_err` / `rx_overflow` (a command line that contained such an error is dropped, not executed) |
| `ping` | `{"pong":<ms>}` |
| `baud` / `baud <rate>` / `baud ok` | serial link speed (v0.5.0). `baud` = status (`baud`, `actual` bit rate, `ovs`, `div`, `pending`, `rates`, `switches`, `reverts`, `fe_reverts`, error counters). `baud <rate>` with rate 115200, 1000000 or 2000000 replies `{"ok":true,"cmd":"baud","rate":R,...}` **at the old speed**, stops any stream (not restarted), then switches. The host must then send `baud ok` **at the new speed** within 2 s and gets `{"ok":true,"cmd":"baud ok","rate":R}`; otherwise (or after 3 other lines) the board goes back to 115200 and prints `{"baud":115200,"reverted":true}`. Other rates: error (921600 was removed in v0.5.1: KitProg3 garbles it). Boot is always 115200. Link watchdog (v0.5.1): at a fast rate, 4 UART framing errors within 1 s (someone is talking at another speed) also send the board back to 115200, so it can't get stranded. Use `--baud` in `e84` or the dashboard's Link selector rather than typing this in a terminal |
| `led <1\|2> <0\|1\|t>` | LED1 green / LED2 blue: off, on, toggle |
| `rgb <r> <g> <b>` | RGB LED channels 0/1 |
| `btn` | `{"btn":0\|1}` (SW1) |
| `read [all\|imu\|env\|sht\|dps\|io\|mic\|radar\|mag\|compass]` | one sample: `acc` m/s², `gyr` °/s, `temp` °C, `rh` %, `rh_age_ms` (age of the SHT40 result), `press_hpa`, `alt_m`, `btn`, `led`, `rgb`, `mic_db` / `mic_peak_db` [left,right] dBFS, `mic_zc_hz`; with the radar on, also `presence`, `radar_live` (false if no frame for 1 s; presence is then false too), `range_m`, `motion`, `snr`, `frames`; magnetometer (`mag`, also in `all`): `mag` [x,y,z] µT (calibrated), `mag_temp` °C, `heading` 0–360° or null, `tilt_ok` (true if tilt-compensated with the BMI270 accelerometer), `mag_cal`. `compass` = imu + mag. An unknown target now returns an error (it used to return everything) |
| `mag` / `mag init` / `mag cal start` / `mag cal stop` / `mag cal clear` | BMM350 magnetometer (I3C, 100 Hz, AVG 4): status (`ok`, `chip_id`, `static`/`dyn` I3C address, `odr_hz`, `avg`, calibration `off`/`scl`, error counters) / full re-init (may block the shell up to ~5 s per I3C command on a faulty bus, so it never runs automatically; boot tries once) / collect min/max while you rotate the board through all orientations (sampled every 25 ms even without a stream, auto-stops after 60 s) / apply hard-iron offsets + per-axis scale (rejected if any axis spans < 20 µT) / forget the calibration. Calibration lives in RAM. **Heading axis mapping vs the BMI270 is not bench-validated yet** |
| `radar on` / `radar off` / `radar` / `radar profile` / `radar thr <snr>` / `radar hold <ms>` | start the 60 GHz radar (opt-in to save power) / stop it and hold it in reset; status (frames, errors, `spi_timeouts`, `spi_overflows`, `stalls`, `recoveries`, `live`). If frames stop for 1 s, a watchdog reports presence false and re-configures the radar (retries back off 1→8 s); 64-bin range profile (static + motion); presence threshold; hold time |
| `stream <hz> [what]` / `stream off` | continuous samples, 1–100 Hz (`what` as for `read`). Since v0.5.0 the SHT40 is read without blocking: each sample reports the latest finished measurement (`rh_age_ms` is usually ≤ one stream period) and starts the next one. `read` still waits ~10 ms for a fresh one |
| `i2cscan` | addresses on the 1.8 V sensor bus |
| `i2cr <addr> <reg> <n>` / `i2cw <addr> <reg> <bytes…>` | raw register access (hex) for experimenting with any I2C chip |
| `echo <0\|1>` | typed-character echo (tools switch it off) |
| `reset` | software reset |

Notes: the temperature reads a few °C above room temperature because the board heats itself (SHT40 sits near the MCU and regulators). Altitude uses the standard atmosphere (1013.25 hPa at sea level), so it's relative, not absolute.

Serial speed: the board always boots at 115200 baud. There a full `all` sample is about 400 bytes (about 500 with the magnetometer keys), so `stream` tops out at about 20–30 samples/s for `all`. Since v0.5.0 the link can be switched at runtime to 1000000 or 2000000 baud (both exact from the 100 MHz UART clock; Infineon's face-id example runs this kit's KitProg3 UART at 2 Mbaud). 921600 is not offered: tested on kit 2, KitProg3 corrupts it (the divided clock gives 925926, +0.47 %). Measured on kit 2 with `stream 100 all` plus radar: 115200 = 25 samples/s, 1M = 86/s, 2M = 100/s (the firmware cap), 0 bad lines. At 1 Mbaud a 500-byte line takes 5 ms, so `all` at the firmware's 100 Hz cap fits. How to use it:
- `e84 stream 100 all --baud 1000000`, `e84 shell --baud 1000000`, `e84 cmd ... --baud R`, `e84 --baud R <cmd>` or `set E84_BAUD=1000000`. The tool connects at 115200, does the `baud` handshake, and switches the board back to 115200 when it exits. If the fast speed fails it warns and carries on at 115200. Default (no `--baud`) is 115200, as before.
- One-shot tools always end at 115200. If a session was killed while fast, the board goes back to 115200 by itself as soon as anything sends it a line at 115200 (v0.5.1 link watchdog; tested: a single `ping` is enough, its reply is lost and the next one works). `e84` tools probe and retry automatically; in a plain terminal just press Enter twice.
- Dashboard: pick **Link** 1000000 or 2000000 (before or after Connect). It re-opens the Web Serial port at the new speed and falls back to 115200 if the board doesn't confirm. If the board is reset while fast (it comes back at 115200), the dashboard notices the silence after 3 s and probes the fast speed first (the board may only have been busy), then 115200; if neither answers it stays put and tries again 3 s later. Order matters since v0.5.1: a 115200 ping knocks a board that is fine at a fast speed back to 115200 (link watchdog). A stream also stops by itself on the first framing error at a fast speed; the tools restart it. Read errors (framing, overrun) no longer stop the dashboard: it re-attaches to the port and carries on.
- A reset (SW2, `reset`, `e84 reset`, flashing) always brings the board back to 115200. Junk characters after a reset or after programming (KitProg3 clears its buffers) are skipped by the tools.
- Don't type `baud <rate>` in `e84 shell` or another terminal: the terminal stays at its speed, so after 2 s the board reverts to 115200 by itself.
- KitProg3 notes: rates of 250000 and above may not work on macOS (1M and 2M are on that list); there, stay at 115200. There is no hardware flow control, so send one short command at a time.
- Bench results (kit 2, v0.5.1): `dev/baud_test.py` ALL PASS (handshake, auto-revert, streams at every rate), `dev/strand_test.py` ALL PASS (board stranded at 1M/2M recovers from 115200 traffic). The launcher COM picker reopened the board at both fast speeds and returned to 115200 on disconnect.

## Test and debug scripts (`tools/dev/`)

These talk to a real kit. Close other programs that use the COM port first.

| Script | What it does |
|---|---|
| `radar_soak.py [KIT] [SECONDS] [HZ]` | Radar on + full sensor stream for N seconds. Reports rate, gaps and radar counters; PASS/FAIL exit code. A stall (no sample for 5 s) is reported, not waited on forever |
| `radar_faults.py [KIT] [HOLD_S]` | Fault injection: holds the radar in reset through the debugger, then checks the shell stays responsive, presence goes false, and the radar recovers by itself. Also tests `radar off`/`on` |
| `xres_probe.py [KIT] [WAIT_S]` | Radar on, close the port, wait, then a debugger snapshot of the *running* chip (PC, fault and reset-cause registers) without resetting it |
| `compass_bench.py [KIT]` | Guided compass check: you calibrate (rotate the board), then point it N/E/S/W and tilt it. Tells whether the magnetometer axis map is right |
| `baud_test.py [KIT] [SECONDS]` | Fast-link test: baud status, same-rate switch, auto-revert, then the handshake and a `stream 100 all` (with radar) at 115200 / 1M / 2M; counts bad lines; ends at 115200 |
| `strand_test.py COMx` | Leaves the board at 1M and 2M as a killed session would, then checks that 115200 traffic alone brings it back (link watchdog) |
| `mpy_probe.py [COMx]` | Runs MicroPython snippets through the REPL's paste mode, with a soft reset between them |

**Debugger tip.** OpenOCD's default connect *acquires* the chip: it resets it and stops it in the boot ROM. To look at a running program without disturbing it, add `-c "set ENABLE_ACQUIRE 0"` before the `-f` options (the non-resetting diagnostic probes above use this setting).

## Roadmap for e84-shell (next additions)
- ~~`mic`~~ done in v0.2 (level, peak, zero-crossing pitch, 2 channels at 16 kHz)
- `radar`: done (v0.3.1 fixed the freeze, v0.3.2 added the watchdog, bounded resets and `radar off`). Range FFT + frame differencing gives presence and distance. The Infineon driver is only used for register access: FIFO reads use a polled, flow-controlled SPI loop, and soft resets are bounded, because the driver can hang forever after an RX FIFO overflow or when the radar stops answering (R44-90). Next: DMA reads, gesture/vital-sign presets
- `mag`: done in v0.4.0. BMM350 over I3C (vendored Bosch SensorAPI v1.4.0, soft reset in `bmm350_init` removed for I3C), `read mag`, `compass`, min/max calibration, tilt-compensated heading. Next: validate the BMM350→BMI270 axis map on the bench (`MAG_AXIS_MAP`/`MAG_AXIS_SIGN` in `proj_cm33_ns/mag.c`), declination, `e84.py` cal helper, compass rose in the dashboard
- Faster serial link: done in v0.5.0 (`baud` command with confirm-or-revert, 1M/2M, link watchdog in v0.5.1, `--baud` in `e84`, Link selector in the dashboard, RX error counters) together with the non-blocking SHT40 read (streams no longer wait 10 ms per sample). Bench-tested in v0.5.1. Next: stream cap above 100 Hz, optional compact/binary sample format
- `wifi scan`, BLE advertise
- Move streaming to the CM55 with IPC for high-rate audio/radar

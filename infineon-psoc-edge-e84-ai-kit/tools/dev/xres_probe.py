"""Radar/XRES experiment (Linear R44-90).

1. debugger reset -> fresh e84-shell
2. 'radar on' over UART, then CLOSE the serial port (no host traffic, no UART break possible)
3. wait N seconds
4. NON-INVASIVE debugger snapshot (ENABLE_ACQUIRE 0): PC, boot status word, SRSS TEST_MODE / BOOT_DLM_CTL, reset causes
5. try the UART again (alive? uptime? reset_reason?)

usage: python xres_probe.py [KIT] [WAIT_S]   (KIT = serial prefix or COMx)
"""
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import e84  # noqa: E402

kit = sys.argv[1] if len(sys.argv) > 1 else None
wait_s = int(sys.argv[2]) if len(sys.argv) > 2 else 90
k = e84.pick_kit(kit)

# every access goes through t (catch + echo) so a failing read can never skip "resume" and leave the CPU halted
T = "proc t {args} { if {[catch {eval $args} r]} { echo \"ERR $args: $r\" } else { echo $r } }; "
CLEAR = T + "init; t halt; t mww 0x42401BD0 0xffffffff; t mww 0x42401BD4 0xffffffff; t mww 0x42401C04 0xffffffff; t mdw 0x42401BD0 2; t mdw 0x42401C04; resume; shutdown"
SNAP = T + "init; t halt; t reg pc; t reg sp; echo CFSR_HFSR; t mdw 0xE000ED28 2; echo MMFAR_BFAR; t mdw 0xE000ED34 2; echo BOOTSTATUS_S; t mdw 0x34000000; echo BOOTSTATUS_NS; t mdw 0x24000000; echo TEST_MODE; t mdw 0x52400400; echo BOOT_DLM_CTL; t mdw 0x52400404; echo RES_CAUSE_NS; t mdw 0x42401BD0 2; echo RES_CAUSE_EXT_NS; t mdw 0x42401C04; resume; shutdown"


def ocd(cmds):
    # ENABLE_ACQUIRE 0: attach WITHOUT the Test-Mode acquire (which XRESes the chip and parks it in ROM idle)
    args = [e84.OPENOCD, "-s", e84.OPENOCD_SCRIPTS, "-c", "set ENABLE_ACQUIRE 0", "-c", f"adapter serial {k['serial']}",
            "-f", "interface/kitprog3.cfg", "-f", "target/infineon/pse84xgxs2.cfg", "-c", cmds]
    r = subprocess.run([str(a) for a in args], capture_output=True, text=True, timeout=60)
    if r.returncode != 0:
        print(f"!! openocd exit code {r.returncode}: this snapshot may be incomplete")
    return "\n".join(l for l in (r.stdout + r.stderr).splitlines()
                     if not l.startswith(("Info", "Open On-Chip", "Licensed", "For bug", "debug_level", "adapter speed", "srst_only")))


print("== reset"); ocd("init; reset run; shutdown"); time.sleep(3)
print("== clear reset causes"); print(ocd(CLEAR))
with e84.Board(kit) as b:
    print("info:", b.info())
    print("radar on:", b.cmd("radar on", timeout=4))
print(f"== port closed, waiting {wait_s}s"); t0 = time.time()
time.sleep(wait_s)
print(f"== snapshot at {time.time() - t0:.0f}s"); print(ocd(SNAP))
time.sleep(1)
try:
    with e84.Board(kit, timeout=2) as b:
        print("info after:", b.info())
except Exception as e:  # noqa: BLE001
    print("UART after: FAIL", e)

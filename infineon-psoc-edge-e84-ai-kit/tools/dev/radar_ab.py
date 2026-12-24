"""Compare the bounded and vendor radar FIFO calls on a backed-up E84.

Usage: python tools/dev/radar_ab.py FULL_SERIAL
Flashes both local builds and restores the regular shell at the end.
"""
import re
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import e84

ROOT = Path(__file__).resolve().parents[2]
STOCK = ROOT / 'workspace/e84-shell'
VARIANT = ROOT / 'workspace/11-radar-driver-check'


def flash(app, kit):
    subprocess.run(
        [sys.executable, str(ROOT / 'tools/e84.py'), 'flash', str(app), '-k', kit],
        check=True,
    )


def request(board, command, predicate, deadline=2):
    board.ser.write((command + '\n').encode())
    return board._wait(predicate, deadline)


def measure(label, kit):
    with e84.Board(kit, timeout=0.2) as board:
        info = request(board, 'info', lambda msg: msg.get('fw') == 'e84-shell')
        if info is None:
            raise RuntimeError('Missing shell firmware reply')
        start_reply = request(board, 'radar on', lambda msg: msg.get('cmd') == 'radar on')
        if not start_reply or not start_reply.get('ok'):
            raise RuntimeError(f'Radar failed to start: {start_reply}')
        start = time.monotonic()
        count = 0
        while time.monotonic() - start < 50:
            status = request(board, 'radar', lambda msg: 'frames' in msg)
            if status is None:
                print(label, 'UART silent at', round(time.monotonic() - start, 2), 'seconds')
                return False
            count += 1
            if count % 20 == 1:
                print(label, round(time.monotonic() - start, 2), status)
            time.sleep(0.25)
        print(label, 'completed 50 seconds with', count, 'replies', status)
        request(board, 'radar off', lambda msg: msg.get('cmd') == 'radar off')
        if not status.get('live') or status.get('frames', 0) < 400:
            raise RuntimeError(f'UART stayed up but radar did not produce enough frames: {status}')
        return True


def snapshot(kit):
    commands = ('init; halt; reg pc; mdw 0x429B0304 2; mdw 0x429B0FC0 1; '
                'mdw 0x429B0FC8 2; resume; shutdown')
    args = [e84.OPENOCD, '-s', e84.OPENOCD_SCRIPTS, '-c', 'set ENABLE_ACQUIRE 0',
            '-c', f'adapter serial {kit}', '-f', 'interface/kitprog3.cfg',
            '-f', 'target/infineon/pse84xgxs2.cfg', '-c', commands]
    result = subprocess.run([str(x) for x in args], capture_output=True, text=True,
                            errors='replace', timeout=20)
    output = result.stdout + result.stderr
    print(output)
    pc = re.search(r'pc \(/32\):\s*(0x[0-9a-f]+)', output, re.I)
    if pc:
        elf = VARIANT / 'proj_cm33_ns/build/last_config/proj_cm33_ns.elf'
        tool = Path.home() / 'Infineon/Tools/mtb-gcc-arm-eabi/14.2.1/gcc/bin/arm-none-eabi-addr2line.exe'
        subprocess.run([str(tool), '-fe', str(elf), pc[1]], check=True)


def main(kit):
    if kit != e84.pick_kit(kit)['serial']:
        raise ValueError('Supply the full KitProg3 serial')
    if not (ROOT / 'backups' / f'oob-{kit}' / 'SHA256SUMS.txt').is_file():
        raise ValueError('Factory image backup is required before this flash test')
    for app in (STOCK, VARIANT):
        if not (app / 'build/app_combined.hex').is_file():
            raise FileNotFoundError(f'Build {app.name} before running the test')
    main_file = 'proj_cm33_ns/main.c'
    stock = (STOCK / main_file).read_text()
    variant = (VARIANT / main_file).read_text()
    if variant != stock.replace('if (radar_fifo_read(radar_buf, RADAR_FRAME) ==',
                               'if (xensiv_bgt60trxx_get_fifo_data(&radar.dev, radar_buf, RADAR_FRAME) ==', 1):
        raise ValueError('Diagnostic and control sources no longer match outside the FIFO call')
    try:
        flash(STOCK, kit)
        if not measure('bounded FIFO', kit):
            raise RuntimeError('Control stalled')
        flash(VARIANT, kit)
        if not measure('vendor FIFO', kit):
            snapshot(kit)
    finally:
        flash(STOCK, kit)
        with e84.Board(kit, timeout=0.2) as board:
            print('Final board:', request(board, 'info', lambda msg: msg.get('fw') == 'e84-shell'))


if __name__ == '__main__':
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])

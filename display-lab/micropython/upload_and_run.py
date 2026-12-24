"""Upload MicroPython TFT files to KIT_PSE84_AI over raw REPL and run demos."""

import argparse
import base64
import pathlib
import sys
import time
import serial


def enter_raw(ser):
    ser.write(b"\r\x03\x03")
    time.sleep(0.25)
    ser.reset_input_buffer()
    ser.write(b"\x01")
    time.sleep(0.3)
    resp = ser.read(2048)
    if b"raw REPL" not in resp:
        ser.write(b"\x02\r\n\x03\x03\x01")
        time.sleep(0.5)
        resp = ser.read(2048)
    if b"raw REPL" not in resp:
        raise RuntimeError(f"Could not enter raw REPL: {resp!r}")


def exec_raw(ser, code, timeout=30.0):
    ser.reset_input_buffer()
    data = code.encode("utf-8")
    # Write in small chunks so the KitProg3 UART FIFO (128B) never overflows
    for i in range(0, len(data), 128):
        ser.write(data[i : i + 128])
        time.sleep(0.015)
    ser.write(b"\x04")
    deadline = time.time() + timeout
    buf = b""
    while time.time() < deadline:
        chunk = ser.read(4096)
        if chunk:
            buf += chunk
            if buf.count(b"\x04") >= 2:
                break
        else:
            time.sleep(0.05)
    out = buf.decode("utf-8", "replace")
    parts = out.split("\x04")
    stdout = parts[0]
    if stdout.startswith("OK"):
        stdout = stdout[2:]
    stderr = parts[1] if len(parts) > 1 else ""
    if stdout:
        print(stdout, end="")
    if stderr:
        print("[STDERR]", stderr, file=sys.stderr, end="")
    return stdout, stderr


def upload_file(ser, local_path: pathlib.Path, remote_name: str):
    raw = local_path.read_bytes()
    b64 = base64.b64encode(raw).decode("ascii")
    exec_raw(ser, f"import binascii, gc; f = open({remote_name!r}, 'wb')", timeout=5.0)
    # Chunk base64 to keep UART lines tiny and reliable
    for i in range(0, len(b64), 256):
        piece = b64[i : i + 256]
        exec_raw(ser, f"f.write(binascii.a2b_base64('{piece}'))", timeout=5.0)
    exec_raw(ser, "f.close(); gc.collect(); print('UPLOADED', %r, %d, 'free=', gc.mem_free())" % (remote_name, len(raw)), timeout=5.0)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", default="COM9")
    ap.add_argument("--upload", action="store_true")
    ap.add_argument("--run", default="all", help="diag, bench, art, waterfall, hud, all, or custom python")
    args = ap.parse_args()

    here = pathlib.Path(__file__).resolve().parent
    ser = serial.Serial(args.port, 115200, timeout=0.3)
    try:
        ser.write(b"\r\x03\x03\x04")  # gentle soft reboot for clean heap
        time.sleep(0.8)
        ser.read(4096)
        enter_raw(ser)
        if args.upload:
            upload_file(ser, here / "tft.py", "tft.py")
            upload_file(ser, here / "demos.py", "demos.py")

        if args.run == "all":
            code = """
import gc, tft, demos
gc.collect()
print("AFTER IMPORT free=", gc.mem_free())
d = tft.TFT(rot=1, baud=25_000_000)
print("INIT:", d.drv, d.id.hex().upper(), "INV=", d.inv, "BGR=", d.bgr, "free=", gc.mem_free())
demos.bench(d)
demos.diag(d)
demos.art(d, 30)
demos.waterfall(d, 90)
demos.hud(d, 8)
demos.diag(d)
"""
            exec_raw(ser, code, timeout=90.0)
        elif args.run in ("diag", "bench", "art", "waterfall", "hud"):
            code = f"import tft, demos\nd = tft.TFT(rot=1, baud=25_000_000)\ndemos.{args.run}(d)\n"
            exec_raw(ser, code, timeout=60.0)
        else:
            exec_raw(ser, args.run, timeout=60.0)
    finally:
        ser.write(b"\x02")
        ser.close()


if __name__ == "__main__":
    main()

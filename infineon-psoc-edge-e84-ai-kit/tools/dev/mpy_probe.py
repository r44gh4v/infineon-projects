"""Send snippets to a MicroPython REPL on COM8 and print the output.
usage: python mpy_probe.py "code1" "code2" ...   (each arg runs as a separate paste-mode block)"""
import sys, time, serial

s = serial.Serial(sys.argv[1] if sys.argv[1].upper().startswith("COM") else "COM8", 115200, timeout=0.5)
args = sys.argv[2:] if sys.argv[1].upper().startswith("COM") else sys.argv[1:]

def run(code, wait=2.0):
    s.reset_input_buffer()
    s.write(b"\x03\x03\r\n\x04"); time.sleep(1.5); s.read(8000)   # Ctrl-C, then Ctrl-D = soft reset (frees peripherals)
    s.write(b"\x05")                      # paste mode
    time.sleep(0.1)
    s.write(code.replace("\\n", "\n").encode() + b"\r\n")
    s.write(b"\x04")                      # end paste, run
    t = time.time(); out = b""
    while time.time() - t < wait:
        out += s.read(4000)
    return out.decode(errors="replace")

for c in args:
    print("=== ", c[:60]); print(run(c, float(__import__("os").environ.get("WAIT","3"))))

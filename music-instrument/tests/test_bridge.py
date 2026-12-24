"""Port chooser checks with fake serial ports: python tests/test_bridge.py (no board needed).

    --serve   keep running with the fake ports, to try the web page
"""
import json
import sys
import threading
import time
import urllib.error
import urllib.request
from functools import partial
from http.server import ThreadingHTTPServer
from pathlib import Path
from types import SimpleNamespace

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "host"))
import bridge  # noqa: E402
import serial  # noqa: E402

KIT = bridge.KITPROG_VID
plugged = {"COM9": (KIT, "1819048900212400"), "COM12": (KIT, "1111222233334444"), "COM3": (None, ""), "COM5": (None, "")}
is_open: set[str] = set()


class FakeSerial:
    """COM9/COM12 talk like TESSERA, COM3 is silent, COM5 is held by another program."""
    in_waiting = 0

    def __init__(self, port, *_, **__):
        if port not in plugged:
            raise serial.SerialException(f"could not open port '{port}': FileNotFoundError")
        if port == "COM5" or port in is_open:
            raise serial.SerialException(f"could not open port '{port}': PermissionError(13, 'Access is denied.')")
        self.port, self.sent = port, []
        is_open.add(port)

    def read(self, _):
        time.sleep(0.02)
        if self.port not in plugged:
            raise serial.SerialException("device removed")
        return b"" if self.port == "COM3" else b'{"e":"pong"}\n'

    def write(self, data):
        self.sent.append(data)

    def close(self):
        is_open.discard(self.port)


serial.Serial = FakeSerial
bridge.list_ports.comports = lambda: [
    SimpleNamespace(device=d, vid=v, serial_number=s, description=f"USB Serial Device ({d})") for d, (v, s) in plugged.items()]
bridge.echo = lambda line: None

server = ThreadingHTTPServer(("127.0.0.1", 8485 if "--serve" in sys.argv else 0), partial(bridge.Handler, directory=str(bridge.WEB)))
server.daemon_threads = True
URL = f"http://127.0.0.1:{server.server_port}"
for target in (server.serve_forever, bridge.port_watch, bridge.serial_loop):
    threading.Thread(target=target, daemon=True).start()

if "--serve" in sys.argv:
    print(URL, flush=True)
    while True:
        time.sleep(3600)

checks = failed = 0


def check(ok, what):
    global checks, failed
    checks += 1
    if not ok:
        failed += 1
        print("FAILED:", what, bridge.port_state, is_open)


def post(path, text, **headers):
    try:
        return urllib.request.urlopen(urllib.request.Request(URL + path, text.encode(), headers)).status
    except urllib.error.HTTPError as e:
        return e.code


def reaches(state, port, seconds=6.0):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        if (bridge.port_state["state"], bridge.port_state["port"]) == (state, port):
            return True
        time.sleep(0.02)
    return False


check(reaches("connected", "COM9"), "automatic picks the first kit")
with urllib.request.urlopen(URL + "/events") as r:
    first = json.loads(r.readline().decode().removeprefix("data: "))
check(first["e"] == "port" and [p["port"] for p in first["ports"]] == ["COM9", "COM12", "COM3", "COM5"], "a new page gets the list, kits first")
check(post("/port", "COM12") == 204 and reaches("connected", "COM12"), "switch to the other kit")
check(is_open == {"COM12"}, "the old port is released")
check(post("/cmd", "scene 1") == 204 and bridge.board.sent[-1] == b"scene 1\n", "commands go to the chosen board")
check(post("/port", "COM99") == 503 and bridge.wanted == "COM12", "an unknown port is refused")
check(post("/port", "COM9", Origin="http://evil.example") == 403 and bridge.wanted == "COM12", "another website is refused")
check(post("/port", "COM5") == 204 and reaches("busy", "COM5"), "a port in use is reported")
check(post("/port", "COM3") == 204 and reaches("silent", "COM3"), "a device that is not TESSERA is reported")
check(post("/port", "off") == 204 and reaches("off", None) and not is_open, "disconnect frees every port")
check(post("/cmd", "st") == 503, "no commands while disconnected")
check(post("/port", "COM12") == 204 and reaches("connected", "COM12"), "reconnect after disconnect")
gone = plugged.pop("COM12")
check(reaches("missing", "COM12"), "unplugging is reported")
plugged["COM12"] = gone
check(reaches("connected", "COM12"), "it reconnects when plugged back in")
print(f"{checks} bridge checks, {failed} failed")
sys.exit(bool(failed))

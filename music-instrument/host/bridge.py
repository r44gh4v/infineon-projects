"""TESSERA sound bridge: board serial <-> web page that makes the sound.

    python bridge.py                 find the KitProg3 port, serve http://127.0.0.1:8484
    python bridge.py --port COM9     start on this port (the page's Port menu can change it)
    python bridge.py --replay FILE   no board: loop a recorded message file (try the sounds)

Anything you type in this terminal is sent to the board (try: help, scene air, pack glass).
"""
import argparse
import json
import queue
import sys
import threading
import time
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from functools import partial
from pathlib import Path

import serial
from serial.tools import list_ports

BAUD = 1_000_000
KITPROG_VID = 0x04B4
WEB = Path(__file__).resolve().parent / "web"

clients: set[queue.Queue] = set()
clients_lock = threading.Lock()
board = None            # serial.Serial when connected
board_lock = threading.Lock()


def publish(line: str):
    with clients_lock:
        for q in clients:
            try:
                q.put_nowait(line)
            except queue.Full:
                pass


def send_board(cmd: str) -> bool:
    with board_lock:
        if board is None:
            return False
        try:
            board.write((cmd.strip()[:90] + "\n").encode("ascii", "ignore"))
            return True
        except serial.SerialException:
            return False


def note(text: str):
    print(text, flush=True)
    publish(json.dumps({"e": "bridge", "m": text}))


def echo(line: str):
    """Show the board's occasional messages in the terminal (not the 30 Hz stream)."""
    if line.startswith(('{"e":"g"', '{"e":"log"', '{"e":"hello"', '{"e":"stat"', '{"e":"st"', '{"e":"pong"', '{"e":"out"', '{"e":"spk"')):
        print(line, flush=True)


# ---- which serial port -----------------------------------------------------------
# "auto" = the first KitProg3 found, "off" = leave every port free (for flashing or a
# serial terminal), anything else = that port. The web page's Port menu changes it.
wanted = "auto"
wanted_changed = threading.Event()
port_lock = threading.Lock()
port_state = {"e": "port", "wanted": wanted, "state": "searching", "port": None, "m": "", "ports": []}


def set_port_state(**changes):
    """Update what the page shows about the port, and tell it only when something changed."""
    with port_lock:
        new = {**port_state, **changes}
        if new == port_state:
            return
        port_state.update(new)
        publish(json.dumps(port_state))


def scan_ports() -> list[dict]:
    ports = [{"port": p.device, "kit": p.vid == KITPROG_VID, "serial": p.serial_number or "",
              "name": (p.description or "").replace(f"({p.device})", "").strip()} for p in list_ports.comports()]
    return sorted(ports, key=lambda p: (not p["kit"], len(p["port"]), p["port"]))


def port_watch():
    while True:
        set_port_state(ports=scan_ports())
        time.sleep(2)


def choose_port(choice: str) -> bool:
    global wanted
    if choice not in ("auto", "off") and choice not in [p["port"] for p in scan_ports()]:
        return False
    wanted = choice
    set_port_state(wanted=choice)
    wanted_changed.set()
    return True


def serial_loop():
    global board
    last_problem = None
    while True:
        wanted_changed.clear()
        choice = wanted
        if choice == "off":
            note("Disconnected. The serial port is free for other programs.")
            set_port_state(state="off", port=None, m="")
            last_problem = None
            wanted_changed.wait()
            continue
        port = choice if choice != "auto" else next((p["port"] for p in scan_ports() if p["kit"]), None)
        try:
            if not port:
                raise serial.SerialException("no KitProg3 USB port found (plug the kit into J1)")
            s = serial.Serial(port, BAUD, timeout=0.02, write_timeout=1)
        except (serial.SerialException, OSError) as e:
            state, problem = "missing", f"Board not available: {e}"
            if "Access is denied" in str(e):
                state, problem = "busy", f"{port} is in use by another program (a serial terminal or the kit dashboard tab). Close it."
            set_port_state(state=state, port=port, m=problem)
            if problem != last_problem:
                note(problem)
                last_problem = problem
            wanted_changed.wait(1.5)
            continue
        with board_lock:
            board = s
        note(f"Opened {port}")
        set_port_state(state="opening", port=port, m="")
        last_problem = None
        send_board("st")
        buf = b""
        heard, opened = None, time.monotonic()
        try:
            while not wanted_changed.is_set():
                buf += s.read(max(1, s.in_waiting))
                *lines, buf = buf.split(b"\n")
                for raw in lines:
                    line = raw.strip().decode("ascii", "replace")
                    if line.startswith('{"e":'):
                        heard = time.monotonic()
                        publish(line)
                        echo(line)
                if len(buf) > 20000:
                    buf = b""
                if time.monotonic() - (heard or opened) > 3:
                    set_port_state(state="silent")
                elif heard:
                    set_port_state(state="connected")
        except (serial.SerialException, OSError) as e:
            note(f"Board disconnected: {e}")
            set_port_state(state="missing", m=f"Board disconnected: {e}")
        finally:
            with board_lock:
                board = None
            s.close()
        wanted_changed.wait(1)


def replay_loop(path: Path):
    lines = [x for x in path.read_text().splitlines() if x.startswith("{")]
    set_port_state(state="replay", m=f"Replaying {path.name}, no board")
    note(f"Replaying {len(lines)} messages from {path.name} (no board)")
    while True:
        for line in lines:
            publish(line)
            time.sleep(0.06)


class Handler(SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def end_headers(self):
        self.send_header("Cache-Control", "no-store")
        super().end_headers()

    def _local(self) -> bool:
        """Refuse other origins and rebinding tricks: this page can drive the board."""
        host = self.headers.get("Host", "").split(":")[0]
        origin = self.headers.get("Origin")
        return host in ("127.0.0.1", "localhost") and (origin is None or origin.split("//")[-1].split(":")[0] in ("127.0.0.1", "localhost"))

    def do_GET(self):
        if not self._local():
            return self.send_error(403)
        if self.path != "/events":
            return super().do_GET()
        self.send_response(200)
        self.send_header("Content-Type", "text/event-stream")
        self.end_headers()
        q: queue.Queue = queue.Queue(maxsize=2000)
        with clients_lock:
            clients.add(q)
        with port_lock:
            q.put_nowait(json.dumps(port_state))
        send_board("st")
        try:
            while True:
                try:
                    batch = [q.get(timeout=5)]
                except queue.Empty:
                    self.wfile.write(b": keep-alive\n\n")
                    self.wfile.flush()
                    continue
                while not q.empty() and len(batch) < 200:
                    batch.append(q.get_nowait())
                self.wfile.write("".join(f"data: {x}\n\n" for x in batch).encode())
                self.wfile.flush()
        except (BrokenPipeError, ConnectionError, OSError):
            pass
        finally:
            with clients_lock:
                clients.discard(q)

    def do_POST(self):
        if self.path not in ("/cmd", "/port") or not self._local():
            return self.send_error(403)
        n = min(int(self.headers.get("Content-Length", 0)), 200)
        text = self.rfile.read(n).decode("ascii", "ignore")
        ok = choose_port(text.strip()) if self.path == "/port" else send_board(text)
        self.send_response(204 if ok else 503)
        self.end_headers()


def main():
    global wanted
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port")
    ap.add_argument("--http", type=int, default=8484)
    ap.add_argument("--replay", type=Path)
    a = ap.parse_args()

    server = ThreadingHTTPServer(("127.0.0.1", a.http), partial(Handler, directory=str(WEB)))
    server.daemon_threads = True
    threading.Thread(target=server.serve_forever, daemon=True).start()
    print(f"Open http://127.0.0.1:{a.http} and choose where the sound plays.", flush=True)
    if a.replay:
        threading.Thread(target=replay_loop, args=(a.replay,), daemon=True).start()
    else:
        wanted = a.port or "auto"
        set_port_state(wanted=wanted)
        threading.Thread(target=port_watch, daemon=True).start()
        threading.Thread(target=serial_loop, daemon=True).start()
    try:
        for line in sys.stdin:
            if line.strip() and not send_board(line):
                print("Board not connected.", flush=True)
        while True:                 # stdin closed (run in the background): keep serving
            time.sleep(3600)
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()

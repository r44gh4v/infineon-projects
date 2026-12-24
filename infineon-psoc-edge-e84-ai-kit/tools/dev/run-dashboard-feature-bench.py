import contextlib
import os
from pathlib import Path
import subprocess
import sys
import time
import urllib.request

root = Path.cwd()
mode = sys.argv[1]
kit = os.environ["E84_KIT"]  # full KitProg3 serial
py = root / ".venv/Scripts/python.exe"
chrome = Path(os.environ["ProgramFiles"]) / "Google/Chrome/Application/chrome.exe"
log_dir = root / "logs"
options = {"cwd": root, "creationflags": subprocess.CREATE_NO_WINDOW}
cli = [str(py), "tools/e84.py", "--kit", kit]

def close(process):
    if process.poll() is not None:
        return
    process.terminate()
    try:
        process.wait(timeout=5)
    except subprocess.TimeoutExpired:
        process.kill()
        process.wait(timeout=5)

def ready(url):
    for _ in range(60):
        try:
            with urllib.request.urlopen(url, timeout=1):
                return
        except OSError:
            time.sleep(.15)
    raise RuntimeError(f"Not accepting requests: {url}")

with contextlib.ExitStack() as stack:
    log = stack.enter_context((log_dir / f"dashboard-{mode}-server.txt").open("w"))
    server = subprocess.Popen([py, "-u", "tools/e84.py", "dashboard", "--no-browser", "--port", "8485"],
                              stdout=log, stderr=subprocess.STDOUT, **options)
    stack.callback(close, server)
    browser = subprocess.Popen([chrome, "--headless=new", "--remote-debugging-port=9377",
                                f"--user-data-dir={log_dir / 'dashboard-bench-browser'}",
                                "--no-first-run", "--disable-background-networking",
                                "--use-fake-device-for-media-stream", "--use-fake-ui-for-media-stream", "about:blank"],
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, **options)
    stack.callback(close, browser)
    ready("http://127.0.0.1:8485/dashboard.html")
    ready("http://127.0.0.1:9377/json/list")
    bench_log = stack.enter_context((log_dir / f"dashboard-{mode}-browser.txt").open("w"))
    script = "tools/dev/dashboard-offline-bench.mjs" if mode == "offline" else "tools/dev/dashboard-feature-bench.mjs"
    bench = subprocess.Popen(["node", script, "COM9", mode], stdout=bench_log, stderr=subprocess.STDOUT, **options)
    stack.callback(close, bench)
    if mode not in ("shell", "offline"):
        time.sleep(2)
        with (log_dir / f"dashboard-{mode}-reset.txt").open("w") as reset_log:
            subprocess.run([py, "tools/e84.py", "reset", "-k", kit], check=True,
                           stdout=reset_log, stderr=subprocess.STDOUT, **options)
    sys.exit(bench.wait(timeout=75))


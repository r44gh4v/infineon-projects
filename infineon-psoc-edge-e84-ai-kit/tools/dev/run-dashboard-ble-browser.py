import asyncio
import os
from pathlib import Path
import subprocess
import sys

sys.path.insert(0, str(Path("tools/dev/packages").absolute()))
from winrt.windows.devices.radios import Radio, RadioKind, RadioState, RadioAccessStatus

async def main():
    access = await Radio.request_access_async()
    if access != RadioAccessStatus.ALLOWED:
        print(f"Windows radio access: {access}")
        return 1
    radios = [radio for radio in await Radio.get_radios_async() if radio.kind == RadioKind.BLUETOOTH]
    if not radios:
        print("No host Bluetooth radio found")
        return 1
    radio = radios[0]
    original = radio.state
    try:
        if original != RadioState.ON:
            status = await radio.set_state_async(RadioState.ON)
            if status != RadioAccessStatus.ALLOWED:
                print(f"Could not enable Bluetooth: {status}")
                return 1
            await asyncio.sleep(2)
        env = {**os.environ, "E84_BROWSER_BLE": "1"}
        return subprocess.call([sys.executable, "tools/dev/run-dashboard-feature-bench.py", "ble"], env=env)
    finally:
        if radio.state != original:
            status = await radio.set_state_async(original)
            print(f"Bluetooth adapter restored: {status == RadioAccessStatus.ALLOWED}")
if __name__ == "__main__":
    sys.exit(asyncio.run(main()))

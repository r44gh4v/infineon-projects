"""Hardware checks for the official Wi-Fi Scan and BLE Find Me examples.

Run after flashing the matching example. The script resets the specified kit.
BLE additionally needs Bleak (local packages/ or the current Python environment).
"""
import argparse
import asyncio
import re
import sys
import time
from pathlib import Path

import serial

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import e84

ADDRESS = r"(?:[0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}"
WIFI_ACCESS_POINT = re.compile(rf"^\s*\d+\s+.+\s+(-?\d+)\s+(\d+)\s+({ADDRESS})\s+\S+\s*$")
BLE_ADDRESS = re.compile(rf"Local Bluetooth Address:\s*({ADDRESS})")
ALERT_LEVEL = "00002a06-0000-1000-8000-00805f9b34fb"


def find_wifi(port):
    addresses = set()
    scans = 0
    end = time.monotonic() + 35
    while time.monotonic() < end:
        line = port.readline().decode(errors="replace").strip()
        match = WIFI_ACCESS_POINT.match(line)
        if match:
            addresses.add(match[3])
        elif "Scanning without any filter" in line:
            scans += 1
        if addresses and scans >= 2:
            print(f"Wi-Fi scan returned {len(addresses)} distinct access points and began another scan.")
            return
    raise RuntimeError(f"Wi-Fi check timed out. Observed scans={scans}, access points={len(addresses)}.")


def wait_for(port, pattern, seconds):
    end = time.monotonic() + seconds
    lines = []
    while time.monotonic() < end:
        line = port.readline().decode(errors="replace").strip()
        if line:
            lines.append(line)
        match = pattern.search(line)
        if match:
            return match
    raise RuntimeError(f"UART did not report {pattern.pattern}. Last messages: {lines[-10:]}")


async def check_ble(port):
    bundled = Path(__file__).resolve().with_name("packages")
    if bundled.is_dir():
        sys.path.insert(0, str(bundled))
    from bleak import BleakClient, BleakScanner

    address = wait_for(port, BLE_ADDRESS, 15)[1]
    print(f"Board's Bluetooth address is {address}.")
    dev = await BleakScanner.find_device_by_address(address, timeout=20)
    if dev is None:
        raise RuntimeError("Windows did not receive an advertisement from this board.")
    print(f"Advertisement received from {dev.name or address}.")
    async with BleakClient(dev, timeout=15) as client:
        characteristic = client.services.get_characteristic(ALERT_LEVEL)
        if characteristic is None:
            raise RuntimeError("Immediate Alert Level characteristic not found.")
        try:
            await client.write_gatt_char(characteristic, b"\x01", response=False)
            wait_for(port, re.compile(r"Alert Level\s*=\s*1\b"), 5)
            print("GATT write 1 received by the board.")
        finally:
            await client.write_gatt_char(characteristic, b"\x00", response=False)
        wait_for(port, re.compile(r"Alert Level\s*=\s*0\b"), 5)
        print("GATT write 0 received by the board. Alert cleared.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=["wifi", "ble"])
    parser.add_argument("kit", help="COM port or KitProg3 serial")
    args = parser.parse_args()
    kit = e84.pick_kit(args.kit)
    with serial.Serial(kit["port"], 115200, timeout=0.25) as port:
        result = e84.openocd(kit["serial"], "init; reset run; shutdown", smif=False)
        if result:
            raise SystemExit(result)
        if args.mode == "wifi":
            find_wifi(port)
        else:
            asyncio.run(check_ble(port))


if __name__ == "__main__":
    main()

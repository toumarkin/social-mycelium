#!/usr/bin/env python3
# Social Mycelium · Mac hub.
# Listens to sensors MYC-0...MYC-5 over the Mac's Bluetooth and sends Dew-Signal.html
# lines like "P,1" (sensor 1 is online) and "1,0,-48" (sensor 1 hears sensor 0 at -48 dBm).
#
# Install once:   python3 -m pip install --user --upgrade pip
#                 python3 -m pip install --user bleak websockets
# Run:            python3 mac_hub.py
# Then in Chrome: Dew-Signal.html > Data > Listen via Mac.

import asyncio
import time

from bleak import BleakScanner
import websockets

PORT = 8765
clients = set()
last_sent = {}
counts = {"ble": 0, "myc": 0, "data": 0}


def parse(name, manufacturer_data):
    """Returns (sensor id, list of -RSSI values or None)."""
    if not name or len(name) != 5 or not name.startswith("MYC-") or not name[4].isdigit():
        return None
    nid = int(name[4])
    if nid > 5:
        return None
    values = None
    for data in manufacturer_data.values():
        b = bytes(data)
        for i in range(len(b) - 1):
            if b[i] == 0x4D and 0x41 <= b[i + 1] <= 0x46:   # 'M' + letter A..F
                values = list(b[i + 2:i + 8])
                break
        if values is not None:
            break
    return nid, values


async def broadcast(line):
    print(line, flush=True)
    for ws in list(clients):
        try:
            await ws.send(line)
        except Exception:
            clients.discard(ws)


async def handler(ws, path=None):
    clients.add(ws)
    print("Page connected", flush=True)
    await ws.send("HUB READY")
    try:
        await ws.wait_closed()
    finally:
        clients.discard(ws)
        print("Page disconnected", flush=True)


async def main():
    loop = asyncio.get_running_loop()
    queue = asyncio.Queue()

    def on_adv(device, adv):
        counts["ble"] += 1
        r = parse(adv.local_name or device.name, adv.manufacturer_data)
        if r:
            counts["myc"] += 1
            if r[1] is not None:
                counts["data"] += 1
            loop.call_soon_threadsafe(queue.put_nowait, r)

    async def report():
        while True:
            await asyncio.sleep(2)
            await broadcast(f"CHECK BLE={counts['ble']} MYC={counts['myc']} DATA={counts['data']} CONFLICT=0")
            counts.update(ble=0, myc=0, data=0)

    async with websockets.serve(handler, "localhost", PORT):
        scanner = BleakScanner(detection_callback=on_adv)
        await scanner.start()
        print(f"Mac hub is running: ws://localhost:{PORT}")
        print("Open Dew-Signal.html in Chrome > Data > Listen via Mac. Stop with Ctrl+C\n", flush=True)
        asyncio.create_task(report())
        while True:
            nid, values = await queue.get()
            now = time.time()
            if now - last_sent.get(nid, 0) < 0.25:   # at most 4 times per second per sensor
                continue
            last_sent[nid] = now
            await broadcast(f"P,{nid}")
            if values:
                for j, v in enumerate(values):
                    if j != nid and 1 <= v <= 127:
                        await broadcast(f"{nid},{j},{-v}")


if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        print("\nHub stopped")

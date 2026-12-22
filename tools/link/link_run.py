"""Plays a planning station to a real rifle's unit over this PC's Bluetooth (docs/.../ADR-035-planning_station/link.md), so
the unit's side of the link is tried with no station at hand. Every line, both ways, is printed.

    python tools/link/link_run.py link             ask to be linked: open Settings, Station on the unit, answer its question
    python tools/link/link_run.py stage [N]        connect as a linked station and send stage N (4), its holds changed a
                                                   little each time; stays, so Pull and its answer are seen
    python tools/link/link_run.py stage --rows 15  a stage as long as the largest card
    python tools/link/link_run.py forget           forget each other
    python tools/link/link_run.py stranger         say what a stranger may not: each must be refused

    --seconds S   how long to stay (30)     --number N   the unit, when several are in reach     --pretend N   the
    station's own number (7654321)

A link is made once: Windows keeps the bond, as the station would. `forget`, or Windows' Settings, takes it away again.
Python from the venv at the repo root.
"""
import argparse
import asyncio
import json
import struct
import sys
import time

from bleak import BleakClient, BleakScanner

UUID = "6f776d63-000{}-4c69-6e6b-f849f583cca2"
SERVICE, IN, OUT = (UUID.format(i) for i in range(3))
T0 = time.monotonic()


def say(mark, words):
    print(f"{time.monotonic() - T0:7.2f} {mark} {words}", flush=True)


def now_ms():
    return int((time.monotonic() - T0) * 1000)


class Station:
    def __init__(self, client, number):
        self.client, self.number, self.buffer, self.lines = client, number, b"", asyncio.Queue()
        self.last_id = 0

    def heard(self, _, data):
        self.buffer += bytes(data)
        while b"\n" in self.buffer:
            line, self.buffer = self.buffer.split(b"\n", 1)
            say("<", line.decode("utf-8", "replace"))
            self.lines.put_nowait(json.loads(line))

    async def send(self, message):
        line = (json.dumps(message, separators=(",", ":")) + "\n").encode()
        say(">", line.decode().rstrip()[:300])
        room = self.client.mtu_size - 3
        for i in range(0, len(line), room):
            await self.client.write_gatt_char(IN, line[i:i + room], response=True)

    async def hello(self):
        await self.client.start_notify(OUT, self.heard)
        await self.send({"hello": {"link": 1, "kind": "station", "number": self.number, "version": "a PC",
                                   "tells": ["stage"], "now": now_ms()}})
        return await self.until("hello", 5)

    async def until(self, key, seconds, value=None):
        """The next message with this key, whatever comes before it."""
        end = time.monotonic() + seconds
        while (left := end - time.monotonic()) > 0:
            try:
                m = await asyncio.wait_for(self.lines.get(), left)
            except asyncio.TimeoutError:
                break
            if key in m and (value is None or m[key] == value):
                return m
        return None

    async def ask(self, what, seconds=35):
        self.last_id += 1
        await self.send({"ask": what, "id": self.last_id, "now": now_ms()})
        end = time.monotonic() + seconds
        while (left := end - time.monotonic()) > 0:
            try:
                m = await asyncio.wait_for(self.lines.get(), left)
            except asyncio.TimeoutError:
                return None
            if self.last_id in (m.get("ok"), m.get("no")):
                return m
        return None


def a_stage(number, n_rows):
    rev = int(time.time()) & 0x7FFFFFFF                 # never used twice, as the station's count
    shift = rev % 7 / 100
    rows = [{"range_m": 113 + 37 * i, "up_mil": round(1.3 + 1.1 * i + shift, 2), "right_mil": round((-1) ** i * (0.6 + 0.04 * i), 2),
             "gust_right_mil": round((-1) ** i * (0.9 + 0.05 * i), 2)} for i in range(n_rows)]
    return {"rev": rev, "match": "PRS Rimfire, round two", "number": number, "name": "Port holes", "time_s": 120, "rows": rows}


async def find(number, seconds=15):
    say("*", "looking for a rifle")

    def right(_, adv):
        data = adv.service_data.get(SERVICE)
        if not data or len(data) < 6:
            return False
        link, kind, n = struct.unpack("<BBI", data[:6])
        return link == 1 and kind == 1 and number in (None, n)

    device = await BleakScanner.find_device_by_filter(right, timeout=seconds)
    if device is None:
        sys.exit("no rifle in reach: is Settings, Station open on it, or a station linked and the unit awake?")
    say("*", f"found {device.address}")
    return device


async def run(a):
    device = await find(a.number)
    t = time.monotonic()
    async with BleakClient(device, timeout=15, disconnected_callback=lambda _: say("*", "disconnected")) as client:
        s = Station(client, a.pretend)
        if await s.hello() is None:
            sys.exit("no hello")
        say("*", f"ready {time.monotonic() - t:.1f} s after it was found, packets of {client.mtu_size}")
        ok = True
        if a.what == "link":
            answer = await s.ask("link")
            ok = bool(answer and "ok" in answer)
            say("*", "linked: pairing" if ok else "not linked")
            if ok:
                await client.pair()
                await s.send({"want": ["card"]})
                ok = await s.until("tell", 8, "card") is not None
        elif a.what == "stage":
            stage = a_stage(a.stage, a.rows)
            await s.send({"want": ["card"]})
            ok = await s.until("want", 6) is not None         # said only once the bond's encryption is on
            await s.send({"tell": "stage", "now": now_ms(), "is": stage})
            end = time.monotonic() + a.seconds
            taken = False
            while time.monotonic() < end and client.is_connected and not taken:
                m = await s.until("tell", end - time.monotonic(), "card")
                taken = bool(m and m["is"] and m["is"].get("stage", {}).get("rev") == stage["rev"])
            say("*", "on the rifle" if taken else "waiting for Pull still")
        elif a.what == "forget":
            ok = "ok" in (await s.ask("forget", 5) or {})
            await client.unpair()
        else:
            await s.send({"tell": "stage", "now": now_ms(), "is": a_stage(1, 1)})
            await s.send({"want": ["card"]})
            answer = await s.ask("countdown.start", 5)
            ok = bool(answer and answer.get("why") == "not linked") and await s.until("tell", 3) is None
        say("*", "PASS" if ok else "FAIL")
        return 0 if ok else 1


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("what", choices=("link", "stage", "forget", "stranger"))
    p.add_argument("stage", nargs="?", type=int, default=4)
    p.add_argument("--rows", type=int, default=2)
    p.add_argument("--seconds", type=float, default=30)
    p.add_argument("--number", type=int)
    p.add_argument("--pretend", type=int, default=7654321)
    sys.exit(asyncio.run(run(p.parse_args())))

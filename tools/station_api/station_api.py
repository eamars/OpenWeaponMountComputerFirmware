"""The planning station's interface for an AI agent, served on a PC (ADR-035 step 4b, agent.md).

    venv/Scripts/python.exe tools/station_api/station_api.py --card DIR [--port 8080]

A stand-in for the station over Wi-Fi, to rehearse the interface on a PC. Every answer is the firmware's own
(devices/station/main/services/st_api.c), run by the PC build of the station (tools/sim, `--api`; built by
`tools/sim/sim.py --snap match`): this file is only its HTTP, as st_api_esp.c is the Tab5's. It has no resolver, as a
CI build has none.

What the station keeps of its own (the match in use, how many times it started) is in DIR's sibling DIR.state.json,
as the Tab5 keeps it in its own flash, not on the card.
"""
import argparse
import json
import pathlib
import subprocess
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

ROOT = pathlib.Path(__file__).resolve().parents[2]
SIM = ROOT / "build_sim" / "station_sim.exe"
WORLD = ROOT / "tools" / "sim" / "world.json"


class Station:
    """The PC build of the station, kept running: one request at a time, as the Tab5 takes them."""

    def __init__(self, card, world, sim):
        self.card = pathlib.Path(card).resolve()
        self.card.mkdir(parents=True, exist_ok=True)
        self.state_file = self.card.parent / (self.card.name + ".state.json")
        state = json.loads(self.state_file.read_text()) if self.state_file.exists() else {}
        self.boot = state.get("boot", 0) + 1
        cmd = [str(sim), "--card", str(self.card), "--world", str(world), "--no-resolver",
               "--setting", f"api_boot={self.boot - 1}"]
        if state.get("in_use"):
            cmd += ["--match", state["in_use"]]
        self.proc = subprocess.Popen(cmd + ["--api"], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        self.lock = threading.Lock()
        self.save_state(state.get("in_use"))

    def save_state(self, in_use):
        self.state_file.write_text(json.dumps({"boot": self.boot, "in_use": in_use}, indent=1))

    def ask(self, method, target, host, body=b""):
        with self.lock:
            self.proc.stdin.write(f"{method} {target} {host or '-'} {len(body)}\n".encode() + body)
            self.proc.stdin.flush()
            status, ctype, length, wait_s, screen = self.proc.stdout.readline().decode().split()
            data = self.proc.stdout.read(int(length))
            if method != "GET":                         # the match in use, kept as the Tab5 keeps it
                head = self.proc.stdin
                head.write(f"GET /api/v1/station {host or '-'} 0\n".encode())
                head.flush()
                n = int(self.proc.stdout.readline().decode().split()[2])
                self.save_state(json.loads(self.proc.stdout.read(n))["match_in_use"])
        return int(status), ctype, data, int(wait_s)


class Handler(BaseHTTPRequestHandler):
    st: Station = None
    protocol_version = "HTTP/1.1"

    def log_message(self, fmt, *args):
        print(f"{time.strftime('%Y-%m-%dT%H:%M')} {self.command} {self.path} -> {args[1] if len(args) > 1 else ''}")

    def handle_any(self):
        n = int(self.headers.get("Content-Length") or 0)
        body = self.rfile.read(n) if n else b""
        host = self.headers.get("Host")
        status, ctype, data, wait_s = self.st.ask(self.command, self.path, host, body)
        deadline = time.time() + wait_s                 # events not there yet: asked again until they are, or time is up
        while wait_s and time.time() < deadline:
            time.sleep(0.25)
            status, ctype, data, wait_s = self.st.ask(self.command, self.path, host, body)
        self.send_response(status)
        text = ctype.startswith("text") or ctype == "application/json"
        self.send_header("Content-Type", ctype + ("; charset=utf-8" if text else ""))
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    do_GET = do_PUT = do_POST = do_DELETE = handle_any


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--card", required=True, help="a folder laid out as the station's card")
    ap.add_argument("--port", type=int, default=8080)
    ap.add_argument("--world", default=str(WORLD), help="the sim's world (its clock and wind)")
    ap.add_argument("--sim", default=str(SIM), help="the PC build of the station (tools/sim)")
    args = ap.parse_args()
    if not pathlib.Path(args.sim).exists():
        raise SystemExit(f"{args.sim} is missing: build it with tools/sim/sim.py --snap match")
    Handler.st = Station(args.card, args.world, args.sim)
    server = ThreadingHTTPServer(("127.0.0.1", args.port), Handler)
    print(f"station stand-in on http://127.0.0.1:{args.port}, card {Handler.st.card}")
    server.serve_forever()


if __name__ == "__main__":
    main()

"""Host runner for the serial remote control.

Drives the device over its USB Serial/JTAG console, records the whole session to a log
file, counts failure markers and prints a verdict.

Usage (repo venv):
    venv\\Scripts\\python.exe tools\\remote_control\\rc_run.py send "state"
    venv\\Scripts\\python.exe tools\\remote_control\\rc_run.py scenario state_change --min-lvgl-stack 2048 --min-largest-dma 80000
    venv\\Scripts\\python.exe tools\\remote_control\\rc_run.py send snap   (PNG of the screen in logs/rc/snaps/)
    venv\\Scripts\\python.exe tools\\remote_control\\rc_run.py load <file.bin> --port COM5   (an application onto the Tab5:
        onto its card, into its flash, and started; or the name of one on the card already, "Planning station"; over
        Wi-Fi with --host, any of the Tab5's names or its address)

Opening the port may reset the board. After opening, the runner sends `state` every 2 s until
the device answers, so the boot is part of the session and its markers are counted. During that
boot, `rst:` lines are expected, and one abort right after "Failed to detect BNO085" is allowed.

Over Wi-Fi (ADR-013; Settings, Unit, Developer: Wi-Fi remote control on), the same commands, snaps and log:
    venv\\Scripts\\python.exe tools\\remote_control\\rc_run.py find
    venv\\Scripts\\python.exe tools\\remote_control\\rc_run.py send state --host owmc-8626470.local
    venv\\Scripts\\python.exe tools\\remote_control\\rc_run.py scenario state_change --host 192.168.2.150
The radio stops whenever the unit idles, so over Wi-Fi a scenario idles with `idle <s>` (the unit wakes itself by
a timer) and connects again after it. Connecting never resets the unit; the ROM's reset lines are console only.

Every scenario but `watchdog` ends by asking `lastreset`: an uptime shorter than the run means the unit restarted during
it (a crash it came back from by itself), and the run fails, over USB and over Wi-Fi alike.
"""

import argparse
import base64
import datetime
import hashlib
import http.client
import json
import pathlib
import re
import socket
import statistics
import struct
import sys
import time
import urllib.parse
import zlib

import serial

DEFAULT_PORT = "COM11"
RC_NET_PORT = 3333                      # rc_net.h
RC_NET_SERVICE = "_owmc-rc._tcp.local."
LOADER_NET_SERVICE = "_owmc-loader._tcp.local."    # devices/station/loader/main/net.c
NET_CONNECT_TIMEOUT_S = 3.0
NET_RECONNECT_PERIOD_S = 2.0
FIND_S = 4.0
BAUD_RATE = 115200
REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
# Outside build/: idf.py fullclean and set-target delete build/, and with it the evidence (ADR-005 B22)
DEFAULT_LOG_DIR = REPO_ROOT / "logs" / "rc"
DEFAULT_SNAP_DIR = DEFAULT_LOG_DIR / "snaps"
# The panel's pixel area has rounded corners: R2.30 mm at 0.078 mm a pixel (DO0164FMST05 datasheet, ADR-006)
PANEL_CORNER_RADIUS_PX = 30

COMMAND_TIMEOUT_S = 5.0
SNAP_TIMEOUT_S = 60.0     # the station's 1280 x 720 screen, a picture behind it: some MB of data
SNAP_LINE_TRIES = 3       # a lost snap line asked for again at most this many times
SNAP_PAIRS_BYTES = 384    # a snap line's pairs, all but the last (components/rc_snap)
READY_TIMEOUT_S = 60.0
READY_PROBE_PERIOD_S = 2.0
STATS_PERIOD_S = 30.0
IP_TIMEOUT_S = 90.0
READ_POLL_S = 0.05
LOADER_READY_S = 25.0     # the station or the loader answers well within it from a restart
LOADER_CARD_S = 20.0      # a file of 14 MB read whole for its checksum
LOADER_PUT_BYTES_S = 125000   # what the chip's USB port takes (measured, 2026-12-24)
LOADER_QUIET_S = 5.0      # between two answers of the loader while a file goes to the card
LOADER_LOAD_S = 180.0     # the one in use saved, then 14 MB into the flash
LOADER_START_S = 8.0      # the application's first lines
LOADER_NET_S = 40.0       # a restart, and the network joined again
HOST_RX_QUEUE_BYTES = 1 << 20   # Windows receive queue requested after open

IP_ADDRESS_MARKER = "Connected with IP Address:"
BNO085_DETECT_MARKER = "Failed to detect BNO085"
ABORT_MARKER = "abort() was called"
RESET_MARKER = "rst:0x"
WATCHDOG_TRIGGER_MARKER = "Task watchdog got triggered"
WATCHDOG_TRIGGER_TIMEOUT_S = 15.0   # the task watchdog timeout is 5 s
CORE_DUMP_SAVED_MARKER = "Core dump has been saved to flash."
CRASH_MARKERS = (RESET_MARKER, "Guru Meditation", ABORT_MARKER)  # expected in the watchdog scenario

# Every @ok reply starts with the command's own prefix, so a stale reply cannot answer the next command
# How a command's reply starts, where it is not "@ok <command>"
REPLY_PREFIXES = {
    # the unit's, the planning station's, its loader's (ADR-035), the shot timer's (ADR-036)
    "state": ("@ok tile=", "@ok station ", "@ok loader ", "@ok timer "),
    "stats": "@ok free_int=",
}
FAILURE_MARKERS = (
    RESET_MARKER,
    "Guru Meditation",
    ABORT_MARKER,
    "ESP_ERR_NO_MEM",
    "queue) color failed",
    "stack overflow",
    "alloc_failed:",
)

LVGL_TASK_NAME = "taskLVGL"

# Where the level is: the unit's `state` says (home=); firmware from before ADR-027 had it here and does not say.
# learn_tiles() sets these from the unit at the start of a session
HOME_TILE = (2, 1)
ENTERABLE_TILES = ()
RESOLVER_TILES = ()
TILE_DWELL_S = 3.0
IDLE_CYCLES = 3
IDLE_DURATION_S = 20.0
AFTER_WAKE_S = 10.0
WATCHDOG_AFTER_WAKE_S = 2.0  # watchdog scenario: LVGL resumed and feeding before `hang`
AFTER_ROTATION_S = 5.0
WIFI_OFF_S = 10.0
ROTATION_DWELL_S = 120.0
KEEP_AWAKE_S = 20.0       # re-select the home tile this often during long dwells
WATCH_PERIOD_S = 10.0     # watch scenario: one `state` check this often
READY_DRAIN_S = 1.0       # after the first answer, replies to earlier probes may still arrive
FINAL_PUMP_S = 5.0        # keep reading this long after a scenario's last command
RESTARTING_SCENARIOS = ("watchdog", "timer_keep")    # restart the device on purpose: not failed by it
# The level tile's layers (ADR-017), by their stored numbers (digital_level_view_controller.h)
LAYER_BACKGROUNDS = 4     # Level, Block, Chevrons, Off
LAYER_FOREGROUNDS = 4     # Match, Off, Dope, Stream
LAYER_TOUR_ROUNDS = 3
LAYER_TOUR_DWELL_S = 2.0
LAYER_TOUR_MAX_LOSS_BYTES = 1024    # free internal RAM may end this much lower than it started


class NetPort:
    """The unit's remote control over Wi-Fi, read and written like the serial port.

    The connection drops whenever the unit idles (its radio stops), mostly without a word: reads then return
    nothing until `drop()` and the next read, which connects again (at most every NET_RECONNECT_PERIOD_S).
    """

    def __init__(self, host: str, port: int = RC_NET_PORT):
        self.address = (host, port)
        self.sock = None
        self.next_try = 0.0
        self._connect()

    def _connect(self) -> bool:
        self.next_try = time.monotonic() + NET_RECONNECT_PERIOD_S
        try:
            sock = socket.create_connection(self.address, timeout=NET_CONNECT_TIMEOUT_S)
        except OSError:
            return False
        sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        sock.settimeout(0)
        self.sock = sock
        return True

    def drop(self):
        """Close the connection; the next read or write connects again."""
        if self.sock is not None:
            self.sock.close()
        self.sock = None
        self.next_try = 0.0

    def read(self, size: int) -> bytes:
        if self.sock is None:
            if time.monotonic() >= self.next_try:
                self._connect()
            return b""
        try:
            data = self.sock.recv(size)
        except BlockingIOError:
            return b""
        except OSError:
            data = b""
        if not data:
            self.drop()
        return data

    def write(self, data: bytes):
        if self.sock is None and not self._connect():
            return
        try:
            self.sock.settimeout(NET_CONNECT_TIMEOUT_S)
            self.sock.sendall(data)
            self.sock.settimeout(0)
        except OSError:
            self.drop()

    def flush(self):
        pass

    def close(self):
        self.drop()


def find_units() -> list:
    """The units announcing the remote control over Wi-Fi: (host name, "addresses  version") pairs."""
    from zeroconf import ServiceBrowser, Zeroconf

    zc = Zeroconf()
    found = {}

    class Listener:
        def add_service(self, zc, kind, name):
            info = zc.get_service_info(kind, name, 3000)
            if info is not None:
                version = (info.properties or {}).get(b"version", b"?").decode(errors="replace")
                if kind == LOADER_NET_SERVICE:
                    version = "the Tab5's list of applications: rc_run.py load --host"
                addresses = ", ".join(socket.inet_ntoa(a) for a in info.addresses)
                found[info.server.rstrip(".")] = f"{addresses}  {version}"

        def update_service(self, zc, kind, name):
            self.add_service(zc, kind, name)

        def remove_service(self, zc, kind, name):
            pass

    ServiceBrowser(zc, [RC_NET_SERVICE, LOADER_NET_SERVICE], Listener())
    time.sleep(FIND_S)
    zc.close()
    return sorted(found.items())


def _pixel_count(chunks) -> int:
    """How many pixels a snap's run-length pairs cover."""
    return sum(count for count, _ in struct.iter_unpack("<HH", b"".join(chunks)))


def _snap_line(item: str, lines: int):
    """A numbered snap line ("<i> <base64>") as (i, its pairs), or (None, None) when it arrived short or broken.

    Every line but the last holds 96 pairs (384 bytes); the last one is checked by the image's pixel count.
    """
    number, _, data = item.partition(" ")
    if not number.isdigit():
        return None, None
    index = int(number)
    try:
        pairs = base64.b64decode(data, validate=True)
    except ValueError:
        return None, None
    if index >= lines or len(pairs) % 4 or (index < lines - 1 and len(pairs) != SNAP_PAIRS_BYTES):
        return None, None
    return index, pairs


class Session:
    """One session, over the serial console or Wi-Fi: port, log file, reply matching, marker counting and readings."""

    def __init__(self, port: str, log_path: pathlib.Path, host: str = None):
        """Open the log file and the serial port without asserting DTR or RTS, or connect to the unit over Wi-Fi.

        Args:
            port: Serial port name, e.g. COM11; not used with host.
            log_path: File that receives every line sent and received, with local timestamps.
            host: The unit's address or mDNS name, for the remote control over Wi-Fi.
        """
        log_path.parent.mkdir(parents=True, exist_ok=True)
        self.log_path = log_path
        self.log = open(log_path, "w", encoding="utf-8")
        self.is_net = host is not None
        self._init_state()
        if self.is_net:
            self.port = NetPort(host)
            return

        self.port_name = port
        self._open_serial()

    def _open_serial(self):
        # Configure before open so pyserial never raises DTR/RTS (which can hold the chip in reset)
        self.port = serial.Serial()
        self.port.port = self.port_name
        self.port.baudrate = BAUD_RATE
        self.port.timeout = 0
        self.port.dsrdtr = False
        self.port.rtscts = False
        self.port.dtr = False
        self.port.rts = False
        self.port.open()
        if hasattr(self.port, "set_buffer_size"):
            # pyserial asks Windows for a 4 KB receive queue on open; a burst larger than that
            # between two reads stalls the USB link and the device drops console output
            self.port.set_buffer_size(rx_size=HOST_RX_QUEUE_BYTES, tx_size=4096)

    def _init_state(self):
        self.rx_buffer = b""
        self.lines = []           # every received line, in order
        self.replies = []         # received @ok/@err lines not yet matched to a command
        self.failures = []        # verdict reasons
        self.markers = []         # (marker, line) of every counted failure marker
        self.booting = True       # until the device first answers `state`
        self.bno085_detect_seen = False
        self.bno085_abort_allowed = True
        self.min_stack = {}       # task name -> lowest free stack seen (B)
        self.min_largest_dma = None
        self.last_stats_time = None
        self.snap_header = None   # "@snap <w> <h> <format>" of the screen copy being received
        self.snap_data = []       # its "@sd" base64 lines
        self.device = "unit"      # "unit", "station" (ADR-035) or "timer" (ADR-036), as its `state` says

    def close(self):
        """Close the port and the log file."""
        self.port.close()
        self.log.close()

    def _write_log(self, direction: str, text: str):
        """Append one timestamped line to the session log."""
        stamp = datetime.datetime.now().strftime("%H:%M:%S.%f")[:-3]
        self.log.write(f"{stamp} {direction} {text}\n")
        self.log.flush()

    def _check_markers(self, line: str):
        """Count failure markers in one received line, allowing the known boot ones."""
        if BNO085_DETECT_MARKER in line:
            self.bno085_detect_seen = True

        for marker in FAILURE_MARKERS:
            if marker not in line:
                continue
            if self.booting and marker == RESET_MARKER:
                continue  # opening the port resets the board
            if (self.booting and marker == ABORT_MARKER and self.bno085_detect_seen
                    and self.bno085_abort_allowed):
                self.bno085_abort_allowed = False  # the one known abort on first boot after a reset
                continue
            self.markers.append((marker, line))

    def pump(self, duration_s: float):
        """Read and process received lines for duration_s seconds (0 reads what is waiting)."""
        deadline = time.monotonic() + duration_s
        while True:
            chunk = self.port.read(4096)
            while len(chunk) % 4096 == 0 and chunk:     # more waiting: a large snap outruns one read a poll
                more = self.port.read(4096)
                chunk += more
                if len(more) < 4096:
                    break
            if chunk:
                self.rx_buffer += chunk
                *complete, self.rx_buffer = self.rx_buffer.split(b"\n")
                for raw in complete:
                    line = raw.decode("utf-8", errors="replace").rstrip("\r")
                    if line.startswith("@sd "):
                        self.snap_data.append(line[4:])  # screen copy data: kept, not logged line by line
                        continue
                    if line.startswith("@snap "):
                        self.snap_header = line
                    self._write_log("<", line)
                    self.lines.append(line)
                    self._check_markers(line)
                    if line.startswith("@ok") or line.startswith("@err"):
                        self.replies.append(line)
            if time.monotonic() >= deadline:
                return
            time.sleep(READ_POLL_S)

    def _reply_matches(self, line: str, reply: str) -> bool:
        """True when reply can be the answer to command line (any @err counts)."""
        if reply.startswith("@err"):
            return True
        cmd = line.split()[0] if line.split() else ""
        if not cmd or not reply.startswith(REPLY_PREFIXES.get(cmd, f"@ok {cmd}")):
            return False
        # the unit's `state` and `tile` share a prefix; only `state` reports the rotation
        if cmd == "state":
            return " rot=" in reply or not reply.startswith("@ok tile=")
        if cmd == "tile":
            return " rot=" not in reply
        return True

    def _exchange(self, line: str, timeout_s: float):
        """Send one command line and return its reply line, or None on timeout."""
        # One outstanding command at a time: anything left over belongs to an earlier command
        self.pump(0)
        for stale in self.replies:
            self._write_log("!", f"unmatched reply dropped: {stale}")
        self.replies.clear()

        self._write_log(">", line)
        self.port.write((line + "\n").encode("ascii"))
        self.port.flush()

        deadline = time.monotonic() + timeout_s
        while time.monotonic() < deadline:
            self.pump(READ_POLL_S)
            while self.replies:
                reply = self.replies.pop(0)
                if self._reply_matches(line, reply):
                    return reply
                self._write_log("!", f"reply not matching '{line}' dropped: {reply}")
        return None

    def idle_over_net(self, duration_s: float):
        """Over Wi-Fi: `idle <s>`, then connect again once the unit has woken itself and has its address back.

        The reply to `idle` may be lost with the radio, so a missing one is not a failure.
        """
        line = f"idle {int(duration_s)}"
        reply = self._exchange(line, COMMAND_TIMEOUT_S)
        print(f"> {line}\n  {reply or '(no reply: the radio stopped first)'}")
        if reply is not None and not reply.startswith("@ok"):
            self.failures.append(f"{line}: {reply}")
        deadline = time.monotonic() + duration_s
        while time.monotonic() < deadline:
            self.pump(READ_POLL_S)
        self.port.drop()
        if not self.wait_ready():
            self.failures.append("no answer after the timed idle")

    def wait_ready(self, timeout_s: float = READY_TIMEOUT_S) -> bool:
        """Send `state` every 2 s until the device answers @ok, for up to timeout_s.

        Returns:
            True when the device answered; False (and a verdict reason) otherwise.
        """
        deadline = time.monotonic() + timeout_s
        while time.monotonic() < deadline:
            reply = self._exchange("state", READY_PROBE_PERIOD_S)
            if reply is not None and reply.startswith("@ok"):
                self.booting = False
                self.ready = reply
                self.device = ("station" if reply.startswith(("@ok station", "@ok loader"))
                               else "timer" if reply.startswith("@ok timer") else "unit")
                print(f"ready: {reply}")
                # Probes sent while the device booted may be answered in a burst; drop those answers
                self.pump(READY_DRAIN_S)
                for stale in self.replies:
                    self._write_log("!", f"reply to an earlier probe dropped: {stale}")
                self.replies.clear()
                return True
        self.failures.append(f"device not ready within {timeout_s:.0f} s")
        return False

    def command(self, line: str, timeout_s: float = COMMAND_TIMEOUT_S) -> str:
        """Send one command, record a failure unless it answers @ok, and return the reply.

        Args:
            line: Command line without line ending, e.g. "rot 1".
            timeout_s: How long to wait for the reply.

        Returns:
            The reply line, or an empty string on timeout.
        """
        reply = self._exchange(line, timeout_s)
        if reply is None:
            self.failures.append(f"timeout: {line}")
            print(f"> {line}\n  (no reply)")
            return ""
        print(f"> {line}\n  {reply}")
        if not reply.startswith("@ok"):
            self.failures.append(f"{line}: {reply}")
        if line == "stats" and reply.startswith("@ok"):
            self._record_stats(reply)
        return reply

    def snap(self, path: pathlib.Path) -> bool:
        """Copy the screen (`snap`) and save it as a PNG; the panel's rounded corners are tinted red.

        Lines that arrive numbered ("@sd <i> <data>") and are lost or short are asked for again (`snap line <i>`):
        the station's USB console loses a packet now and then, which on its large screen leaves no copy whole.

        Args:
            path: PNG file to write.

        Returns:
            True when the copy arrived whole and was saved.
        """
        self.snap_header = None
        self.snap_data = []
        reply = self.command("snap", SNAP_TIMEOUT_S)
        if not reply.startswith("@ok snap") or self.snap_header is None:
            return False
        _, width, height, fmt = self.snap_header.split()
        width, height = int(width), int(height)
        lines = int(reply.split("lines=")[1])
        if fmt != "rgb565rle":
            self.failures.append(f"snap: format {fmt}")
            return False

        numbered = bool(self.snap_data) and " " in self.snap_data[0]
        if not numbered:        # a unit from before the lines were numbered: all or nothing
            if len(self.snap_data) != lines:
                self.failures.append(f"snap: {len(self.snap_data)} of {lines} data lines")
                return False
            chunks = [base64.b64decode(chunk) for chunk in self.snap_data]
        else:
            got = {}
            for item in self.snap_data:
                index, data = _snap_line(item, lines)
                if index is not None:
                    got[index] = data
            for index in range(lines):
                for _ in range(SNAP_LINE_TRIES):
                    if index in got:
                        break
                    self.snap_data = []
                    if self.command(f"snap line {index}").startswith("@ok") and self.snap_data:
                        number, data = _snap_line(self.snap_data[-1], lines)
                        if number == index:
                            got[index] = data
                if index not in got:
                    self.failures.append(f"snap: line {index} of {lines} lost")
                    return False
            chunks = [got[i] for i in range(lines)]
            # the last line has no fixed length: a short one shows only in the count, and is asked for once more
            if _pixel_count(chunks) != width * height:
                self.snap_data = []
                if self.command(f"snap line {lines - 1}").startswith("@ok") and self.snap_data:
                    number, data = _snap_line(self.snap_data[-1], lines)
                    if number == lines - 1:
                        chunks[-1] = data

        pixels = []
        for count, value in struct.iter_unpack("<HH", b"".join(chunks)):
            pixels.extend([value] * count)
        if len(pixels) != width * height:
            self.failures.append(f"snap: {len(pixels)} pixels, expected {width * height}")
            return False

        write_snap_png(path, width, height, pixels, self.device)
        self._write_log("#", f"snap saved: {path}")
        print(f"snap: {path}")
        return True

    def _record_stats(self, reply: str):
        """Keep the lowest largest_dma and the lowest free stack per task from a stats reply."""
        for token in reply.split()[1:]:
            key, separator, value = token.partition("=")
            if not separator or not value.isdigit():
                continue
            number = int(value)
            if key == "largest_dma":
                if self.min_largest_dma is None or number < self.min_largest_dma:
                    self.min_largest_dma = number
            elif key.startswith("stack:"):
                task = key[len("stack:"):]
                if task not in self.min_stack or number < self.min_stack[task]:
                    self.min_stack[task] = number

    def stats(self):
        """Take one stats reading now."""
        self.last_stats_time = time.monotonic()
        self.command("stats")

    def dwell(self, duration_s: float):
        """Keep reading the log for duration_s seconds, taking stats every 30 s."""
        deadline = time.monotonic() + duration_s
        while True:
            now = time.monotonic()
            if now >= deadline:
                return
            if self.last_stats_time is None or now - self.last_stats_time >= STATS_PERIOD_S:
                self.stats()
                continue
            next_stats = self.last_stats_time + STATS_PERIOD_S
            self.pump(min(deadline, next_stats) - now)

    def wait_for_log(self, text: str, timeout_s: float, start_index: int) -> bool:
        """Wait for a received line containing text, taking stats every 30 s meanwhile.

        Args:
            text: Substring to look for.
            timeout_s: Longest wait in seconds.
            start_index: Index into the received lines to search from (lines that arrived while
                the triggering commands were answered count too).

        Returns:
            True when the line arrived in time.
        """
        deadline = time.monotonic() + timeout_s
        while time.monotonic() < deadline:
            self.dwell(1.0)
            if any(text in line for line in self.lines[start_index:]):
                return True
        return False

    def verdict(self, min_lvgl_stack, min_largest_dma) -> bool:
        """Print the readings and the verdict line.

        Args:
            min_lvgl_stack: Floor for taskLVGL's lowest free stack in bytes, or None.
            min_largest_dma: Floor for the lowest largest DMA-capable block in bytes, or None.

        Returns:
            True for PASS.
        """
        reasons = list(self.failures)

        if self.markers:
            kinds = sorted({marker for marker, _ in self.markers})
            reasons.append(f"failure markers={len(self.markers)} ({', '.join(kinds)})")
            for marker, line in self.markers:
                print(f"MARKER {marker}: {line}")

        print(f"READING largest_dma_min={self.min_largest_dma}")
        for task in sorted(self.min_stack):
            print(f"READING stack_min {task}={self.min_stack[task]}")

        if min_lvgl_stack is not None:
            lvgl_stack = self.min_stack.get(LVGL_TASK_NAME)
            if lvgl_stack is None:
                reasons.append(f"no {LVGL_TASK_NAME} stack reading")
            elif lvgl_stack < min_lvgl_stack:
                reasons.append(f"{LVGL_TASK_NAME} stack {lvgl_stack} < {min_lvgl_stack}")

        if min_largest_dma is not None:
            if self.min_largest_dma is None:
                reasons.append("no largest_dma reading")
            elif self.min_largest_dma < min_largest_dma:
                reasons.append(f"largest_dma {self.min_largest_dma} < {min_largest_dma}")

        print(f"log: {self.log_path}")
        if reasons:
            print("VERDICT FAIL " + "; ".join(reasons))
            return False
        print("VERDICT PASS")
        return True


def outside_panel(x: int, y: int, width: int, height: int, device: str = "unit") -> bool:
    """True when pixel (x, y) is one the device's screen does not show: the unit's rounded corners, outside the timer's
    round (ADR-036: 466 across, its frame's middle); the station's panel is square and shows all."""
    if device == "station":
        return False
    if device == "timer":
        return (x - (width - 1) / 2) ** 2 + (y - (height - 1) / 2) ** 2 > 233 ** 2
    radius = PANEL_CORNER_RADIUS_PX
    cx = radius if x < radius else (width - 1 - radius if x > width - 1 - radius else None)
    cy = radius if y < radius else (height - 1 - radius if y > height - 1 - radius else None)
    if cx is None or cy is None:
        return False
    return (x - cx) ** 2 + (y - cy) ** 2 > radius ** 2


def write_snap_png(path: pathlib.Path, width: int, height: int, pixels: list, device: str = "unit"):
    """Write RGB565 pixels as an RGB PNG; pixels the device's screen cannot show (outside_panel) are tinted red, so
    content cut by its edge stands out."""
    rows = bytearray()
    for y in range(height):
        rows.append(0)  # PNG filter: none
        for x in range(width):
            v = pixels[y * width + x]
            r = ((v >> 11) & 0x1F) * 255 // 31
            g = ((v >> 5) & 0x3F) * 255 // 63
            b = (v & 0x1F) * 255 // 31
            if outside_panel(x, y, width, height, device):
                r, g, b = (r + 255) // 2, g // 2, b // 2
            rows += bytes((r, g, b))

    def chunk(kind: bytes, data: bytes) -> bytes:
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)

    path.parent.mkdir(parents=True, exist_ok=True)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(bytes(rows), 9)))
        f.write(chunk(b"IEND", b""))


def wait_for_ip_address(session: Session, start_index: int, accept_connected: bool):
    """Wait for the IP address log line; record a failure if it does not come.

    Args:
        session: The open session.
        start_index: Index into the received lines from which the line counts.
        accept_connected: When the line does not come, accept a device that `state` reports as
            already connected (turning Wi-Fi on while it is on and connected prints no new line).
    """
    # Ask first: waiting 90 s for a line that never comes lets the device go idle, which stops Wi-Fi
    if accept_connected and " ip=1" in session.command("state"):
        print("note: state reports the device already connected")
        return
    if session.wait_for_log(IP_ADDRESS_MARKER, IP_TIMEOUT_S, start_index):
        return
    session.failures.append(f"no '{IP_ADDRESS_MARKER}' within {IP_TIMEOUT_S:.0f} s")


def tiles_around(home, resolver):
    """The tiles a user can enter, from the level's: the timer above it, the dope card below, Settings right of it,
    and the factory's calibration at (0, 2) (main_tileview.c). (0, 0) and (0, 1) are entered by the unit only. With
    the resolver, its three tiles left of the level (ADR-027)."""
    col, row = home
    around = ((col, row - 1), (col, row), (col, row + 1), (col + 1, row), (0, 2))
    return around, tuple((col - i, row) for i in (1, 2, 3)) if resolver else ()


def learn_tiles(session: "Session"):
    """Set HOME_TILE, ENTERABLE_TILES and RESOLVER_TILES from the unit's state."""
    global HOME_TILE, ENTERABLE_TILES, RESOLVER_TILES
    reply = session.command("state")
    home = re.search(r"home=(\d+),(\d+)", reply)
    HOME_TILE = (int(home.group(1)), int(home.group(2))) if home else (2, 1)
    ENTERABLE_TILES, RESOLVER_TILES = tiles_around(HOME_TILE, "resolver=1" in reply)


def scenario_state_change(session: Session):
    """State-change routine: Wi-Fi on and save, tile tour, idle/wake, rotation, Wi-Fi off/on."""
    session.stats()

    start_index = len(session.lines)
    session.command("wifi on")
    session.command("save wifi")
    wait_for_ip_address(session, start_index, accept_connected=True)

    for col, row in ENTERABLE_TILES + RESOLVER_TILES + (HOME_TILE,):
        session.command(f"tile {col} {row}")
        session.dwell(TILE_DWELL_S)

    for _ in range(IDLE_CYCLES):
        if session.is_net:
            session.idle_over_net(IDLE_DURATION_S)
        else:
            session.command("idle")
            session.dwell(IDLE_DURATION_S)
            session.command("wake")
        session.dwell(AFTER_WAKE_S)

    # Turn to another rotation and back to the unit's own, so the saved setting ends as it was found (it used to end
    # on a fixed 2 and overwrote the owner's)
    match = re.search(r"rot=(\d)", session.command("state"))
    own_rotation = int(match.group(1)) if match else 2
    for rotation in ((own_rotation + 1) % 4, own_rotation):
        session.command(f"rot {rotation}")
        session.command("save system")
        session.dwell(AFTER_ROTATION_S)

    if session.is_net:
        # Wi-Fi off would end the session itself; the run over USB covers it
        print("note: Wi-Fi off and on skipped over Wi-Fi")
    else:
        session.command("wifi off")
        session.dwell(WIFI_OFF_S)
        start_index = len(session.lines)
        session.command("wifi on")
        wait_for_ip_address(session, start_index, accept_connected=False)

    session.stats()


def dwell_awake(session: Session, duration_s: float):
    """Dwell like dwell(), but re-select the home tile every KEEP_AWAKE_S seconds.

    `stats` does not count as user activity, so a long dwell would let the device go idle (the
    owner's unit idles after about 60 s). Re-selecting the tile already shown is a no-op that
    counts as activity, the same job the owner's countdown timer did in the manual runs.
    """
    deadline = time.monotonic() + duration_s
    while True:
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            return
        session.dwell(min(KEEP_AWAKE_S, remaining))
        if deadline - time.monotonic() > 0:
            session.command(f"tile {HOME_TILE[0]} {HOME_TILE[1]}")


def scenario_rotation_sweep(session: Session):
    """Each rotation 0..3 with 120 s on the digital level tile, stats every 30 s."""
    session.command(f"tile {HOME_TILE[0]} {HOME_TILE[1]}")
    for rotation in range(4):
        session.command(f"rot {rotation}")
        session.stats()
        dwell_awake(session, ROTATION_DWELL_S)
    session.stats()


def scenario_watch(session: Session):
    """state_change, then check `state` every WATCH_PERIOD_S for session.watch_s seconds.

    Hunts the LVGL lock freeze seen on 2026-11-06. With the LVGL watchdog a freeze panics and
    reboots within 5 s: the `rst:` marker fails the run and the core dump stays on the device.
    """
    scenario_state_change(session)

    deadline = time.monotonic() + session.watch_s
    while time.monotonic() < deadline:
        session.dwell(WATCH_PERIOD_S)
        session.command("state")


# Wake profile (ADR-009)
WAKE_PROFILE_CYCLES = 8
WAKE_PROFILE_IDLE_S = 10.0
WAKE_PROFILE_AFTER_WAKE_S = 2.5    # the device reports 1 s after LVGL resumes
WAKE_PROFILE_FIELDS = ("exit", "panel_on", "resumed", "frame", "te_idle", "te_awake", "idle_ms")


def wake_profile_summary(lines):
    """Median of each wake_prof field over the given log lines; -1 (not seen) values are left out."""
    values = {name: [] for name in WAKE_PROFILE_FIELDS}
    count = 0
    for line in lines:
        if "wake_prof:" not in line:
            continue
        count += 1
        for name in WAKE_PROFILE_FIELDS:
            match = re.search(rf" {name}=(-?[\d.]+)", line)
            if match and float(match.group(1)) >= 0:
                values[name].append(float(match.group(1)))
    medians = {name: (statistics.median(v) if v else None) for name, v in values.items()}
    return count, medians


def scenario_wake_profile(session: Session):
    """Wake from idle on the level tile, timed by the device's `wake_prof:` lines.

    Needs a build with WAKE_PROFILING_ENABLED. WAKE_PROFILE_CYCLES of idle for WAKE_PROFILE_IDLE_S then `wake`.
    `top` once while active and once while idle (verification builds with run-time stats).
    """
    session.command(f"tile {HOME_TILE[0]} {HOME_TILE[1]}")
    session.dwell(3.0)
    session.command("top 3000")
    session.command("idle")
    session.dwell(3.0)
    session.command("top 3000")
    session.command("wake")
    session.dwell(WAKE_PROFILE_AFTER_WAKE_S)

    start_index = len(session.lines)
    for _ in range(WAKE_PROFILE_CYCLES):
        session.command("idle")
        session.dwell(WAKE_PROFILE_IDLE_S)
        session.command("wake")
        session.dwell(WAKE_PROFILE_AFTER_WAKE_S)
    count, medians = wake_profile_summary(session.lines[start_index:])

    print("wake profile (medians, ms from the wake request):")
    shown = " ".join(f"{name}={'-' if v is None else f'{v:.1f}'}" for name, v in medians.items())
    print(f"  wakes={count}: {shown}")
    if count < WAKE_PROFILE_CYCLES:
        session.failures.append(f"{count} of {WAKE_PROFILE_CYCLES} wake_prof lines")


IDLE_CYCLES_DURATION_S = 600.0    # the owner caps cycle tests at 10 minutes
IDLE_CYCLE_IDLE_S = 10.0
IDLE_CYCLE_AWAKE_S = 4.0


def scenario_idle_cycles(session: Session):
    """Idle and wake on the level tile for IDLE_CYCLES_DURATION_S, `state` after each wake.

    A wake that never completes (the LVGL lock held, the LVGL watchdog's reboot) shows as a failure marker or a lost
    `state` reply. With WAKE_PROFILING_ENABLED, the medians of the `wake_prof:` lines are printed as well.
    """
    session.command(f"tile {HOME_TILE[0]} {HOME_TILE[1]}")
    start_index = len(session.lines)
    cycles = 0
    deadline = time.monotonic() + IDLE_CYCLES_DURATION_S
    while time.monotonic() < deadline:
        session.command("idle")
        session.dwell(IDLE_CYCLE_IDLE_S)
        session.command("wake")
        session.dwell(IDLE_CYCLE_AWAKE_S)
        session.command("state")
        cycles += 1
    count, medians = wake_profile_summary(session.lines[start_index:])
    print(f"idle cycles: {cycles}")
    if count:
        shown = " ".join(f"{name}={'-' if v is None else f'{v:.1f}'}" for name, v in medians.items())
        print(f"  wake_prof lines={count}: {shown}")


def wait_for_text(session: Session, text: str, timeout_s: float, start_index: int) -> bool:
    """Read the log (sending nothing) until a line from start_index on contains text."""
    deadline = time.monotonic() + timeout_s
    while time.monotonic() < deadline:
        session.pump(READ_POLL_S)
        if any(text in line for line in session.lines[start_index:]):
            return True
    return False


def scenario_watchdog(session: Session):
    """Prove the LVGL lock-up watchdog (the unit's, the station's): `hang` must end in a task watchdog panic and a reboot.

    Takes the LVGL lock and never gives it back (the freeze seen on 2026-11-06). Passes when the
    task watchdog names the `lvgl` user, the device boots again, reports the watchdog reset and
    has a core dump stored. The crash's own markers (panic, reset) are expected and not counted.
    """
    # The LVGL watchdog is paused while idle by design, so `hang` in idle only locks the unit
    # until the next wake (ADR-005 B23). Wake first, and leave time for LVGL to resume.
    if session.device == "unit":            # the others' screens never stop
        if not session.command("wake").startswith("@ok"):
            return
        session.dwell(WATCHDOG_AFTER_WAKE_S)

    if not session.command("hang").startswith("@ok"):
        return

    start_index = len(session.lines)
    markers_before = len(session.markers)
    if not wait_for_text(session, WATCHDOG_TRIGGER_MARKER, WATCHDOG_TRIGGER_TIMEOUT_S, start_index):
        session.failures.append(f"no '{WATCHDOG_TRIGGER_MARKER}' within {WATCHDOG_TRIGGER_TIMEOUT_S:.0f} s of hang")
        return
    if not wait_for_text(session, " - lvgl", 2.0, start_index):
        session.failures.append("task watchdog fired without naming the lvgl user")

    session.booting = True  # the reset that follows is the expected one
    if not session.wait_ready():
        return

    # Forgive only the crash's own markers; anything else (no memory, stack overflow) still counts
    crash = session.markers[markers_before:]
    session.markers[markers_before:] = [(m, l) for m, l in crash if m not in CRASH_MARKERS]
    for marker, line in crash:
        if marker in CRASH_MARKERS:
            print(f"expected crash marker {marker}: {line}")

    crash_lines = session.lines[start_index:]
    reset_lines = [line for line in crash_lines if "Reset reason:" in line]
    print(f"reset: {reset_lines[-1] if reset_lines else '(none)'}")
    if not any("TASK_WDT" in line or "PANIC" in line for line in reset_lines):
        session.failures.append("no watchdog or panic reset reason after the reboot")
    # The dump is never erased, so ask for this crash's save line, not the boot's summary of any dump
    if not any(CORE_DUMP_SAVED_MARKER in line for line in crash_lines):
        session.failures.append(f"no '{CORE_DUMP_SAVED_MARKER}' during the crash")


# Level motion (ADR-009 step 3): the level's drawing while the owner rocks the unit, from the device's
# `display_prof:` and `digital_level_prof:` lines (a build with DISPLAY_PROFILING_ENABLED). The scenario wakes the
# unit, gives the owner LEVEL_MOTION_START_S to pick it up, then records LEVEL_MOTION_RECORD_S. Windows with no
# redraw (idle) are left out. The per-frame figures do not depend on how hard the unit is rocked, so two runs by
# hand compare between builds
LEVEL_MOTION_START_S = 8.0
LEVEL_MOTION_RECORD_S = 30.0
LEVEL_MOTION_MIN_WINDOWS = 20


def prof_pair(line: str, name: str):
    """The `avg/max_name=a/b` field of a profiling line as (avg, max), or None."""
    match = re.search(rf" avg/max_{name}=(\d+)/(\d+)", line)
    return (float(match.group(1)), float(match.group(2))) if match else None


def prof_value(line: str, name: str) -> float:
    """A plain ` name=value` field of a profiling line (0 when missing)."""
    match = re.search(rf" {name}=(\d+)", line)
    return float(match.group(1)) if match else 0.0


def level_motion_summary(lines):
    """Medians over the windows in which the level redrew; max = the worst window.

    draw_us is a frame's render time less its flush callback: the flush mostly sleeps until the panel's scan
    passes, so what is left is the CPU's drawing. draw_pct is that as a share of the window.
    """
    display = [l for l in lines if "display_prof:" in l and prof_value(l, "flush") > 0]
    level = [l for l in lines if "digital_level_prof:" in l and prof_value(l, "ui_try") > 0]

    def med(values):
        return statistics.median(values) if values else None

    def per_s(line, name):
        return prof_value(line, name) * 1000.0 / prof_value(line, "window")

    draw_us = [prof_pair(l, "render")[0] - prof_pair(l, "flush_cb")[0] for l in display]
    return {
        "windows": len(display),
        "flush_per_s": med([per_s(l, "flush") for l in display]),
        "flush_px_avg": med([prof_pair(l, "flush_px")[0] for l in display]),
        "flush_px_max": max([prof_pair(l, "flush_px")[1] for l in display], default=None),
        "render_avg_us": med([prof_pair(l, "render")[0] for l in display]),
        "render_max_us": max([prof_pair(l, "render")[1] for l in display], default=None),
        "flush_cb_avg_us": med([prof_pair(l, "flush_cb")[0] for l in display]),
        "draw_us": med(draw_us),
        "draw_pct": med([d * prof_value(l, "render") / prof_value(l, "window") / 10.0
                         for d, l in zip(draw_us, display)]),
        "wait_max_us": max([prof_pair(l, "wait")[1] for l in display], default=None),
        "game_per_s": med([per_s(l, "game") for l in level]),
        "ui_ok_per_s": med([per_s(l, "ui_ok") for l in level]),
        "lock_fail_per_s": med([per_s(l, "lock_fail") for l in level]),
        "update_avg_us": med([prof_pair(l, "update")[0] for l in level]),
        "update_max_us": max([prof_pair(l, "update")[1] for l in level], default=None),
    }


def scenario_level_motion(session: Session):
    """The level's drawing while the owner rocks the unit by hand. Needs DISPLAY_PROFILING_ENABLED."""
    session.command("wake")
    session.command(f"tile {HOME_TILE[0]} {HOME_TILE[1]}")
    print(f"Pick the unit up and rock it now; recording starts in {LEVEL_MOTION_START_S:.0f} s and lasts "
          f"{LEVEL_MOTION_RECORD_S:.0f} s.", flush=True)
    session.dwell(LEVEL_MOTION_START_S)
    record_index = len(session.lines)
    session.dwell(LEVEL_MOTION_RECORD_S)
    summary = level_motion_summary(session.lines[record_index:])
    print("level motion (medians over redrawing windows; max = worst window):")
    print("  " + " ".join(f"{k}={'-' if v is None else f'{v:.1f}'}" for k, v in summary.items()))
    if summary["windows"] < LEVEL_MOTION_MIN_WINDOWS:
        session.failures.append(f"only {summary['windows']} redrawing windows in {LEVEL_MOTION_RECORD_S:.0f} s")

def free_internal(session: Session) -> int:
    """Free internal RAM from a stats reading now, or -1 without one."""
    match = re.search(r"free_int=(\d+)", session.command("stats"))
    return int(match.group(1)) if match else -1


def scenario_layer_tour(session: Session):
    """Every pair of the level tile's background and foreground, LAYER_TOUR_ROUNDS times (ADR-017).

    A layer that is not chosen is freed, so free internal RAM must come back to where it started. Run it with
    --min-largest-dma 70000. The pair the unit showed is put back at the end (`layer` saves nothing).
    """
    session.command("wake")
    session.command(f"tile {HOME_TILE[0]} {HOME_TILE[1]}")
    own = re.search(r"bg=(\d+) fg=(\d+)", session.command("layer"))
    session.pump(LAYER_TOUR_DWELL_S)
    start = free_internal(session)
    for _ in range(LAYER_TOUR_ROUNDS):
        for foreground in range(LAYER_FOREGROUNDS):
            session.command(f"layer fg {foreground}")
            for background in range(LAYER_BACKGROUNDS):
                session.command(f"layer bg {background}")
                session.pump(LAYER_TOUR_DWELL_S)
                session.stats()
    if own:
        session.command(f"layer bg {own.group(1)}")
        session.command(f"layer fg {own.group(2)}")
    session.pump(LAYER_TOUR_DWELL_S)
    end = free_internal(session)
    print(f"READING free_int start={start} end={end}")
    if start < 0 or end < 0:
        session.failures.append("no free_int reading")
    elif end < start - LAYER_TOUR_MAX_LOSS_BYTES:
        session.failures.append(f"free_int {end} ended more than {LAYER_TOUR_MAX_LOSS_BYTES} below its start {start}")


# The shot timer's bring-up (ADR-036 step 4): every part of a StopWatch, its sound and its face in one run
TIMER_SNAPS = pathlib.Path(__file__).resolve().parents[2] / "logs" / "rc" / "timer"


def scenario_timer_bringup(session: Session):
    """A StopWatch's first run (ADR-036): its parts, its beep heard by its own microphone (the codec's loop: how
    late a beep reaches the microphone), a sweep (the speaker as the microphone hears it), then its face run by the
    remote control: Start, the beep, three shots, Stop. Snaps of the check and the face go to logs/rc/timer/."""
    state = session.command("state")
    for part in ("screen=yes", "audio=yes", "pmic=yes", "expander=yes"):
        if part not in state:
            session.failures.append(f"state lacks {part}")
    if "touch=cst816s" not in state:
        print("note: the touch is not read (state says which chip answered)")
    print(f"READING i2c {session.command('i2c')}")
    print(f"READING {session.command('power')}")
    session.command("check")
    session.pump(1.0)
    session.snap(TIMER_SNAPS / "check.png")

    start = len(session.lines)
    session.command("listen 8 -40")
    session.pump(1.0)
    session.command("beep 2700 300 100")
    session.pump(1.5)
    session.command("sweep 300 8000 4000 60")
    session.pump(5.5)
    lines = session.lines[start:]
    beep = next((m for line in lines if (m := re.search(r"beep t=\d+ hz=2700 .*heard=(\d) late_ms=([\d.]+) "
                                                         r"mic=(-?[\d.]+)", line))), None)
    if beep is None or beep.group(1) != "1":
        session.failures.append("the beep was not heard by the microphone")
    else:
        print(f"READING loop late_ms={beep.group(2)} mic={beep.group(3)}")
    sweep = [(int(m.group(1)), float(m.group(2))) for line in lines
             if (m := re.search(r"sweep hz=(\d+) mic=(-?[\d.]+)", line))]
    if sweep:
        loudest = max(sweep, key=lambda s: s[1])
        print(f"READING sweep points={len(sweep)} loudest_hz={loudest[0]} loudest_dbfs={loudest[1]}")
        print("READING sweep " + " ".join(f"{hz}:{db:.0f}" for hz, db in sweep[::4]))
    else:
        session.failures.append("the sweep logged nothing")

    session.command("face")
    session.pump(1.0)
    session.snap(TIMER_SNAPS / "face_ready.png")
    session.command("button blue")
    session.command("button blue")          # Ready, then Start
    session.pump(5.0)                       # the random start, 1 to 4 s, then the beep
    for _ in range(3):
        session.command("shot")
        session.pump(0.4)
    session.snap(TIMER_SNAPS / "face_running.png")
    session.command("button blue")
    session.pump(1.0)
    session.snap(TIMER_SNAPS / "face_result.png")


TIMER_CALL_TOLERANCE_MS = 30     # Time and the warnings against the stage's time: the run's own tick is 10 ms
TIMER_DRILL_TOLERANCE_MS = 2      # a shot's time against the click's: the sample clock's, and where a sound starts


def timer_run(session: Session) -> dict:
    """The timer's `run` reply as a dict, at_ms as a list of (ms, flags)."""
    reply = session.command("run") or ""
    run = dict(re.findall(r"(\w+)=(\S+)", reply))
    shots = [] if run.get("at_ms", "-") == "-" else run["at_ms"].split(",")
    run["at_ms"] = [(int(s.split("+")[0]), s.split("+")[1:]) for s in shots]
    return run


def timer_drill_string(session: Session, timer: str, clicks: int, every_ms: int, wait_s: float) -> None:
    """One drilled string: Start, the beep, the timer's own clicks as shots; each shot must be at its click's time."""
    start = len(session.lines)
    if not (session.command(f"drill {clicks} {every_ms}") or "").startswith("@ok"):
        session.failures.append(f"{timer}: the drill did not start")
        return
    session.pump(wait_s)
    if timer == "ipsc":
        session.command("button blue")      # IPSC's Stop
        session.pump(0.5)
    run = timer_run(session)
    beep = next((m for line in session.lines[start:]
                 if (m := re.search(r"beep t=\d+ hz=\d+ ms=300 heard=(\d) late_ms=([\d.]+)", line))), None)
    got = [ms for ms, _ in run["at_ms"]]
    want = [every_ms * (k + 1) for k in range(clicks)]
    errors = [g - w for g, w in zip(got, want)]
    late = beep.group(2) if beep else "?"
    print(f"READING drill {timer} string={run.get('string')} state={run.get('state')} shots={len(got)}/{clicks} "
          f"beep_heard={beep.group(1) if beep else '?'} beep_late_ms={late} errors_ms={errors}")
    if run.get("state") != "ready" or run.get("result") != "1":
        session.failures.append(f"{timer}: the string did not end with a result (state={run.get('state')})")
    if len(got) != clicks:
        session.failures.append(f"{timer}: {len(got)} shots for {clicks} clicks (the timer's own beeps are no shots)")
    lost = [m.group(1) for line in session.lines[start:] if (m := re.search(r"tm_audio: lost ms=(\d+)", line))]
    if lost:
        session.failures.append(f"{timer}: the microphone's samples lost, {' + '.join(lost)} ms")
    if any(abs(e) > TIMER_DRILL_TOLERANCE_MS for e in errors):
        session.failures.append(f"{timer}: a shot's time off its click's by more than {TIMER_DRILL_TOLERANCE_MS} ms")
    if timer == "prs":                      # Time, called when it is: the long beep against the start's
        heard = {int(m.group(2)): int(m.group(1)) for line in session.lines[start:]
                 if (m := re.search(r"beep t=(\d+) hz=\d+ ms=(\d+) heard=1", line))}
        off = heard[1200] - heard[300] - int(run["stage_ms"]) if {300, 1200} <= heard.keys() else None
        print(f"READING drill prs time_called_off_ms={off}")
        if off is None or abs(off) > TIMER_CALL_TOLERANCE_MS:
            session.failures.append(f"prs: Time called {off} ms off the stage's time")


def scenario_timer_drill(session: Session):
    """The timer's times proven on a StopWatch (ADR-036): strings whose shots are the timer's own clicks, played in
    the beep's stream at exact multiples of a split from its first sample, so a shot's time must equal its click's.
    Three IPSC strings (each random start), then one PRS stage of the stage time set (1:30 by default) through its
    warnings and Time, whose beeps must not count. About two minutes."""
    session.command("face")
    session.pump(1.0)
    session.command("timer ipsc")
    for _ in range(3):
        timer_drill_string(session, "ipsc", 5, 1000, 10.0)
    session.snap(TIMER_SNAPS / "drill_ipsc.png")
    session.command("timer prs")
    stage_s = int(timer_run(session).get("stage_ms", "90000")) / 1000
    if stage_s < 40:
        session.failures.append(f"the PRS stage is {stage_s:.0f} s: the drill needs 40 s or more (its menu)")
        return
    # Clicks up to 32 s before Time, clear of the warnings (a beep ends the drill's clicks), 3 s apart at most
    every_ms = 2900
    clicks = min(20, int((stage_s - 32) * 1000 // every_ms))
    timer_drill_string(session, "prs", clicks, every_ms, stage_s + 4.0)   # 1 to 3 s to the beep, then the stage
    session.snap(TIMER_SNAPS / "drill_prs.png")
    session.command("timer ipsc")


def timer_restart(session: Session) -> dict:
    """Restart the timer and wait for it; its run as it came back."""
    session.command("reboot")
    session.booting = True
    session.pump(3.0)
    if not session.wait_ready():
        session.failures.append("the timer did not come back from its restart")
        return {}
    session.pump(2.0)
    return timer_run(session)


def scenario_timer_hands(session: Session):
    """The timer told apart from its shooter's hands (ADR-036), on a StopWatch with a person beside it, under a minute:
    in an IPSC string, presses of Yellow (which do nothing there) and claps: the claps count, no press does; then in a
    PRS stage, each press of Yellow is one hit and nothing more. For the gun set (`gun`): on the quieter two a press is
    heard and must not count. The person checks the claps against `counted`."""
    clean = lambda line: re.sub(r"\x1b\[[0-9;]*m", "", line)
    presses = lambda start: [int(m.group(1)) for line in session.lines[start:]
                             if (m := re.search(r"press yellow at=(\d+)", clean(line)))]
    session.command("face")
    timer_before = timer_run(session).get("timer", "ipsc")
    session.command("timer ipsc")
    start = len(session.lines)
    session.command("button blue")
    session.command("button blue")
    print("HANDS 1: 10 presses of YELLOW, then 5 loud claps", flush=True)
    session.pump(27.0)
    session.command("button blue")
    session.pump(0.5)
    counted = len(timer_run(session)["at_ms"])
    pressed = presses(start)
    sounds = [(int(m.group(1)), float(m.group(2))) for line in session.lines[start:]
              if (m := re.search(r"sound t=\d+ at=(\d+) peak=(-?[\d.]+)", clean(line)))]
    at_press = [s for s in sounds if any(-30 <= s[0] - p <= 300 for p in pressed)]
    print(f"READING hands_string presses={len(pressed)} counted={counted} sounds_dbfs={[p for _, p in sounds]} "
          f"at_a_press={at_press}")
    if len(pressed) < 5:
        session.failures.append(f"too few presses seen ({len(pressed)})")
    if counted != len(sounds) - len(at_press):
        session.failures.append(f"{counted} shots for {len(sounds)} sounds, {len(at_press)} of them presses")
    if counted == 0:
        session.failures.append("no clap counted")

    session.command("timer prs")
    start = len(session.lines)              # before the start: a quick hand presses as soon as it beeps
    session.command("button blue")
    session.command("button blue")
    print("HANDS 2: after the beep, 5 presses of YELLOW, then hands off", flush=True)
    session.pump(14.0)
    session.command("button blue hold")
    session.pump(1.0)
    flags = [f for _, f in timer_run(session)["at_ms"]]
    pressed = presses(start)
    print(f"READING hands_hits presses={len(pressed)} shots={len(flags)} hits={sum('hit' in f for f in flags)}")
    if not pressed:
        session.failures.append("no press of Yellow in the stage")
    elif len(flags) != len(pressed) or not all("hit" in f for f in flags):
        session.failures.append(f"{len(pressed)} presses of Hit gave {len(flags)} shots: each is one hit, nothing more")
    session.command(f"timer {timer_before}")


def scenario_timer_keep(session: Session):
    """What the timer keeps across a restart (ADR-036, board 36.8), over Wi-Fi so the session survives it: a drilled
    string's result comes back as it was, said kept; a string cut short by a restart comes back as far as it was
    heard, said so; the next Start clears it. About a minute."""
    session.command("face")
    session.pump(1.0)
    session.command("timer ipsc")
    timer_drill_string(session, "ipsc", 5, 1000, 10.0)
    before = timer_run(session)
    after = timer_restart(session)
    print(f"READING keep ended string={after.get('string')} kept={after.get('kept')} "
          f"cut_short={after.get('cut_short')} at_ms={[ms for ms, _ in after.get('at_ms', [])]}")
    if (after.get("state") != "ready" or after.get("kept") != "1" or after.get("cut_short") != "0"
            or after.get("at_ms") != before["at_ms"] or after.get("string") != before.get("string")):
        session.failures.append("an ended string did not come back as it was, said kept")
    session.snap(TIMER_SNAPS / "kept.png")

    session.command("drill 8 1000")
    session.pump(7.5)                       # the beep 1 to 4 s after Start, then some of the clicks
    heard = timer_run(session)
    after = timer_restart(session)
    got = [ms for ms, _ in after.get("at_ms", [])]
    print(f"READING keep cut string={after.get('string')} kept={after.get('kept')} cut_short={after.get('cut_short')} "
          f"shots={len(got)} (heard before the restart: {heard.get('shots')}) at_ms={got}")
    if after.get("state") != "ready" or after.get("kept") != "1" or after.get("cut_short") != "1" or not got:
        session.failures.append("a string cut short did not come back as far as heard")
    elif any(abs(ms - 1000 * (k + 1)) > TIMER_DRILL_TOLERANCE_MS for k, ms in enumerate(got)):
        session.failures.append("a kept shot's time changed")
    elif len(got) < int(heard.get("shots", "0")):
        session.failures.append("shots heard before the restart were lost")
    session.snap(TIMER_SNAPS / "kept_cut.png")

    timer_drill_string(session, "ipsc", 3, 1000, 8.0)
    again = timer_run(session)
    if again.get("kept") != "0":
        session.failures.append("the next string was still said kept")


# Profile (ADR-022): the same measurements before and after a dependency update
PROFILE_LAYERS = ((0, 0), (1, 0), (2, 0), (0, 2), (0, 1))    # (background, foreground): Level, Block and Chevrons
                                                             # with Match; Level with Dope; Level with Off
PROFILE_SETTLE_S = 3.0       # after a layer change, before the windows that count
PROFILE_LAYER_S = 12.0       # display_prof windows counted per pair
PROFILE_STREAM_S = 8.0       # Bluetooth up for Stream before its reading
PROFILE_WAKES = 6
PROFILE_IDLE_S = 10


def ask_loader(session: Session, timeout_s: float) -> str:
    """The loader's `state`, waited for while the Tab5 restarts into it; "" when it does not come."""
    deadline = time.monotonic() + timeout_s
    while time.monotonic() < deadline:
        try:
            reply = session._exchange("state", 1.0) or ""
        except serial.SerialException:          # the port gone for a moment as the chip restarts
            session.port.close()
            time.sleep(0.5)
            try:
                session._open_serial()
            except serial.SerialException:
                pass
            continue
        if reply.startswith("@ok loader "):
            return reply
    return ""


def put_file(session: Session, name: str, data: bytes) -> str:
    """The file onto the Tab5's card through the loader, piece by piece, each answered before the next: its reply."""
    session.pump(0)
    session.replies.clear()
    seen = len(session.lines)
    session._write_log(">", f"put {len(data)} {name}")
    session.port.write(f"put {len(data)} {name}\n".encode("ascii"))
    sent, piece, told = 0, 0, 0
    quiet = time.monotonic() + LOADER_QUIET_S
    while time.monotonic() < quiet:
        session.pump(0)
        for line in session.lines[seen:]:
            if line.startswith("@put "):
                quiet = time.monotonic() + LOADER_QUIET_S
                piece = piece or int(line.split()[2])
                session.port.write(data[sent:sent + piece])
                sent = min(sent + piece, len(data))
        seen = len(session.lines)
        if session.replies:
            return session.replies.pop(0)
        if sent * 4 // len(data) > told:
            told = sent * 4 // len(data)
            print(f"  to the card: {told * 25}%")
        time.sleep(0.0005)
    return ""


def app_name(data: bytes) -> str:
    """The name its build gave an application in a firmware file (esp_app_desc_t's project_name); "" when it has none."""
    at = data.find(struct.pack("<I", 0xABCD5432))
    return data[at + 48:at + 80].split(b"\0")[0].decode("ascii", "replace") if at >= 0 else ""


class NotLoaded(Exception):
    """Why an application was not loaded, for the verdict."""


def app_file(what: str, called: str = None) -> tuple:
    """An application to load: the name of one on the Tab5's card, with None; or, of a firmware file on this PC, the name
    it gets there and its bytes. The Tab5's list shows a file's name: `called`, else the file's own, or its build's where
    idf.py merge-bin has named the file as it names them all."""
    path = pathlib.Path(what)
    if not path.is_file():
        if path.suffix.lower() == ".bin" or path.parent != pathlib.Path("."):
            raise NotLoaded(f"no file {what} on this PC")
        return what, None
    data = path.read_bytes()
    if b"\xaa\x50" not in (data[0x8000:0x8002], data[0x6000:0x6002]):      # no partition table
        raise NotLoaded(f"{path.name} is not a whole firmware file: `idf.py merge-bin` in its project makes one, "
                        "build/merged-binary.bin")
    return (called or (app_name(data) if path.stem == "merged-binary" else "") or path.stem) + ".bin", data


class LoaderWeb:
    """The Tab5 on the network: its loader's web interface (devices/station/loader/main/web_guide.md), and the way there
    from the application that runs."""

    def __init__(self, host: str):
        try:
            self.address = socket.gethostbyname(host)       # the same for each application: the Tab5's own
        except OSError:
            raise NotLoaded(f"no {host} on the network: is the Tab5 on, and on Wi-Fi?") from None

    def ask(self, method: str, path: str, body: bytes = None, timeout_s: float = 10.0) -> tuple:
        """(status, the reply's JSON or its text); (0, "") when nothing answers."""
        connection = http.client.HTTPConnection(self.address, 80, timeout=timeout_s)
        try:
            connection.request(method, path, body=body)
            reply = connection.getresponse()
            status, text = reply.status, reply.read().decode("utf-8", "replace")
        except (OSError, http.client.HTTPException):
            return 0, ""
        finally:
            connection.close()
        try:
            return status, json.loads(text)
        except ValueError:
            return status, text

    def loader_there(self) -> bool:
        reply = self.ask("GET", "/state", timeout_s=3.0)[1]
        return isinstance(reply, dict) and "loader" in reply

    def reach(self) -> None:
        """The loader's list opened, from the station, from XiaomanHID, or there already."""
        if self.loader_there():
            return
        for path in ("/api/v1/applications", "/applications"):      # the station's, XiaomanHID's
            status, reply = self.ask("POST", path)
            if status == 200:
                break
            if status in (403, 409):
                raise NotLoaded(f"the station says no: {reply['error']['message']}")
        else:
            raise NotLoaded("the application that runs has no way to the list over the network. On its screen open the list "
                            "of applications; or switch the Tab5 off, and on with a finger on the screen. Then run this again"
                            if status else "nothing answers there: is the Tab5 on?")
        deadline = time.monotonic() + LOADER_NET_S
        while not self.loader_there():
            if time.monotonic() > deadline:
                raise NotLoaded("the loader did not come up on the network. One from before it had Wi-Fi needs its USB port: "
                                "--port COM<n>")
            time.sleep(0.5)

    def started(self) -> str:
        """What answers in the loader's place, and its version; "" for nothing yet."""
        for path, name, key in (("/api/v1/station", "Planning station", "version"), ("/status", "XiaomanHID", "firmware")):
            status, reply = self.ask("GET", path, timeout_s=3.0)
            if status == 200 and isinstance(reply, dict) and key in reply:
                return f"{name} {reply[key]}"
            if status == 403:                               # the station's word, whatever it is asked
                return "Planning station, agents switched off on it"
        return ""


def load_app_net(host: str, what: str, called: str = None) -> None:
    """As load_app, over Wi-Fi."""
    name, data = app_file(what, called)
    web = LoaderWeb(host)
    print("reaching the loader")
    web.reach()
    title = name.removesuffix(".bin")
    if data is not None:
        print(f"> {len(data)} bytes to the card as {name}")
        started = time.monotonic()
        status, reply = web.ask("PUT", f"/apps/{urllib.parse.quote(name)}?sha256={hashlib.sha256(data).hexdigest()}", data, 60.0)
        if status != 201:
            raise NotLoaded(f"not on the card: {reply['error'] if status else 'the loader stopped answering'}")
        print(f"  on the card in {time.monotonic() - started:.1f} s, {reply['project']} {reply['version']}")
    status, reply = web.ask("POST", f"/load?app={urllib.parse.quote(title)}")
    now = web.ask("GET", "/apps")[1] if status == 409 or status == 404 else None
    if now and now["in_use"] and (data is None and now["in_use"]["name"] == title or data is not None and status == 404):
        print("  this very build is in use already: started")       # the list has it once, as the one in use
        status, reply = web.ask("POST", "/start")
    if status not in (200, 202):
        raise NotLoaded(f"{reply['error'] if status else 'the loader stopped answering'}")
    print(f"> load {title}")
    kept = reply.get("kept", title)
    deadline = time.monotonic() + LOADER_LOAD_S
    told = ""
    while status in (200, 202) and "loading" in reply or status == 200 and "doing" in reply:
        time.sleep(0.5)
        status, reply = web.ask("GET", "/state", timeout_s=3.0)
        if status != 200 or "doing" not in reply:
            break                                                   # the loader has gone: the application starts
        if reply.get("last"):
            raise NotLoaded(reply["last"])
        step = f"{reply['doing']} {reply.get('percent', 0) // 25 * 25}%"
        if step != told:
            told = step
            print(f"  {step}")
        if time.monotonic() > deadline:
            raise NotLoaded(f"not loaded within {LOADER_LOAD_S:.0f} s")
    deadline = time.monotonic() + LOADER_NET_S
    running = ""
    while not running and time.monotonic() < deadline:
        time.sleep(1.0)
        running = web.started()
    print(f"started: {running}" if running else "started: it does not answer on the network")
    if kept != title:
        print(f"the one before is kept on the card, with its settings. To bring it back: "
              f'rc_run.py load "{kept}" --host {host}')


def load_app(session: Session, what: str, called: str = None) -> None:
    """An application onto the Tab5, through its loader (ADR-035, step 9): a firmware file of this PC put on the card
    first, or one there by its name (app_file); then loaded and started."""
    name, data = app_file(what, called)
    print("reaching the loader")
    if not session.wait_ready(LOADER_READY_S):
        session.failures[:] = ["the Tab5 does not answer on this port. If another application runs on it, open the "
                               "list of applications from there; or switch the Tab5 off, and on with a finger on the "
                               "screen. Then run this again"]
        return
    session.booting = True                      # its restarts are ours from here
    if session.ready.startswith("@ok station "):
        if not session.command("loader").startswith("@ok"):
            session.failures[:] = ["this station's firmware is from before its `loader` command. On its screen: "
                                   "Settings, Applications, Open the list. Then run this again"]
            return
    elif not session.ready.startswith("@ok loader "):
        session.failures.append("this is no Tab5: only it has the loader")
        return
    if not ask_loader(session, LOADER_READY_S):
        session.failures.append("the loader did not come up")
        return
    if data is not None:
        sha = hashlib.sha256(data).hexdigest()
        there = session._exchange(f"sum {name}", LOADER_CARD_S) or ""
        if there.endswith(sha):
            print(f"  {name}: on the card already")
        else:
            print(f"> put {len(data)} {name}   (about {len(data) // LOADER_PUT_BYTES_S + 1} s)")
            reply = put_file(session, name, data)
            print(f"  {reply or '(no reply)'}")
            if not reply.startswith("@ok put") or sha not in reply:
                session.failures.append(f"not on the card: {reply or 'the loader stopped answering'}")
                return
    in_use = re.search(r" use=(.*?)/", session._exchange("apps", LOADER_CARD_S) or "")
    before = in_use.group(1) if in_use else "-"
    seen = len(session.lines)
    reply = session._exchange(f"load {name}", LOADER_CARD_S) or ""
    print(f"> load {name}\n  {reply or '(no reply)'}")
    if " is in use already" in reply:
        reply, before = session.command("boot"), "-"
    if not reply.startswith("@ok"):
        session.failures.append(f"not loaded: {reply or 'no reply'}")
        return
    deadline = time.monotonic() + LOADER_LOAD_S
    told = ""
    while not any("loader: to the app" in line or "app_init: Project name" in line for line in session.lines[seen:]):
        state = session._exchange("state", 1.0) or ""
        load = state.partition(" load=")[2]
        if load.startswith("failed"):
            session.failures.append(f"not loaded, {load}")
            return
        doing, _, percent = load.partition(" ")
        step = f"{doing} {int(percent.rstrip('%')) // 25 * 25}%" if percent else ""
        if step and step != told:
            told = step
            print(f"  {step}")
        if time.monotonic() > deadline:
            session.failures.append(f"not loaded within {LOADER_LOAD_S:.0f} s: {state or 'no answer'}")
            return
        session.pump(0.5)
    deadline = time.monotonic() + LOADER_START_S
    words = {}
    while time.monotonic() < deadline and len(words) < 2:
        session.pump(0.2)
        for line in session.lines[seen:]:
            for key in ("Project name:", "App version:"):
                if key in line:
                    words[key] = re.sub(r"\x1b\[[0-9;]*m", "", line.split(key)[1]).strip()
    for line in session.lines[seen:]:
        saved = re.search(r"/apps/(.*)\.bin: saved 0,", line)      # under another name, where its own was taken
        before = saved.group(1) if saved else before
    if len(words) == 2:
        print(f"started: {words['Project name:']} {words['App version:']}")
    else:
        print("started: it does not say its name on this port")
    if before != "-":
        first = ("" if words.get("Project name:") == "OWMCStation" else      # the station opens the list by itself
                 "open the list of applications (from the one running now, or switch the Tab5 on with a finger on the "
                 "screen), then: ")
        print(f"the one before is kept on the card, with its settings. To bring it back, {first}"
              f'rc_run.py load "{before}" --port {session.port_name}')


def stats_numbers(reply: str) -> dict:
    """free_int, largest_dma and min_int of a stats reply (missing ones left out)."""
    return {key: int(value) for key, value in re.findall(r"\b(free_int|largest_dma|min_int)=(\d+)", reply)}


def cpu_report(lines) -> dict:
    """The last `top` report in lines as {task: percent}; tasks of one name (swdraw) are added up."""
    report = {}
    for line in lines:
        if "cpu_rpt: begin" in line:
            report = {}
        match = re.search(r"cpu_rpt: (\S+(?: Svc)?) ([\d.]+)%", line)
        if match:
            report[match.group(1)] = report.get(match.group(1), 0.0) + float(match.group(2))
    return report


def sleep_numbers(reply: str) -> dict:
    """The counters of a `sleep` reply that add up since boot: idle on battery and asleep, in seconds."""
    return {key: float(value) for key, value in re.findall(r"\b(idle_battery_s|slept_s)=([\d.]+)", reply)}


def scenario_profile(session: Session):
    """Speed, memory, wake and sleep on the level tile, printed as one PROFILE line (ADR-022).

    Needs DISPLAY_PROFILING_ENABLED, WAKE_PROFILING_ENABLED and run-time stats in the build. Run it over Wi-Fi
    (--host): the timed idles stop the USB console on a unit that light-sleeps. Under 5 minutes.
    """
    result = {}
    session.command("wake")
    session.command(f"tile {HOME_TILE[0]} {HOME_TILE[1]}")
    own = re.search(r"bg=(\d+) fg=(\d+)", session.command("layer"))
    session.pump(PROFILE_SETTLE_S)
    result["mem"] = stats_numbers(session.command("stats"))

    for background, foreground in PROFILE_LAYERS:
        session.command(f"layer bg {background}")
        session.command(f"layer fg {foreground}")
        session.pump(PROFILE_SETTLE_S)
        start_index = len(session.lines)
        session.pump(PROFILE_LAYER_S)
        summary = level_motion_summary(session.lines[start_index:])
        result[f"bg{background}_fg{foreground}"] = {key: summary[key] for key in (
            "windows", "flush_per_s", "render_avg_us", "flush_cb_avg_us", "draw_us", "game_per_s")}

    session.command("layer bg 0")
    session.command("layer fg 0")
    session.pump(PROFILE_SETTLE_S)
    start_index = len(session.lines)
    session.command("top 3000")
    session.pump(2.0)
    cpu = cpu_report(session.lines[start_index:])
    result["cpu"] = {task: cpu.get(task) for task in ("taskLVGL", "swdraw", "IDLE0", "IDLE1", "sensor_poller", "wifi")}

    # Stream holds Bluetooth up; the Kestrel mode is set in memory only, and the reboot below puts the saved one back
    session.command("kestrel mode 1")
    session.command("layer fg 3")
    session.pump(PROFILE_STREAM_S)
    result["mem_stream"] = stats_numbers(session.command("stats"))
    session.command("layer fg 0")
    session.pump(PROFILE_STREAM_S)
    result["mem_after_stream"] = stats_numbers(session.command("stats"))

    if own:
        session.command(f"layer bg {own.group(1)}")
        session.command(f"layer fg {own.group(2)}")
    before = sleep_numbers(session.command("sleep"))
    start_index = len(session.lines)
    for _ in range(PROFILE_WAKES):
        if session.is_net:
            session.idle_over_net(PROFILE_IDLE_S)
        else:
            session.command("idle")
            session.dwell(PROFILE_IDLE_S)
            session.command("wake")
        session.pump(WAKE_PROFILE_AFTER_WAKE_S)
    count, medians = wake_profile_summary(session.lines[start_index:])
    result["wake"] = dict(medians, wakes=count)
    after = sleep_numbers(session.command("sleep"))
    idle_s = after.get("idle_battery_s", 0.0) - before.get("idle_battery_s", 0.0)
    slept_s = after.get("slept_s", 0.0) - before.get("slept_s", 0.0)
    result["sleep"] = {"idle_s": round(idle_s, 1), "slept_s": round(slept_s, 1),
                       "share": round(100.0 * slept_s / idle_s, 1) if idle_s > 0 else None}

    print("PROFILE " + json.dumps(result, sort_keys=True))


SCENARIOS = {
    "timer_bringup": scenario_timer_bringup,
    "timer_drill": scenario_timer_drill,
    "timer_keep": scenario_timer_keep,
    "timer_hands": scenario_timer_hands,
    "profile": scenario_profile,
    "layer_tour": scenario_layer_tour,
    "state_change": scenario_state_change,
    "rotation_sweep": scenario_rotation_sweep,
    "watch": scenario_watch,
    "watchdog": scenario_watchdog,
    "wake_profile": scenario_wake_profile,
    "idle_cycles": scenario_idle_cycles,
    "level_motion": scenario_level_motion,
}


def parse_args(argv):
    """Parse the command line.

    Args:
        argv: Arguments without the program name.

    Returns:
        The parsed argparse namespace.
    """
    # Options go after the action: rc_run.py scenario state_change --min-lvgl-stack 2048
    options = argparse.ArgumentParser(add_help=False)
    options.add_argument("--port", default=DEFAULT_PORT, help="serial port (default COM11)")
    options.add_argument("--host", default=None,
                         help="the unit's address or mDNS name: the remote control over Wi-Fi instead of --port")
    options.add_argument("--min-lvgl-stack", type=int, default=None,
                         help="fail when taskLVGL's lowest free stack (B) is below this")
    options.add_argument("--min-largest-dma", type=int, default=None,
                         help="fail when the lowest largest DMA-capable block (B) is below this")
    options.add_argument("--watch-s", type=float, default=600.0,
                         help="watch scenario: seconds to keep checking after state_change")
    options.add_argument("--log-dir", type=pathlib.Path, default=DEFAULT_LOG_DIR,
                         help="directory for session logs (default logs/rc)")

    parser = argparse.ArgumentParser(description="Serial remote control runner")
    commands = parser.add_subparsers(dest="action", required=True)
    send_parser = commands.add_parser("send", parents=[options],
                                      help="send one command line and print the reply")
    send_parser.add_argument("line", help='command line, e.g. "tile 4 1"')
    scenario_parser = commands.add_parser("scenario", parents=[options], help="run a named scenario")
    scenario_parser.add_argument("name", choices=sorted(SCENARIOS))
    load_parser = commands.add_parser("load", parents=[options],
                                      help="an application onto the Tab5, over its USB port or Wi-Fi: onto its card, into "
                                           "its flash, and started")
    load_parser.add_argument("app", help="a whole firmware file (idf.py merge-bin makes one), or the name of an "
                                         "application on the card already")
    load_parser.add_argument("--name", help="what the Tab5's list calls it (default: the file's name)")
    commands.add_parser("find", help="list the units announcing the remote control over Wi-Fi")

    return parser.parse_args(argv)


def check_no_restart(session: Session, run_s: float):
    """Fail the run when the unit started again during it: its uptime is shorter than the run.

    Args:
        session: The scenario's session, still open.
        run_s: Seconds since the scenario began.
    """
    reply = session.command("lastreset")
    match = re.search(r"uptime_s=(\d+)", reply)
    if match is None:
        print(f"note: no uptime from lastreset ({reply.strip()}); a restart during the run is not checked")
        return
    uptime_s = int(match.group(1))
    if uptime_s + 1 < run_s:
        detail = reply.strip().replace("@ok lastreset ", "")
        session.failures.append(f"the unit restarted during the run, {uptime_s} s ago of {run_s:.0f} ({detail})")


def main(argv) -> int:
    """Run one send or scenario session and return the process exit code (0 PASS, 1 FAIL)."""
    args = parse_args(argv)
    if args.action == "find":
        units = find_units()
        for name, addresses in units:
            print(f"{name}  {addresses}")
        print(f"{len(units)} unit(s)")
        return 0 if units else 1

    if args.action == "load" and args.host:
        try:
            load_app_net(args.host, args.app, args.name)
        except NotLoaded as why:
            print(f"VERDICT FAIL {why}")
            return 1
        print("VERDICT PASS")
        return 0

    label = args.name if args.action == "scenario" else args.action
    stamp = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
    session = Session(args.port, args.log_dir / f"rc_{label}_{stamp}.log", host=args.host)
    session.watch_s = args.watch_s
    try:
        if args.action == "load":
            try:
                load_app(session, args.app, args.name)
            except NotLoaded as why:
                session.failures.append(str(why))
        elif session.wait_ready():
            if args.action == "send":
                if args.line == "stats":
                    session.stats()
                elif args.line == "snap":
                    session.snap(DEFAULT_SNAP_DIR / f"snap_{stamp}.png")
                else:
                    session.command(args.line)
            else:
                started = time.monotonic()
                learn_tiles(session)
                SCENARIOS[args.name](session)
                session.pump(FINAL_PUMP_S)  # a crash right after the last command still counts
                if args.name not in RESTARTING_SCENARIOS:
                    check_no_restart(session, time.monotonic() - started)
        passed = session.verdict(args.min_lvgl_stack, args.min_largest_dma)
    finally:
        session.close()

    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

"""The planning station's interface for an AI agent, served on a PC (ADR-035 step 4b, agent.md).

    venv/Scripts/python.exe tools/station_api/station_api.py --card DIR [--port 8080]

A stand-in for the station over Wi-Fi, to rehearse the interface before it is built into the Tab5. It serves the
guide and the match file's format from the files the firmware compiles in, keeps match files and the record beside
them in a folder laid out as the station's card (so tools/sim draws what an agent put there), and has no resolver,
as a CI build has none. The station's reading of a match is the firmware's own code (devices/station/main/services/
st_reading.c), run through the PC build of the station (tools/sim, built by `tools/sim/sim.py --snap match`).

Every path is in PATHS: the index, the schema's usage and the router are made from it, so none can name a path the
others lack. What the station keeps of its own (the match in use, its events) is in DIR's sibling DIR.state.json,
as the Tab5 keeps it in its own flash, not on the card.
"""
import argparse
import datetime
import json
import pathlib
import re
import shutil
import subprocess
import tempfile
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlsplit

ROOT = pathlib.Path(__file__).resolve().parents[2]
ADR = ROOT / "docs" / "developments_plans" / "ADR-035-planning_station"
GUIDE = ADR / "agent_guide.md"
SCHEMA = ADR / "match.schema.json"
SIM = ROOT / "build_sim" / "station_sim.exe"
WORLD = ROOT / "tools" / "sim" / "world.json"
STATION_NAME = "owmc-station-1234567"
NAME_RULE = re.compile(r"^\d{4}(-\d{2}){0,2}_[a-z0-9-]+$")
REASONS = {"damaged": "Target damaged", "time": "Shortened for time", "match_director": "Match director's call",
           "other": "Other"}
STATES = {"needs_targets": "Targets?", "needs_ranges": "Ranges?", "drops_ready": "Drops ready", "ready": "Ready",
          "on_rifle": "On the rifle", "send_again": "Send again", "sent": "Sent", "cant_plan": "Can't plan",
          "check_range": "Check range", "beyond_reach": "Beyond reach",
          "as_printed": "no holds worked out (no resolver or no rifle): the stage as printed"}

# ---- every path: the index, the schema's usage and the router ------------------------------------------------------

ADDED_FIELDS = {
    "targets": "{ID: {range: {m} or {yd}, as in the match file, from, bearing_deg, inclination_deg}}: what the shooter learnt about a "
               "target; `from` says who or what gave the range (\"lasered by a squad mate\"). A target aimed on the "
               "station carries `aimed: true`; write it back as read",
    "places": "{ID: words}: the place the shooter chose, where the matchbook leaves the choice",
    "change": "null, or a change made at the match (35.7): {pulled: [target ids], shots: [{target, rounds}] the whole "
              "shot order as changed (rounds where known; leave shots out to keep the printed order), why: damaged | "
              "time | match_director | other, note: words}",
    "how_to_shoot": "null, or the shooter's plan (35.10): {way: each | once | hold, steps: [\"dial\" or \"hold\" for "
                    "each shot of the order]}; `way` alone sets the steps (each: dial every shot; once: dial the "
                    "first, hold the rest; hold: hold every shot)",
}
PATHS = [
    # (path, methods, one line, usage: {method: {"body"/"query"/"example"}})
    ("/api/v1/agent", ["GET"], "The guide, Markdown: read it first", {}),
    ("/api/v1/agent/hello", ["POST"], "Say who you are: the station's screen shows it, and its events name you",
     {"POST": {"body": {"name": "your name, at most 32 characters"}, "example": {"name": "Claude"}}}),
    ("/api/v1", ["GET"], "This index", {}),
    ("/api/v1/schema", ["GET"], "Each path's fields and the match file's format; ?path=<a path here> for one",
     {"GET": {"query": {"path": "one path from the index, as written there"}}}),
    ("/api/v1/station", ["GET"], "Who and how the station is: version, resolver, card, clock, match in use", {}),
    ("/api/v1/matches", ["GET"], "The match files on the card, by name (so by the date it starts with), the latest "
                                 "first", {}),
    ("/api/v1/matches/removed", ["GET"], "Match files removed or replaced by a corrected edition, with when and why",
     {}),
    ("/api/v1/matches/removed/FILE/restore", ["POST"],
     "Put a removed match file back under its name; one there now goes to removed in turn", {"POST": {"body": {}}}),
    ("/api/v1/matches/NAME", ["GET", "PUT", "DELETE"],
     "A match file: GET as it came; PUT stores it (the same NAME again is a corrected edition), the reply is the "
     "station's reading; DELETE moves it and its record to removed",
     {"PUT": {"body": "the match file, JSON: its format is `match_file` in GET /api/v1/schema?path=/api/v1/matches/NAME",
              "name": "NAME is the match's date (or its month or year, as much as is printed), then a short name in "
                      "lower case, digits and -: 2027-03-06_prs-rimfire-2; at most 64 characters"}}),
    ("/api/v1/matches/NAME/use", ["POST"], "Make it the match the station shows", {"POST": {"body": {}}}),
    ("/api/v1/matches/NAME/stages", ["GET"], "The station's reading of the match, each stage's state as it is now", {}),
    ("/api/v1/matches/NAME/stages/ID", ["GET"], "One stage: printed, added, worked_out, record", {}),
    ("/api/v1/matches/NAME/stages/ID/added", ["PUT"],
     "What the shooter added to the stage, whole: write back what you read, changed; the reply has `before`",
     {"PUT": {"body": ADDED_FIELDS,
              "example": {"targets": {"T1": {"range": {"m": 412}, "from": "lasered by a squad mate"}}, "places": {},
                          "change": None, "how_to_shoot": None}}}),
    ("/api/v1/matches/NAME/stages/ID/change", ["POST"],
     "After a corrected edition: keep or drop a change made at the match (the reply's record.to_decide)",
     {"POST": {"body": {"keep": "true to keep the change made at the match, false to drop it"},
               "example": {"keep": True}}}),
    ("/api/v1/matches/NAME/pictures/FILE", ["GET", "PUT"],
     "A stage's drawing from the matchbook: JPEG or PNG, at most 1 MB, named in the stage's `pictures`",
     {"PUT": {"body": "the picture's bytes"}}),
    ("/api/v1/weather", ["GET"], "The days of weather kept", {}),
    ("/api/v1/weather/DATE", ["GET"], "A day's readings, as the card's CSV", {}),
    ("/api/v1/events", ["GET"], "What happened, numbered, with who did it",
     {"GET": {"query": {"after": "the seq you last read: only newer events",
                        "wait": "seconds, at most 30: hold the reply until there is one"}}}),
    ("/api/v1/log/DATE", ["GET"], "The station's own log for a day, as on the card", {}),
]
WORDS = {"NAME": r"(?P<name>[^/]+)", "ID": r"(?P<id>[^/]+)", "FILE": r"(?P<file>[^/]+)", "DATE": r"(?P<date>[^/]+)"}
ROUTES = [(re.compile("^" + "/".join(WORDS.get(p, re.escape(p)) for p in path.split("/")) + "$"), path, methods)
          for path, methods, _, _ in PATHS]


def route(path):
    """The table's path for a request's path, and its values; the fixed word wins over a value (removed)."""
    found = [(len(re.findall(r"\(\?P", r.pattern)), tpl, methods, m.groupdict())
             for r, tpl, methods in ROUTES if (m := r.match(path))]
    if not found:
        return None
    return min(found, key=lambda f: f[0])[1:]


# ---- the station's state -------------------------------------------------------------------------------------------

class Station:
    def __init__(self, card, world, sim):
        self.card = pathlib.Path(card).resolve()
        self.matches = self.card / "matches"
        self.removed = self.matches / "removed"
        self.matches.mkdir(parents=True, exist_ok=True)
        self.world, self.sim = world, sim
        self.state_file = self.card.parent / (self.card.name + ".state.json")
        self.state = json.loads(self.state_file.read_text()) if self.state_file.exists() else {"boot": 0}
        self.state["boot"] += 1
        self.state.setdefault("in_use", None)
        self.save_state()
        self.events, self.seq, self.agent = [], 0, None
        self.lock = threading.Condition()
        # the card's root carries the guide and the format, as the station writes them when they differ
        for src, dst in ((GUIDE, "agent.md"), (SCHEMA, "match.schema.json")):
            if not (self.card / dst).exists() or (self.card / dst).read_bytes() != src.read_bytes():
                shutil.copyfile(src, self.card / dst)

    def save_state(self):
        self.state_file.write_text(json.dumps(self.state, indent=1))

    def event(self, kind, by="api", **more):
        with self.lock:
            self.seq += 1
            e = {"seq": self.seq, "at": now_iso(), "kind": kind, "by": by}
            if by == "api" and self.agent:
                e["agent"] = self.agent
            e.update(more)
            self.events = (self.events + [e])[-64:]
            self.lock.notify_all()

    # -- the firmware's reading, through the PC build
    def run_sim(self, *args):
        out = subprocess.run([str(self.sim), "--card", str(self.card), "--world", str(self.world), "--no-resolver",
                              *args], capture_output=True, text=True, encoding="utf-8")
        if out.returncode != 0 or not out.stdout.strip():
            raise RuntimeError(f"station_sim {' '.join(args)}: {out.returncode} {out.stderr.strip()}")
        return json.loads(out.stdout)

    def reading(self, name):
        return self.run_sim("--read", name)

    def check(self, body):
        with tempfile.NamedTemporaryFile("wb", suffix=".json", delete=False) as f:
            f.write(body)
        try:
            return self.run_sim("--check", f.name)
        finally:
            pathlib.Path(f.name).unlink()

    # -- the card
    def folder(self, name):
        return self.matches / name

    def file(self, name):
        return self.folder(name) / "match.json"

    def plan(self, name):
        p = self.folder(name) / "plan.json"
        return json.loads(p.read_text(encoding="utf-8")) if p.exists() else {}

    def save_plan(self, name, plan):
        p = self.folder(name) / "plan.json"
        tmp = p.with_suffix(".tmp")
        tmp.write_text(json.dumps(plan, indent=1), encoding="utf-8")
        tmp.replace(p)                                  # whole or not at all, as the station writes

    def put_aside(self, name, why, files):
        """Move a match's files to removed/<name>.<when>/, with when and why."""
        stamp = datetime.datetime.now().strftime("%Y-%m-%d_%H%M%S")
        dest = self.removed / f"{name}.{stamp}"
        n = 1
        while dest.exists():
            n += 1
            dest = self.removed / f"{name}.{stamp}-{n}"
        dest.mkdir(parents=True)
        for f in files:
            shutil.move(str(f), str(dest / f.name))
        (dest / "removed.json").write_text(json.dumps({"name": name, "when": now_iso(), "why": why}, indent=1))
        return dest


def now_iso():
    return datetime.datetime.now().strftime("%Y-%m-%dT%H:%M")


def error(status, code, message, see="/api/v1", **more):
    return status, {"error": {"code": code, "message": message, **more, "see": see}}


# ---- the requests --------------------------------------------------------------------------------------------------

def usage(tpl, method):
    path = next(p for p in PATHS if p[0] == tpl)
    u = {"path": tpl, "methods": path[1], "what": path[2]}
    for m in path[1]:
        if m in path[3]:
            u[m] = path[3][m]
    return u


def schema(st, q):
    paths = {p: {"methods": m, "what": w, **u} for p, m, w, u in PATHS}
    full = {"paths": paths, "match_file": json.loads(SCHEMA.read_text(encoding="utf-8")),
            "stage": {"printed": "the stage as the match file has it, only read",
                      "added": ADDED_FIELDS,
                      "worked_out": "the station's, now: each target's range in use and where it came from "
                                    "(printed or added); with the resolver, its row on the rifle's card and holds; "
                                    "wind_now, the wind the station uses now (not a record of the match)",
                      "record": "what happened, never changed: sent [{at, wind}], on_rifle, changed_at_match"},
            "states": STATES}
    if "path" in q:
        p = q["path"]
        if p not in paths:
            return error(400, "unknown_path", f"no path {p} in the index", choices=list(paths))
        part = {"path": p, **paths[p]}
        if p == "/api/v1/matches/NAME":
            part["match_file"] = full["match_file"]
        if p.startswith("/api/v1/matches/NAME/stages"):
            part["stage"] = full["stage"]
            part["states"] = STATES
        return 200, part
    # every byte served costs the reader: the parts, each with where to read it whole
    del full
    return 200, {"parts": [{"path": p, "what": w, "read": f"/api/v1/schema?path={p}"} for p, _, w, _ in PATHS],
                 "match_file": {"what": "the match file's format: what PUT /api/v1/matches/NAME takes",
                                "read": "/api/v1/schema?path=/api/v1/matches/NAME"},
                 "stage": {"what": "a stage's four parts, and what you may write in `added`",
                           "read": "/api/v1/schema?path=/api/v1/matches/NAME/stages/ID/added"},
                 "states": STATES}


def removed_records(st, name):
    """Removed copies of this name that hold the shooter's record, newest first, with how to put one back."""
    out = []
    if st.removed.exists():
        for d in sorted(st.removed.glob(name + ".*"), reverse=True):
            if (d / "plan.json").exists():
                info = json.loads((d / "removed.json").read_text()) if (d / "removed.json").exists() else {}
                out.append({"file": d.name, "removed": info.get("when"),
                            "restore": f"POST /api/v1/matches/removed/{d.name}/restore: the shooter's record comes "
                                       f"back with it; then PUT this file again"})
    return out


def match_summary(st, name):
    f = st.file(name)
    item = {"name": name, "path": f"/api/v1/matches/{name}", "in_use": st.state["in_use"] == name,
            "has_record": (st.folder(name) / "plan.json").exists()}
    try:
        m = json.loads(f.read_text(encoding="utf-8"))
        item.update({"match": m.get("match", {}).get("name"), "date": m.get("match", {}).get("date"),
                     "stages": len(m.get("stages", []))})
    except (ValueError, OSError):
        item["can_use"] = False
    return item


def list_matches(st):
    names = [d.name for d in st.matches.iterdir() if d.is_dir() and d.name != "removed" and (d / "match.json").exists()]
    return 200, {"matches": [match_summary(st, n) for n in sorted(names, reverse=True)]}


def printed_shots(stage):
    """The shot order as printed: one shot an engagement, labelled by its place (as the firmware does)."""
    places = {p.get("id"): p for p in stage.get("places", [])}
    out = []
    for step in stage.get("steps", []):
        place = places.get(step.get("place"))
        for e in step.get("engage", []):
            label = place.get("label") if place and place.get("label") else f"Shot {len(out) + 1}"
            shot = {"label": label, "target": e.get("target")}
            if e.get("rounds"):
                shot["rounds"] = e["rounds"]                # only where printed
            out.append(shot)
    return out


def shot_words(shots):
    return [s["target"] + (f" x{s['rounds']}" if s.get("rounds") else "") for s in shots]


def find_stage(m, sid):
    return next((s for s in m.get("stages", []) if str(s.get("id")) == sid), None)


def added_of(plan_stage, printed):
    """The API's `added`, from what the station keeps (plan.json)."""
    a = plan_stage.get("added", {})
    targets = {}
    for tid, t in a.get("targets", {}).items():
        targets[tid] = {k: t[k] for k in ("from", "bearing_deg", "inclination_deg", "aimed") if k in t}
        for k, unit in (("range_m", "m"), ("range_yd", "yd")):       # the station keeps range_m; the API, the file's form
            if k in t:
                targets[tid] = {"range": {unit: t[k]}, **targets[tid]}
    change = None
    c = plan_stage.get("changed")
    if c:
        why = next((k for k, v in REASONS.items() if v == c.get("reason")), "other")
        change = {"pulled": c.get("pulled", []),
                  "shots": [{k: s[k] for k in ("target", "rounds") if k in s} for s in c.get("shots", [])],
                  "why": why, "note": c.get("note", "")}
    how = None
    p = plan_stage.get("plan")
    if p:
        how = {"way": p.get("way"), "steps": ["dial" if d else "hold" for d in p.get("dial", [])]}
    return {"targets": targets, "places": a.get("places", {}), "change": change, "how_to_shoot": how}


def record_of(plan_stage):
    r = plan_stage.get("record", {})
    c = plan_stage.get("changed")
    return {"sent": r.get("sent", []), "on_rifle": bool(r.get("on_rifle")),
            "changed_at_match": {"at": c.get("at"), "why": c.get("reason"), "note": c.get("note"),
                                 "to_decide": bool(c.get("to_decide"))} if c else None}


def stage_view(st, name, sid):
    m = json.loads(st.file(name).read_text(encoding="utf-8"))
    printed = find_stage(m, sid)
    reading = st.reading(name)
    state = next((s["state"] for s in reading.get("stages", []) if s["id"] == sid), None)
    ps = st.plan(name).get("stages", {}).get(sid, {})
    return {"id": sid, "name": printed.get("name"), "state": state, "printed": printed,
            "added": added_of(ps, printed), "worked_out": st.run_sim("--worked-out", name, sid),
            "record": record_of(ps)}


def check_added(body, printed):
    """The station's rules for a stage's additions, as its screens keep them; an error, or None."""
    known = set(ADDED_FIELDS)
    extra = set(body) - known
    if extra:
        return error(400, "unknown_field", f"no field {', '.join(sorted(extra))} in a stage's additions",
                     see="/api/v1/schema?path=/api/v1/matches/NAME/stages/ID/added", choices=sorted(known))
    ids = [t.get("id") for t in printed.get("targets", [])]
    for tid, t in (body.get("targets") or {}).items():
        if tid not in ids:
            return error(400, "unknown_target", f"stage {printed.get('id')} has no target {tid}", choices=ids)
        if not isinstance(t, dict):
            return error(400, "bad_value", f"targets.{tid} must be an object")
        unknown = set(t) - set(("range", "from", "bearing_deg", "inclination_deg", "aimed"))
        if unknown:
            return error(400, "unknown_field", f"targets.{tid} has no field {', '.join(sorted(unknown))}",
                         choices=list(("range", "from", "bearing_deg", "inclination_deg", "aimed")), example={"range": {"m": 412}, "from": "lasered by a squad mate"})
        r = t.get("range")
        if r is not None:
            if not isinstance(r, dict) or len(r) != 1 or next(iter(r)) not in ("m", "yd"):
                return error(400, "bad_value", f"targets.{tid}.range is {{\"m\": n}} or {{\"yd\": n}}, as in the "
                                               f"match file", example={"m": 412})
            unit, value = next(iter(r.items()))
            if not isinstance(value, (int, float)) or not 1 <= value * (0.9144 if unit == "yd" else 1) <= 3000:
                return error(400, "out_of_range", f"targets.{tid}.range {value} {unit} is not 1 to 3000 m",
                             min_m=1, max_m=3000)
    c = body.get("change")
    shots = printed_shots(printed)
    if c is not None:
        if not isinstance(c, dict):
            return error(400, "bad_value", "change must be null or an object")
        pulled = c.get("pulled", [])
        for tid in pulled:
            if tid not in ids:
                return error(400, "unknown_target", f"stage {printed.get('id')} has no target {tid} to pull",
                             choices=ids)
        if c.get("why") not in REASONS:
            return error(400, "bad_value", f"change.why {c.get('why')!r} is not one of the choices",
                         choices=list(REASONS))
        new = c.get("shots")
        given = new is not None
        if not given:
            new = shots                                         # the printed order stands
        for s in new:
            if not isinstance(s, dict) or s.get("target") not in ids:
                return error(400, "unknown_target", f"a shot names {s.get('target') if isinstance(s, dict) else s}",
                             choices=ids)
            r = s.get("rounds")
            if r is not None and (not isinstance(r, int) or not 1 <= r <= 99):
                return error(400, "out_of_range", f"a shot's rounds {r} is not 1 to 99", min=1, max=99)
        left = sorted({s["target"] for s in new if s["target"] in pulled})
        if left:
            how = ("change.shots: the shot order with these moved to another target or left out; the printed order "
                   "is in printed_order" if not given else "move them to another target or leave them out")
            return error(400, "shots_on_pulled_target", f"shots are still on pulled targets: {', '.join(left)}; {how}",
                         targets=left, printed_order=[{k: s[k] for k in ("target", "rounds") if k in s}
                                                      for s in printed_shots(printed)])
        shots = new
    h = body.get("how_to_shoot")
    if h is not None:
        if not isinstance(h, dict) or h.get("way") not in ("each", "once", "hold"):
            return error(400, "bad_value", "how_to_shoot.way must be each, once or hold", choices=["each", "once", "hold"])
        steps = h.get("steps")
        if steps is not None and (len(steps) != len(shots) or set(steps) - {"dial", "hold"}):
            return error(400, "bad_value", f"how_to_shoot.steps must say dial or hold for each of the stage's "
                                           f"{len(shots)} shots", shots=shot_words(shots))
    return None


def write_added(st, name, sid, body, printed):
    plan = st.plan(name)
    ps = plan.setdefault("stages", {}).setdefault(sid, {})
    before = added_of(ps, printed)
    a = ps.setdefault("added", {})
    a["targets"] = {}
    for tid, t in (body.get("targets") or {}).items():
        kept = {k: v for k, v in t.items() if v is not None and k != "range"}
        if t.get("range"):
            unit, value = next(iter(t["range"].items()))
            kept = {("range_yd" if unit == "yd" else "range_m"): value, **kept}
        a["targets"][tid] = kept
    a["places"] = body.get("places") or {}
    c = body.get("change")
    if c is None:
        ps.pop("changed", None)
    else:
        printed_list = printed_shots(printed)
        shots = []
        for i, s in enumerate(c.get("shots") or printed_list):
            p = printed_list[i] if i < len(printed_list) else None
            sh = {"label": p["label"] if p else f"Shot {i + 1}", "target": s["target"]}
            if s.get("rounds") or (p and p.get("rounds")):
                sh["rounds"] = s.get("rounds") or p["rounds"]
            if p and p["target"] != s["target"]:
                sh["was"] = p["target"]
            shots.append(sh)
        # the same change keeps its number and time; another is the next number (plan.json "changes"), as the
        # station's own, so the record's sent_change tells whether the rifle has it
        old = ps.get("changed") or {}
        if before["change"] == c and "n" in old:
            n, at = old["n"], old.get("at")
        else:
            n, at = plan.get("changes", 0) + 1, now_iso()
            plan["changes"] = n
        ps["changed"] = {"n": n, **({"at": at} if at else {}), "reason": REASONS[c["why"]],
                         "pulled": c.get("pulled", []), "shots": shots, "note": c.get("note", "")}
    h = body.get("how_to_shoot")
    if h is None:
        ps.pop("plan", None)
    else:
        n = len(c.get("shots") or printed_shots(printed)) if c else len(printed_shots(printed))
        steps = h.get("steps") or [("dial" if h["way"] == "each" or (h["way"] == "once" and i == 0) else "hold")
                                   for i in range(n)]
        ps["plan"] = {"way": h["way"], "dial": [s == "dial" for s in steps]}
    if not ps["added"]["targets"] and not ps["added"]["places"]:
        ps.pop("added")
    if not ps:
        plan["stages"].pop(sid)
    st.save_plan(name, plan)
    return before


def rifle_effect(ps_before, ps_after):
    if not ps_after.get("record", {}).get("on_rifle"):
        return "none: this stage is not on the rifle"
    if ps_before != ps_after:
        return "send_again: the stage on the rifle no longer matches; send it again from the station's screen"
    return "none: nothing the rifle holds changed"


class Handler(BaseHTTPRequestHandler):
    st: Station = None
    protocol_version = "HTTP/1.1"

    def log_message(self, fmt, *args):
        print(f"{now_iso()} {self.command} {self.path} -> {args[1] if len(args) > 1 else ''}")

    def send(self, status, body, ctype="application/json"):
        data = body if isinstance(body, bytes) else (
            body.encode("utf-8") if isinstance(body, str) else (json.dumps(body, indent=1) + "\n").encode("utf-8"))
        self.send_response(status)
        self.send_header("Content-Type", ctype + ("; charset=utf-8" if ctype.startswith(("text", "application/json"))
                                                  else ""))
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def body(self):
        n = int(self.headers.get("Content-Length") or 0)
        return self.rfile.read(n) if n else b""

    def json_body(self):
        raw = self.body()
        if not raw.strip():
            return {}, None
        try:
            return json.loads(raw), None
        except ValueError as e:
            return None, error(400, "bad_json", f"the body is not JSON: {e}")

    def do_GET(self):
        self.handle_any("GET")

    def do_PUT(self):
        self.handle_any("PUT")

    def do_POST(self):
        self.handle_any("POST")

    def do_DELETE(self):
        self.handle_any("DELETE")

    def handle_any(self, method):
        url = urlsplit(self.path)
        q = {k: v[-1] for k, v in parse_qs(url.query).items()}
        path = url.path.rstrip("/") or "/"
        try:
            if path == "/":
                return self.send(200, (f"OWMC planning station {STATION_NAME}: an API for an AI agent.\n"
                                       f"Read the guide first: GET /api/v1/agent\n"
                                       f"The index of every path: GET /api/v1\n"
                                       f"Every field and the match file's format: GET /api/v1/schema\n"
                                       f"The same guide as /llms.txt\n"), "text/plain")
            if path == "/llms.txt":
                return self.send(200, GUIDE.read_text(encoding="utf-8"), "text/markdown")
            r = route(path)
            if r is None:
                return self.send(*error(404, "not_found", f"no path {path}", see="/api/v1"))
            tpl, methods, v = r
            allowed_q = set(next(p for p in PATHS if p[0] == tpl)[3].get(method, {}).get("query", {}))
            if set(q) - allowed_q:
                bad = sorted(set(q) - allowed_q)
                return self.send(*error(400, "unknown_parameter", f"{tpl} takes no parameter {', '.join(bad)}",
                                        see=f"/api/v1/schema?path={tpl}", choices=sorted(allowed_q)))
            if method not in methods:
                if method == "GET":                      # a GET of a write-only path: how to use it
                    return self.send(200, {"usage": usage(tpl, methods[0])})
                return self.send(*error(405, "method_not_allowed", f"{tpl} takes {', '.join(methods)}",
                                        see=f"/api/v1/schema?path={tpl}", choices=methods))
            return self.send(*self.dispatch(method, tpl, v, q))
        except Exception as e:  # noqa: BLE001 - the stand-in says what broke rather than hang up
            return self.send(*error(500, "station_error", f"{type(e).__name__}: {e}"))

    def dispatch(self, method, tpl, v, q):
        st = self.st
        name, sid = v.get("name"), v.get("id")
        if tpl == "/api/v1/agent":
            return 200, GUIDE.read_text(encoding="utf-8")
        if tpl == "/api/v1/agent/hello":
            body, err = self.json_body()
            if err:
                return err
            n = str((body or {}).get("name", ""))[:32]
            if not n:
                return error(400, "missing_field", "name: who you are", example={"name": "Claude"})
            st.agent = n
            st.event("hello")
            return 200, {"hello": n, "shown": "on the station's screen for 2 s"}
        if tpl == "/api/v1":
            return 200, {"paths": [{"path": p, "methods": m, "what": w} for p, m, w, _ in PATHS],
                         "words": {"NAME": "a match's name, as /api/v1/matches lists it",
                                   "ID": "a stage's id, as the match file has it",
                                   "FILE": "a file's name", "DATE": "YYYY-MM-DD"}}
        if tpl == "/api/v1/schema":
            return schema(st, q)
        if tpl == "/api/v1/station":
            return 200, {"name": STATION_NAME, "address": f"http://{self.headers.get('Host')}",
                         "version": "stand-in on a PC (ADR-035 step 4b)", "resolver": False,
                         "holds": "none: this station is built without the ballistic resolver; it plans everything "
                                  "but the holds",
                         "card": {"free_mb": shutil.disk_usage(st.card).free // 2**20}, "clock": now_iso(),
                         "wifi": "joined", "match_in_use": st.state["in_use"], "rifle_in_use": st.run_sim("--station")["rifle"],
                         "links": {"rifle": "off", "kestrel": "off"}, "agent": st.agent}
        if tpl == "/api/v1/matches":
            return list_matches(st)
        if tpl == "/api/v1/matches/removed":
            out = []
            if st.removed.exists():
                for d in sorted(st.removed.iterdir(), reverse=True):
                    info = json.loads((d / "removed.json").read_text()) if (d / "removed.json").exists() else {}
                    out.append({"file": d.name, **info, "restore": f"POST /api/v1/matches/removed/{d.name}/restore"})
            return 200, {"removed": out}
        if tpl == "/api/v1/matches/removed/FILE/restore":
            return self.restore(v["file"])
        if tpl.startswith("/api/v1/matches/NAME"):
            if not NAME_RULE.match(name) or len(name) > 64:
                return error(400, "bad_name", f"{name!r}: a match's name is its date, then lower case, digits and -",
                             example="2027-03-06_prs-rimfire-2", see="/api/v1/schema?path=/api/v1/matches/NAME")
            exists = st.file(name).exists()
            if tpl == "/api/v1/matches/NAME" and method == "PUT":
                return self.put_match(name)
            if not exists:
                return error(404, "no_match", f"no match {name} on the card", see="/api/v1/matches")
            if tpl == "/api/v1/matches/NAME":
                if method == "GET":
                    return 200, json.loads(st.file(name).read_text(encoding="utf-8"))
                return self.delete_match(name)
            if tpl == "/api/v1/matches/NAME/use":
                st.state["in_use"] = name
                st.save_state()
                st.event("match_in_use", match=name)
                return 200, {"in_use": name}
            if tpl == "/api/v1/matches/NAME/stages":
                return 200, st.reading(name)
            m = json.loads(st.file(name).read_text(encoding="utf-8"))
            if tpl == "/api/v1/matches/NAME/pictures/FILE":
                return self.picture(method, name, m, v["file"])
            printed = find_stage(m, sid)
            if printed is None:
                return error(404, "no_stage", f"match {name} has no stage {sid}",
                             choices=[str(s.get("id")) for s in m.get("stages", [])])
            if tpl == "/api/v1/matches/NAME/stages/ID":
                return 200, stage_view(st, name, sid)
            if tpl == "/api/v1/matches/NAME/stages/ID/added":
                body, err = self.json_body()
                if err:
                    return err
                bad = check_added(body, printed)
                if bad:
                    return bad
                ps_before = json.loads(json.dumps(st.plan(name).get("stages", {}).get(sid, {})))
                before = write_added(st, name, sid, body, printed)
                ps_after = st.plan(name).get("stages", {}).get(sid, {})
                st.event("stage_added", match=name, stage=sid)
                return 200, {"rifle": rifle_effect(ps_before, ps_after), "before": before,
                             "stage": stage_view(st, name, sid)}
            if tpl == "/api/v1/matches/NAME/stages/ID/change":
                body, err = self.json_body()
                if err:
                    return err
                if not isinstance(body.get("keep"), bool):
                    return error(400, "missing_field", "keep: true or false", example={"keep": True})
                plan = st.plan(name)
                ps = plan.get("stages", {}).get(sid, {})
                if not ps.get("changed"):
                    return error(409, "no_change", f"stage {sid} has no change made at the match")
                before = added_of(ps, printed)
                if body["keep"]:
                    ps["changed"].pop("to_decide", None)
                else:
                    ps.pop("changed")
                st.save_plan(name, plan)
                st.event("change_kept" if body["keep"] else "change_dropped", match=name, stage=sid)
                return 200, {"kept": body["keep"], "before": before, "stage": stage_view(st, name, sid)}
        if tpl == "/api/v1/weather":
            days = sorted(p.stem for p in (st.card / "weather").glob("*.csv")) if (st.card / "weather").exists() else []
            return 200, {"days": [{"date": d, "path": f"/api/v1/weather/{d}"} for d in days]}
        if tpl == "/api/v1/weather/DATE":
            f = st.card / "weather" / f"{v['date']}.csv"
            return (200, f.read_bytes()) if f.exists() else error(404, "no_day", f"no weather kept for {v['date']}",
                                                                   see="/api/v1/weather")
        if tpl == "/api/v1/log/DATE":
            f = st.card / "log" / f"{v['date']}.txt"
            return (200, f.read_text(encoding="utf-8")) if f.exists() else error(404, "no_day",
                                                                                  f"no log for {v['date']}")
        if tpl == "/api/v1/events":
            return self.events(q)
        return error(404, "not_found", f"no path {tpl}")

    # -- the writes
    def put_match(self, name):
        st = self.st
        raw = self.body()
        verdict = st.check(raw)
        if "error" in verdict:
            return 400, verdict
        folder = st.folder(name)
        replaced, to_decide = None, []
        if st.file(name).exists():
            old = json.loads(st.file(name).read_text(encoding="utf-8"))
            new = json.loads(raw)
            plan = st.plan(name)
            for sid, ps in plan.get("stages", {}).items():
                if ps.get("changed"):
                    a, b = find_stage(old, sid), find_stage(new, sid)
                    if json.dumps(a, sort_keys=True) != json.dumps(b, sort_keys=True):
                        ps["changed"]["to_decide"] = True        # the screen's one question, until answered
                        to_decide.append({"stage": sid, "change": ps["changed"].get("note"),
                                          "decide": f"POST /api/v1/matches/{name}/stages/{sid}/change"})
            if to_decide:
                st.save_plan(name, plan)
            replaced = st.put_aside(name, "replaced by a corrected edition", [st.file(name)])
        folder.mkdir(parents=True, exist_ok=True)
        tmp = folder / "match.json.tmp"
        tmp.write_bytes(raw)
        tmp.replace(st.file(name))
        reading = st.reading(name)
        st.event("match_stored", match=name, replaced=bool(replaced))
        out = {k: reading[k] for k in ("ignored", "cant_plan", "checks", "errors")}
        out.update({"stored": f"matches/{name}/match.json",
                    "replaced": f"matches/removed/{replaced.name}/match.json" if replaced else None,
                    "record": {"kept": (folder / "plan.json").exists(), "to_decide": to_decide,
                               "in_removed": removed_records(st, name) if not replaced else []},
                    "in_use": st.state["in_use"] == name,
                    "use": f"POST /api/v1/matches/{name}/use"})
        out.update({k: reading[k] for k in ("match", "holds", "stages")})
        return (200 if replaced else 201), out

    def delete_match(self, name):
        st = self.st
        dest = st.put_aside(name, "removed", list(st.folder(name).iterdir()))
        st.folder(name).rmdir()
        if st.state["in_use"] == name:
            st.state["in_use"] = None
            st.save_state()
        st.event("match_removed", match=name)
        return 200, {"removed": f"matches/removed/{dest.name}",
                     "restore": f"POST /api/v1/matches/removed/{dest.name}/restore",
                     "in_use": st.state["in_use"]}

    def restore(self, file):
        st = self.st
        src = st.removed / file
        if not src.is_dir():
            return error(404, "not_removed", f"no removed file {file}", see="/api/v1/matches/removed")
        info = json.loads((src / "removed.json").read_text())
        name = info["name"]
        back = [f for f in src.iterdir() if f.name != "removed.json"]
        aside = None
        folder = st.folder(name)
        if folder.exists():
            clash = [folder / f.name for f in back if (folder / f.name).exists()]
            if clash:
                aside = st.put_aside(name, f"put aside by restoring {file}", clash)
        folder.mkdir(parents=True, exist_ok=True)
        for f in back:
            shutil.move(str(f), str(folder / f.name))
        shutil.rmtree(src)
        st.event("match_restored", match=name, file=file)
        return 200, {"restored": f"matches/{name}", "put_aside": f"matches/removed/{aside.name}" if aside else None}

    def picture(self, method, name, m, file):
        st = self.st
        named = [p for s in m.get("stages", []) for p in (s.get("pictures") or [])]
        path = st.folder(name) / "pictures" / file
        if method == "GET":
            if not path.exists():
                return error(404, "no_picture", f"no picture {file}", choices=named)
            return 200, path.read_bytes()
        if file not in named and f"pictures/{file}" not in named:
            return error(400, "not_named", f"no stage names {file} in its pictures: add it there first",
                         choices=named)
        raw = self.body()
        if len(raw) > 2**20:
            return error(400, "too_big", f"{len(raw)} bytes; at most 1 MB", max_bytes=2**20)
        if not (raw.startswith(b"\xff\xd8") or raw.startswith(b"\x89PNG")):
            return error(400, "not_a_picture", "a JPEG or a PNG", choices=["image/jpeg", "image/png"])
        path.parent.mkdir(exist_ok=True)
        path.write_bytes(raw)
        st.event("picture_stored", match=name, file=file)
        return 201, {"stored": f"matches/{name}/pictures/{file}"}

    def events(self, q):
        st = self.st
        try:
            after = int(q.get("after", 0))
            wait = min(30, max(0, int(q.get("wait", 0))))
        except ValueError:
            return error(400, "bad_value", "after and wait are whole numbers")
        deadline = time.time() + wait
        with st.lock:
            while wait and not [e for e in st.events if e["seq"] > after] and time.time() < deadline:
                st.lock.wait(deadline - time.time())
            new = [e for e in st.events if e["seq"] > after]
        return 200, {"boot": st.state["boot"], "first": st.events[0]["seq"] if st.events else st.seq + 1,
                     "next": st.seq + 1, "events": new}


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

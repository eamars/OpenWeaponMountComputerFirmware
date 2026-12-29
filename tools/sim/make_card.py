"""Makes tools/sim/card, the PC's station card: the match the boards draw (ADR-035, station_boards.py) as a match
file, the station's record of it in the boards' states, and the boards' rifle, so the PC shows each screen as its
board does. The match is the boards' own, laid out as a rimfire matchbook is; it is no real match.

    python tools/sim/make_card.py
"""
import json
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
BOARDS = HERE.parents[1] / "docs" / "developments_plans" / "ADR-035-planning_station" / "boards"
sys.path.insert(0, str(BOARDS))
import station_boards as sb                                                     # noqa: E402

# The sample match's own words, as the boards drew them
PORT_WHOLE = ("At the start signal, go to the first position and shoot the largest plate twice. At each next "
              "position shoot the next plate down twice, five positions in all, port holes in the barricade "
              "from the left. Rounds left over at a position may be fired at the smallest plate. The rifle starts "
              "unloaded, the action open, at the first position. Time stops on the last shot. Positions: five "
              "port holes, numbered from the left; any support on the barricade, nothing on the ground. A shot "
              "from the wrong port hole is a miss. Ten rounds, 120 seconds.")
PRONE_BRIEF = ("From the start, go prone at the mat and shoot the plates from near to far, two rounds each, ten rounds "
               "in all.")
CHANGE_NOTE = "T5 pulled, its two rounds on T4."

MATCH = "2027-03-06_rimfire-prs-round-two"
DAY = "2027-03-06"                          # the record's times on the match day: "2027-03-06T08:12", as the station's
ROUNDS = {7: 12, 9: 12, 10: 12}             # ten stages of 10 to 12 rounds, 106 in all, as 35.1 says


def with_north(stages):
    """Each stage with a direction has its north, typed: its directions are bearings, as the boards say them."""
    for rec in stages.values():
        if any("bearing_deg" in t for t in rec.get("added", {}).get("targets", {}).values()):
            rec["north"] = "typed"
    return stages


def stage(n, name, ranges):
    if n == 4:
        targets = [dict(id=t, look="plate", shape="round", w_mm=mm, range={"m": r}) for t, r, mm in sb.PORT]
        brief = PORT_WHOLE
    elif n == 3:
        targets = [dict(id=t, look="plate", shape="round", w_mm=mm, range={"m": r}) for t, r, mm in sb.PRONE]
        brief = PRONE_BRIEF
    else:
        targets = [dict(id=f"T{i + 1}", look="plate", **({"range": {"m": r}} if r else {}),
                        **({"shape": "round", "w_mm": 100} if n == 2 else {}))
                   for i, r in enumerate(ranges)]
        brief = (f"At the start signal, engage T1 to T{len(ranges)} from the positions on the prop, two rounds "
                 f"each.")
    steps = [dict(engage=[dict(target=t["id"]) for t in targets], order="any")]
    places = []
    if n == 3:                  # prone at the mat, near to far, two rounds each: 35.10's shots
        places = [dict(id="mat", label="The mat", look="area")]
        steps = [dict(place="mat", engage=[dict(target=t["id"], rounds=2) for t in targets])]
    if n == 4:                  # five port holes, the next plate down from each, two rounds: 35.7's shot order
        places = [dict(id=f"P{i + 1}", label=f"Position {i + 1}", look="point") for i in range(5)]
        steps = [dict(place=f"P{i + 1}", engage=[dict(target=f"T{i + 1}", rounds=2)]) for i in range(5)]
    if n == 8:
        steps.append(dict(text="its last position is the shooter's choice"))
    return dict(id=str(n), name=name, time={"s": 120, "text": "120sec"}, rounds=ROUNDS.get(n, 10),
                targets=targets, **({"places": places} if places else {}), steps=steps, steps_complete=n != 8,
                brief=brief)


# The rifles as 35.5 draws them: its five named, and nine more so the list holds fourteen. Dates are last used. Values are given for the rifle 35.5 opens; the others carry plausible ones.
EXTRA_RIFLES = [("223-77-18", ".223 Rem", "2026-09-28"), ("223-69-20", ".223 Rem", "2026-09-12"),
                ("22-sk-std", ".22 LR", "2026-08-30"), ("22-lapua-mm", ".22 LR", "2026-08-02"),
                ("243-105-24", ".243 Win", "2026-07-19"), ("284-180-26", ".284 Win", "2026-06-07"),
                ("300prc-225", ".300 PRC", "2026-05-24"), ("7mm-180-26", "7mm SAW", "2026-04-11"),
                ("17hmr-20", ".17 HMR", "2026-03-01")]
USED = {sb.RIFLE: "2027-03-06", "6.5cm-140-24": "2026-12-02", "6.5cm-147-24": "2026-11-14",
        "6br-108-hnd": "2026-11-09", "308-175-20": "2026-10-03"}
CALIBRE = {sb.RIFLE: ".22 LR", "6.5cm-140-24": "6.5 Creedmoor", "6.5cm-147-24": "6.5 Creedmoor",
           "6br-108-hnd": "6 BR", "308-175-20": ".308 Win"}


def write_rifles(folder):
    folder.mkdir(parents=True, exist_ok=True)
    def rifle(name, calibre, used, **more):
        r = {"name": name, "calibre": calibre, "source": "the Kestrel 5700", "added": used, "used": used,
             "velocity_ms": 830, "zero_m": 100, "sight_height_mm": 50, "twist_in": 8, "twist": "right", "drag": "G7",
             "bc": 0.3, "bullet_gr": 140, "diameter_in": 0.264}
        r.update(more)
        return r
    rifles = [rifle(sb.RIFLE, ".22 LR", USED[sb.RIFLE], velocity_ms=sb.MV, zero_m=sb.ZERO_M,
                    sight_height_mm=sb.SIGHT_MM, twist_in=16, drag="G1", bc=0.13, bullet_gr=40, diameter_in=0.223)]
    rifles.append(rifle("6.5cm-140-24", "6.5 Creedmoor", "2026-12-02", velocity_ms=863, zero_m=97, sight_height_mm=48,
                        twist_in=8, drag="G7", bc=0.311, bullet_gr=140, diameter_in=0.264))
    for n in ("6.5cm-147-24", "6br-108-hnd", "308-175-20"):
        rifles.append(rifle(n, CALIBRE[n], USED[n]))
    rifles += [rifle(n, c, d) for n, c, d in EXTRA_RIFLES]
    for r in rifles:
        (folder / f"{r['name']}.json").write_text(json.dumps(r, indent=1), encoding="utf-8")


# The other matches 35.6 lists beside the boards' one: no real match, only their shape
def write_matches(folder, main_match):
    def plain(name, date, n, ranges):
        stages = [dict(id=str(i + 1), name=f"Stage {i + 1}", time={"s": 105}, rounds=10, steps_complete=True,
                       targets=[dict(id=f"T{k + 1}", look="plate", **({"range": {"m": 100 + 50 * k}} if ranges else {}))
                                for k in range(3)]) for i in range(n)]
        return {"format": "owmc-match/2", "match": {"name": name, "date": date}, "stages": stages}
    for slug, m in (("2027-02-20_centre-fire-match", plain("Centre-fire match", "2027-02-20", 15, False)),
                    ("2027-01-16_club-day", plain("Club day", "2027-01-16", 4, True))):
        (folder / slug).mkdir(parents=True, exist_ok=True)
        (folder / slug / "match.json").write_text(json.dumps(m, indent=1), encoding="utf-8")


def write_ipsc():
    """35.14's card: the board's medium course as a match file, its two plans as an agent adds them, and a short course
    with none yet."""
    import proposal_boards as pb
    at = lambda p: {"x": p[0], "y": p[1]}
    looks = lambda tid: "popper" if tid.startswith("PL") else "figure"
    props = ([{"id": f"W{i + 1}", "look": "wall", "line": [at(a), at(b)]} for i, (a, b) in enumerate(pb.WALLS)] +
             [{"id": f"F{i + 1}", "look": "fault_line", "line": [at(a), at(b)]} for i, (a, b) in enumerate(pb.FAULT)])
    targets = ([{"id": t, "look": looks(t), "at": at(p)} for t, p in pb.TARGETS.items()] +
               [{"id": t, "look": "figure", "role": "no_shoot", "at": at(p)} for t, p in pb.NO_SHOOT.items()])
    medium = {"id": "2", "name": "Medium course", "rounds": 24, "frame": {"unit": "m"}, "props": props, "targets": targets,
              "brief": "Start standing in the box, hands relaxed at the sides. Engage targets as they become visible."}
    short = {"id": "1", "name": "Short course", "rounds": 9, "frame": {"unit": "m"},
             "props": [{"id": "F1", "look": "fault_line", "line": [at((-3, 0)), at((3, 0))]}],
             "targets": [{"id": f"T{i + 1}", "look": "figure", "at": at((-4.5 + 3 * i, 8 + i % 2))} for i in range(4)] +
                        [{"id": "PP1", "look": "popper", "at": at((0, 11))}]}
    match = {"format": "owmc-match/2", "match": {"name": "Club IPSC, level one", "date": "2027-03-13"},
             "stages": [short, medium]}
    runs = [{"name": name, "why": why, "time_s": float(time.split()[1]),
             "places": [{"name": pb.PLACES[n], "at": at(p), "targets": ts} for n, p, ts in route]}
            for _, name, route, time, why in pb.PLANS]
    folder = HERE / "card_ipsc" / "matches" / "2027-03-13_club-ipsc"
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "match.json").write_text(json.dumps(match, indent=1), encoding="utf-8")
    (folder / "plan.json").write_text(json.dumps({"stages": {"2": {"added": {"runs": runs}}}}, indent=1), encoding="utf-8")
    write_rifles(HERE / "card_ipsc" / "rifles")


def main():
    write_ipsc()
    folder = HERE / "card" / "matches" / MATCH
    folder.mkdir(parents=True, exist_ok=True)
    match = {"format": "owmc-match/2", "match": {"name": "Rimfire PRS, round two", "date": "2027-03-06"},
             "stages": [stage(n, name, ranges) for n, name, ranges, _, _ in sb.STAGES]}
    (folder / "match.json").write_text(json.dumps(match, indent=1, ensure_ascii=False), encoding="utf-8")

    # The record as the boards draw it: stages 1 and 2 sent and shot, 3 on the rifle sent before the wind rose,
    # 4 aimed at its walk (T1 on 200 degrees, as 35.2 says)
    wind_then = {"speed_ms": 1.5, "gust_ms": 3.0, "from_deg": 290}
    stages = {}
    for n, _, ranges, state, time in sb.STAGES:
        rec = {}
        if state in ("sent", "again"):
            rec = {"record": {"sent": [{"at": f"{DAY}T{time}", "wind": wind_then if state == "again" else
                                        {"speed_ms": 2.0, "gust_ms": 3.5, "from_deg": 290}}],
                              "on_rifle": state == "again"}}
        if state == "ready":
            rec = {"added": {"targets": {t: {"bearing_deg": sb.PORT_T1 + 2 * i, "aimed": True}
                                         for i, (t, _, _) in enumerate(sb.PORT)}}}
        if n == 3:              # its plates aimed on stage 4's line, as 35.10 draws their winds
            rec.setdefault("added", {})["targets"] = {t: {"bearing_deg": sb.PORT_T1, "aimed": True}
                                                      for t, _, _ in sb.PRONE}
        if rec:
            stages[str(n)] = rec
    (folder / "plan.json").write_text(json.dumps({"stages": with_north(stages)}, indent=1), encoding="utf-8")

    write_rifles(HERE / "card" / "rifles")
    write_matches(HERE / "card" / "matches", match)
    # 35.3's card: the same match, stage 9's racks found as its board draws them (T2 being typed)
    card3 = HERE / "card_targets" / "matches" / MATCH
    card3.mkdir(parents=True, exist_ok=True)
    match3 = json.loads((folder / "match.json").read_text(encoding="utf-8"))
    match3["stages"][8]["name"] = "3 plate KYL"           # as 35.3 names stage 9 (35.1 calls it Prone)
    (card3 / "match.json").write_text(json.dumps(match3, indent=1, ensure_ascii=False), encoding="utf-8")
    added = {}
    for tid, r, brg, how, incl in sb.KYL:
        a = {}
        if r and tid != "T2":
            a["range_m"] = r
        if brg is not None:
            a.update(bearing_deg=brg, aimed=how == "aimed")
            if incl is not None:
                a["inclination_deg"] = incl
        if a:
            added[tid] = a
    stages3 = dict(stages)
    stages3["9"] = {"added": {"targets": added}}
    (card3 / "plan.json").write_text(json.dumps({"stages": with_north(stages3)}, indent=1), encoding="utf-8")
    write_rifles(HERE / "card_targets" / "rifles")

    # 35.7's card: stage 4 sent before the match, then T5 damaged at 10:40 and its rounds moved to T4: the match's
    # first change (each is numbered, "changes" their count; the record's sent_change names the one the rifle has)
    card7 = HERE / "card_changed" / "matches" / MATCH
    card7.mkdir(parents=True, exist_ok=True)
    (card7 / "match.json").write_text((folder / "match.json").read_text(encoding="utf-8"), encoding="utf-8")
    stages7 = json.loads(json.dumps(stages))
    shots = [dict(label=f"Position {i + 1}", target=f"T{i + 1}", rounds=2) for i in range(4)]
    shots.append(dict(label="Position 5", target="T4", rounds=2, was="T5"))
    stages7["4"] = {"added": stages["4"]["added"],
                    "record": {"sent": [{"at": f"{DAY}T08:55",
                                         "wind": {"speed_ms": 2.0, "gust_ms": 3.5, "from_deg": 290}}],
                               "on_rifle": False},
                    "changed": {"n": 1, "at": f"{DAY}T10:40", "pulled": ["T5"],
                                "shots": shots, "note": CHANGE_NOTE}}
    (card7 / "plan.json").write_text(json.dumps({"changes": 1, "stages": with_north(stages7)}, indent=1), encoding="utf-8")
    write_rifles(HERE / "card_changed" / "rifles")

    # 35.32's card: the same match, what its matchbook prints wrong as that board has it, stage 1's settled
    import proposal_boards as pb
    card32 = HERE / "card_matchbook" / "matches" / MATCH
    card32.mkdir(parents=True, exist_ok=True)
    wrong = json.loads((folder / "match.json").read_text(encoding="utf-8"))
    wrong["stages"][5].update(name="Long plates", targets=[
        dict(id=t, look="plate", shape="round", **({"range": {"m": r}, "w_mm": mm} if r else {})) for t, r, mm in pb.LONG_PLATES])
    wrong["stages"][5]["steps"] = [dict(engage=[dict(target=t[0]) for t in pb.LONG_PLATES], order="any")]
    ticks = []
    for where, what, printed, did, ticked in pb.WRONG:
        at = where.removeprefix("Stage ") if where.startswith("Stage ") else None
        one = wrong["match"] if at is None else next(s for s in wrong["stages"] if s["id"] == at)
        one.setdefault("errors", []).append(dict(what=what, printed=printed, did=did))
        if ticked:
            ticks.append(dict(stage=at, what=what, printed=printed))
    (card32 / "match.json").write_text(json.dumps(wrong, indent=1, ensure_ascii=False), encoding="utf-8")
    (card32 / "plan.json").write_text(json.dumps({"stages": with_north(stages), "matchbook_checked": ticks}, indent=1), encoding="utf-8")
    write_rifles(HERE / "card_matchbook" / "rifles")

    # 35.9's card: the match files written to break the rules (samples/extremes_*.json), each as it is
    for f in sorted((HERE / "samples").glob("extremes_*.json")):
        m = HERE / "card_extremes" / "matches" / f.stem.removeprefix("extremes_")
        m.mkdir(parents=True, exist_ok=True)
        (m / "match.json").write_bytes(f.read_bytes())
    write_rifles(HERE / "card_extremes" / "rifles")
    print(folder)


if __name__ == "__main__":
    main()

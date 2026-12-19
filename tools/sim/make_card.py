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

MATCH = "2027-03-06_rimfire-prs-round-two"
ROUNDS = {7: 12, 9: 12, 10: 12}             # ten stages of 10 to 12 rounds, 106 in all, as 35.1 says


def stage(n, name, ranges):
    if n == 4:
        targets = [dict(id=t, look="plate", shape="round", w_mm=mm, range={"m": r}) for t, r, mm in sb.PORT]
        brief = sb.PORT_WHOLE
    elif n == 3:
        targets = [dict(id=t, look="plate", shape="round", w_mm=mm, range={"m": r}) for t, r, mm in sb.PRONE]
        brief = sb.PRONE_BRIEF
    else:
        targets = [dict(id=f"T{i + 1}", look="plate", **({"range": {"m": r}} if r else {}))
                   for i, r in enumerate(ranges)]
        brief = (f"At the start signal, engage T1 to T{len(ranges)} from the positions on the prop, two rounds "
                 f"each.")
    return dict(id=str(n), name=name, time={"s": 120, "text": "120sec"}, rounds=ROUNDS.get(n, 10),
                targets=targets, steps_complete=False, brief=brief)


def main():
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
            rec = {"record": {"sent": [{"at": time, "wind": wind_then if state == "again" else
                                        {"speed_ms": 2.0, "gust_ms": 3.5, "from_deg": 290}}],
                              "on_rifle": state == "again"}}
        if state == "ready":
            rec = {"added": {"targets": {t: {"bearing_deg": sb.PORT_T1 + 2 * i, "aimed": True}
                                         for i, (t, _, _) in enumerate(sb.PORT)}}}
        if rec:
            stages[str(n)] = rec
    (folder / "plan.json").write_text(json.dumps({"stages": stages}, indent=1), encoding="utf-8")

    rifles = HERE / "card" / "rifles"
    rifles.mkdir(parents=True, exist_ok=True)
    (rifles / f"{sb.RIFLE}.json").write_text(json.dumps(
        {"name": sb.RIFLE, "calibre": ".22 LR", "velocity_ms": sb.MV, "zero_m": sb.ZERO_M,
         "sight_height_mm": sb.SIGHT_MM}, indent=1), encoding="utf-8")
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
    (card3 / "plan.json").write_text(json.dumps({"stages": stages3}, indent=1), encoding="utf-8")
    rifles3 = HERE / "card_targets" / "rifles"
    rifles3.mkdir(parents=True, exist_ok=True)
    (rifles3 / f"{sb.RIFLE}.json").write_text((rifles / f"{sb.RIFLE}.json").read_text(), encoding="utf-8")
    print(folder)


if __name__ == "__main__":
    main()

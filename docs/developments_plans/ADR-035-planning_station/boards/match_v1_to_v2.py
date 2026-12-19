"""Turns a match file of format 1 (owmc-match/1) into format 2 (owmc-match/2), keeping everything it holds.

    python match_v1_to_v2.py IN.json... --out DIR

Format 2 has no discipline: a stage is what is on it (targets, places, props) and how it is shot (steps). Format 1's
discipline is dropped; its positions become places, its plates parts, its sequence steps (shots from one position in a
row become one step). Every file written is checked against match.schema.json. Python from the venv at the repo root.
"""
import argparse
import json
import pathlib
import sys

import jsonschema

HERE = pathlib.Path(__file__).resolve().parent
SCHEMA = json.loads((HERE.parent / "match.schema.json").read_text(encoding="utf-8"))


def put(d, key, value):
    if value not in (None, "", [], {}):
        d[key] = value


def target(t):
    out = {"id": t["id"]}
    put(out, "label", t.get("label"))
    plates = t.get("plates") or []
    if len(plates) == 1:
        p = plates[0]
        out["look"] = "plate"
        put(out, "w_mm", p.get("width_mm"))
        put(out, "h_mm", p.get("height_mm"))
    elif plates:
        out["look"] = "rack"
        out["parts"] = []
        for p in plates:
            part = {}
            put(part, "name", p.get("name"))
            put(part, "w_mm", p.get("width_mm"))
            put(part, "h_mm", p.get("height_mm"))
            out["parts"].append(part)
    put(out, "size_text", t.get("size_text"))
    rng = {}
    if t.get("range_m") is not None:
        rng["m"] = t["range_m"]
    elif t.get("range_yd") is not None:
        rng["yd"] = t["range_yd"]
    if rng and t.get("range_approx"):
        rng["approx"] = True
    put(out, "range", rng)
    put(out, "side", t.get("side"))
    return out


def steps(sequence):
    """Shots in a row from one position become one step, their targets in order."""
    out = []
    for shot in sequence:
        engage = {"target": shot["target"]}
        put(engage, "part", shot.get("plate"))
        engage["rounds"] = shot["rounds"]
        if shot.get("until_hit"):
            engage["until_hit"] = True
            engage["hits"] = shot["rounds"]
            del engage["rounds"]
        if out and out[-1].get("place") == shot.get("position"):
            out[-1]["engage"].append(engage)
        else:
            step = {}
            put(step, "place", shot.get("position"))
            step["engage"] = [engage]
            out.append(step)
    return out


def stage(s, seen):
    sid = str(s["number"])
    if sid in seen:                     # format 1 kept a number printed twice; format 2's ids are unique
        n = 2
        while f"{sid}.{n}" in seen:
            n += 1
        sid = f"{sid}.{n}"
    seen.add(sid)
    out = {"id": sid}
    put(out, "name", s.get("name"))
    time = {}
    put(time, "s", s.get("par_time_s"))
    put(time, "text", s.get("time_text"))
    put(out, "time", time)
    put(out, "rounds", s.get("rounds"))
    put(out, "points", s.get("points"))
    put(out, "start", s.get("start"))
    put(out, "places_text", s.get("positions_text"))
    places = []
    for p in s.get("positions") or []:
        place = {"id": p["id"]}
        put(place, "text", p.get("text"))
        places.append(place)
    put(out, "places", places)
    out["targets"] = [target(t) for t in s.get("targets") or []]
    out["steps"] = steps(s.get("sequence") or [])
    out["steps_complete"] = s["sequence_complete"]
    out["brief"] = s["brief"]
    notes = list(s.get("notes") or [])
    if s.get("placards"):
        notes.append(f"Placards: {s['placards']}.")
    if sid != str(s["number"]):
        notes.append(f"Printed as stage {s['number']}, a number another stage has too.")
    put(out, "notes", notes)
    return out


def convert(m):
    match = {"name": m["match"]["name"]}
    put(match, "date", m["match"].get("date"))
    put(match, "rules", m.get("rules"))
    put(match, "notes", m["match"].get("notes"))
    seen = set()
    return {"format": "owmc-match/2", "match": match, "stages": [stage(s, seen) for s in m["stages"]]}


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("files", nargs="+", type=pathlib.Path)
    ap.add_argument("--out", type=pathlib.Path, required=True)
    args = ap.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    check = jsonschema.Draft202012Validator(SCHEMA)
    bad = 0
    for f in args.files:
        v2 = convert(json.loads(f.read_text(encoding="utf-8")))
        errors = list(check.iter_errors(v2))
        if errors:
            bad += 1
            print(f"{f.name}: {errors[0].json_path}: {errors[0].message[:160]}")
        (args.out / f.name).write_text(json.dumps(v2, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"{len(args.files)} files, {bad} failing the schema")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())

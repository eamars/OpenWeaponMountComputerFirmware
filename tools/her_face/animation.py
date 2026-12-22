"""Her animation (ADR-007's animation stage): how a face of layers moves, as data, compiled on the computer into her
face pack for the board.

The defaults are animation.json, beside this file, for every character; characters/<name>/animation.json, if she has
one, replaces what it names (an expression, the blink, a look...). `load` merges them, `check` names every drawing the
animation uses that her layer set does not have, `compile_pack` writes the pack's texts (`expressions` and
`animation`, read by face_view.c; `faces`, what an agent may choose, read by her harness), and `parse` reads them back (render.Board, compare.py).

usage (repo venv):  venv\\Scripts\\python.exe tools\\face_bake\\animation.py <name> [--faces]
Checks her animation against her layer set and prints what it compiles to; --faces prints only what her face can
show, for whichever agent chooses it (the pack's `faces`; harness.exe chat --faces FILE).
"""

import copy
import json
import pathlib
import sys

HERE = pathlib.Path(__file__).parent
CHARACTERS = HERE / "characters"


def _strip(d):
    """The data without its notes ("about")."""
    if isinstance(d, dict):
        return {k: _strip(v) for k, v in d.items() if k != "about"}
    return d


def load(name):
    anim = _strip(json.loads((HERE / "animation.json").read_text(encoding="utf-8")))
    own = CHARACTERS / name / "animation.json"
    if own.exists():
        for key, value in _strip(json.loads(own.read_text(encoding="utf-8"))).items():
            if isinstance(value, dict) and isinstance(anim.get(key), dict):
                anim[key].update(value)
            else:
                anim[key] = value
    return anim


def check(anim, layers):
    """What the animation names that her layer set lacks, as sentences; empty when she has it all."""
    missing = []
    has = lambda key: key in layers

    def eye(seed, why):
        if not (has(f"eyelash_{seed}_L") and has(f"eyelash_{seed}_R")):
            missing.append(f"{why}: no eyes '{seed}'")

    for name, e in anim["expressions"].items():
        eye(e["eyeL"], name)
        eye(e["eyeR"], name)
        if not (has(f"brow_{e['brows']}_L") and has(f"brow_{e['brows']}_R")):
            missing.append(f"{name}: no brows '{e['brows']}'")
        if not has(f"mouth_{e['mouth']}"):
            missing.append(f"{name}: no mouth '{e['mouth']}'")
        if e["face"] != "calm" and not has(f"face_{e['face']}"):
            missing.append(f"{name}: no skin '{e['face']}'")
    for which in ("once", "twice"):
        for lid, _ in anim["blink"][which]:
            eye(lid, f"blink {which}")
    eye(anim["change"]["pass"][0], "an eye opening or shutting")
    for m in anim["talk"]["mouths"]:
        if m is not None and not has(f"mouth_{m}"):
            missing.append(f"talking: no mouth '{m}'")
    for name, (settle, _) in anim["moments"].items():
        if name not in anim["expressions"] or (settle is not None and settle not in anim["expressions"]):
            missing.append(f"moment {name}: no expression '{name}' or '{settle}'")
    return missing


STATE_LAYERS = ("eyewhite_", "iris_", "eyelash_", "brow_", "mouth_", "face_")


def drawn(anim):
    """The layers of her states (STATE_LAYERS) that some state of her animation draws."""
    ex = anim["expressions"].values()
    eyes = {e[s] for e in ex for s in ("eyeL", "eyeR")}
    eyes |= {lid for lid, _ in anim["blink"]["once"] + anim["blink"]["twice"]} | {anim["change"]["pass"][0]}
    out = {f"{p}_{s}_{side}" for s in eyes for p in ("eyewhite", "iris", "eyelash") for side in "LR"}
    out |= {f"brow_{e['brows']}_{side}" for e in ex for side in "LR"}
    out |= {f"mouth_{m}" for m in {e["mouth"] for e in ex} | {m for m in anim["talk"]["mouths"] if m}}
    out |= {f"face_{e['face']}" for e in ex}
    return out


def turn_reach(anim):
    """How far her head turns, across and up-down, at most: her expressions' and looks' turns, and the glides between
    them (which stay between)."""
    turns = [e.get("turn", [0, 0]) for e in anim["expressions"].values()] + [l["turn"] for l in anim["looks"].values()]
    return max(abs(t[0]) for t in turns), max(abs(t[1]) for t in turns)


def compile_pack(anim):
    """The pack's texts: {"expressions": ..., "animation": ..., "faces": ...}, a line each."""
    ex = []
    for name, e in anim["expressions"].items():
        tx, ty = e.get("turn", [0, 0])
        ex.append(f"{name} {e['eyeL']} {e['eyeR']} {e['brows']} {e['mouth']} {e['face']} {1 if e.get('glances') else 0}"
                  f" {tx:g} {ty:g}")
    b, g, t, c = anim["blink"], anim["glance"], anim["talk"], anim["change"]
    lines = [
        "blink " + " ".join(f"{lid} {ms}" for lid, ms in b["once"]),
        "blink2 " + " ".join(f"{lid} {ms}" for lid, ms in b["twice"]),
        f"blink_every {b['every'][0]} {b['every'][1]} {b['double_in']}",
        f"dip {b['dip']['down']:g} {b['dip']['in']:g}",
    ]
    lines += [f"look {n} {l['gaze'][0]:g} {l['gaze'][1]:g} {l['turn'][0]:g} {l['turn'][1]:g}"
              for n, l in anim["looks"].items()]
    lines += [f"glance {g['look'][0]} {g['look'][1]} {g['rest'][0]} {g['rest'][1]} {g['after'][0]} {g['after'][1]}",
              f"talk {t['every'][0]} {t['every'][1]} " + " ".join(m if m else "-" for m in t["mouths"])]
    lines += [f"moment {n} {s if s else '-'} {ms}" for n, (s, ms) in anim["moments"].items()]
    lines += [f"ease {c['ease']:g}", f"pass {c['pass'][0]} {c['pass'][1]}", f"blush {c['blush']}", f"wear {c['wear']}"]
    # What an agent may choose (ADR-008): each expression with what it shows, a line each "face<TAB>name<TAB>when";
    # then where she can look, "look<TAB>name"
    faces = []
    for name, e in anim["expressions"].items():
        if not e.get("when"):
            continue
        when = e["when"]
        if name in anim["moments"]:
            settle = anim["moments"][name][0]
            when += f" (a moment, then {settle if settle else 'the face you had'})"
        faces.append(f"face\t{name}\t{when}")
    faces += [f"look\t{n}" for n in ["centre", *anim["looks"]]]
    return {"expressions": "\n".join(ex) + "\n", "animation": "\n".join(lines) + "\n", "faces": "\n".join(faces) + "\n"}


def parse(texts):
    """The pack's texts back into the animation's form (what the board reads)."""
    anim = {"expressions": {}, "moments": {}, "looks": {}, "blink": {"dip": {}}, "glance": {}, "talk": {}, "change": {}}
    for line in texts["expressions"].split("\n"):
        f = line.split()
        if len(f) >= 7:
            anim["expressions"][f[0]] = {"eyeL": f[1], "eyeR": f[2], "brows": f[3], "mouth": f[4], "face": f[5],
                                         "glances": f[6] == "1",
                                         "turn": [float(f[7]), float(f[8])] if len(f) >= 9 else [0, 0]}
    pairs = lambda w: [[w[i], int(w[i + 1])] for i in range(0, len(w), 2)]
    for line in texts.get("animation", "").split("\n"):
        f = line.split()
        if not f:
            continue
        k, w = f[0], f[1:]
        if k == "blink":
            anim["blink"]["once"] = pairs(w)
        elif k == "blink2":
            anim["blink"]["twice"] = pairs(w)
        elif k == "blink_every":
            anim["blink"]["every"], anim["blink"]["double_in"] = [int(w[0]), int(w[1])], int(w[2])
        elif k == "dip":
            anim["blink"]["dip"] = {"down": float(w[0]), "in": float(w[1])}
        elif k == "look":
            anim["looks"][w[0]] = {"gaze": [float(w[1]), float(w[2])], "turn": [float(w[3]), float(w[4])]}
        elif k == "glance":
            v = [int(x) for x in w]
            anim["glance"] = {"look": v[0:2], "rest": v[2:4], "after": v[4:6]}
        elif k == "talk":
            anim["talk"] = {"every": [int(w[0]), int(w[1])], "mouths": [None if m == "-" else m for m in w[2:]]}
        elif k == "moment":
            anim["moments"][w[0]] = [None if w[1] == "-" else w[1], int(w[2])]
        elif k == "ease":
            anim["change"]["ease"] = float(w[0])
        elif k == "pass":
            anim["change"]["pass"] = [w[0], int(w[1])]
        elif k == "blush":
            anim["change"]["blush"] = int(w[0])
        elif k == "wear":
            anim["change"]["wear"] = int(w[0])
    return anim


def main():
    name = sys.argv[1]
    anim = load(name)
    layers = json.loads((CHARACTERS / name / "layers" / "layers.json").read_text(encoding="utf-8"))["layers"]
    missing = check(anim, layers)
    texts = compile_pack(anim)
    assert _strip(parse(texts)) == _strip(copy.deepcopy(_roundtrip(anim))), "compile and parse disagree"
    offered = [l.split("\t")[1] for l in texts["faces"].splitlines() if l.startswith("face\t")]
    assert all(n in anim["expressions"] for n in offered), "her faces name an expression she lacks"
    if "--faces" in sys.argv:
        print(texts["faces"], end="")
        return
    print(texts["expressions"] + texts["animation"] + texts["faces"], end="")
    if missing:
        sys.exit("Her layer set lacks what her animation uses:\n  " + "\n  ".join(missing))


def _roundtrip(anim):
    """The animation as parse gives it back: every expression with a gaze and a turn; what each shows (when) is for
    agents, in the faces text, not for the board."""
    out = copy.deepcopy(anim)
    for e in out["expressions"].values():
        e.pop("when", None)
        e["glances"] = bool(e.get("glances"))
        e["turn"] = list(e.get("turn", [0, 0]))
    return out


if __name__ == "__main__":
    main()

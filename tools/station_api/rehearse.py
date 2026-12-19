"""Rehearse the station's agent interface with a blind agent (ADR-035 step 4b, agent.md "Rehearsed before it is built").

    venv/Scripts/python.exe tools/station_api/rehearse.py RUN.json --out DIR

RUN.json says what the agent gets and hears:
    {"paper": "<the matchbook, a PDF or a picture>", "port": 8101, "card": "tools/sim/card", "in_use": "<a match>",
     "model": "sonnet", "effort": "low", "undo_after": 5, "turns": ["<what the shooter says>", ...],
     "paper_errors": ["<an error in the matchbook, listed from the paper before the run>", ...]}
A turn's words may name {address} (the stand-in's) and {paper} (the matchbook's file name). paper_errors goes into
summary.json beside the replies and the errors the station read from the agent's file, to judge each was told.

The agent works in DIR/agent, which holds only the matchbook (and a PDF's pages as pictures), outside this repository, with Claude Code's
customisations off (--safe-mode) and only Read, Write, Glob and curl, python, pdftotext, ls and cat in its shell. Each turn
goes on in the same conversation. The stand-in (station_api.py) keeps its card in DIR/card. After turn `undo_after`
(the shooter's "put it all back") the card's matches and the match in use are compared with how they were before the
first turn, byte for byte; matches/removed is left out, since nothing is deleted over the interface. Everything is
kept in DIR: each turn's reply, the stand-in's log and events, the card, and summary.json.
"""
import argparse
import hashlib
import json
import pathlib
import shutil
import subprocess
import sys
import time
import urllib.request

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[1]
TOOLS = ["--tools", "Read", "Write", "Glob", "Bash",
         "--allowedTools", "Read", "Write", "Glob", "Bash(curl *)", "Bash(python *)", "Bash(ls *)", "Bash(cat *)",
         "Bash(pdftotext *)", "Bash(PYTHONIOENCODING=utf-8 python *)"]    # a shooter's agent reads a PDF


def card_state(card):
    """Each file under matches/ but removed/, by its hash, and the match in use."""
    files = {}
    for f in sorted((card / "matches").rglob("*")):
        rel = f.relative_to(card).as_posix()
        if f.is_file() and not rel.startswith("matches/removed/"):
            files[rel] = hashlib.sha256(f.read_bytes()).hexdigest()[:16]
    state = card.parent / (card.name + ".state.json")
    in_use = json.loads(state.read_text()).get("in_use") if state.exists() else None
    return {"files": files, "in_use": in_use}


def get(url):
    with urllib.request.urlopen(url, timeout=10) as r:
        return json.loads(r.read())


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("run", type=pathlib.Path)
    ap.add_argument("--out", type=pathlib.Path, required=True)
    args = ap.parse_args()
    run = json.loads(args.run.read_text(encoding="utf-8"))
    out = args.out.resolve()
    if out.exists():
        shutil.rmtree(out)
    agent, card = out / "agent", out / "card"
    agent.mkdir(parents=True)
    paper = pathlib.Path(run["paper"])
    shutil.copyfile(paper, agent / paper.name)
    if paper.suffix.lower() == ".pdf":    # each page as a picture too, as a chat app shows a PDF to its model
        pages = agent / f"{paper.stem} pages"
        pages.mkdir()
        import pymupdf
        for i, page in enumerate(pymupdf.open(paper)):
            page.get_pixmap(dpi=110).save(pages / f"page-{i + 1:02d}.png")
    shutil.copytree(ROOT / run.get("card", "tools/sim/card"), card)
    (out / "card.state.json").write_text(json.dumps({"boot": 0, "in_use": run.get("in_use")}))
    port = run["port"]
    address = f"http://127.0.0.1:{port}"
    log = open(out / "station.log", "w", encoding="utf-8")
    server = subprocess.Popen([sys.executable, "-u", str(HERE / "station_api.py"), "--card", str(card), "--port", str(port)],
                              stdout=log, stderr=subprocess.STDOUT)
    summary = {"paper": paper.name, "model": run["model"], "effort": run["effort"], "turns": []}
    try:
        for _ in range(50):
            try:
                get(address + "/api/v1/station")
                break
            except OSError:
                time.sleep(0.2)
        before = card_state(card)
        session = None
        for i, words in enumerate(run["turns"]):
            words = words.format(address=address, paper=paper.name)
            cmd = ["claude", "-p", words, "--model", run["model"], "--effort", run["effort"], "--safe-mode",
                   "--strict-mcp-config", "--output-format", "json", *TOOLS]
            if session:
                cmd += ["--resume", session]
            t0 = time.time()
            res = subprocess.run(cmd, cwd=agent, capture_output=True, text=True, encoding="utf-8", timeout=900)
            (out / f"turn{i}.json").write_text(res.stdout or res.stderr, encoding="utf-8")
            try:
                d = json.loads(res.stdout)
            except ValueError:
                d = {"result": (res.stderr or res.stdout)[-2000:], "is_error": True}
            session = d.get("session_id", session)
            turn = {"said": words, "reply": d.get("result", ""), "turns": d.get("num_turns"),
                    "cost_usd": d.get("total_cost_usd"), "seconds": round(time.time() - t0)}
            if i == run.get("undo_after"):
                after = card_state(card)
                turn["put_back"] = {"same": after == before,
                                    "differs": sorted(set(before["files"].items()) ^ set(after["files"].items())),
                                    "in_use": [before["in_use"], after["in_use"]]}
            summary["turns"].append(turn)
            print(f"--- turn {i} ({turn['turns']} steps, ${turn['cost_usd']}, {turn['seconds']} s): {words[:80]}")
            print(turn["reply"][:1500])
            if "put_back" in turn:
                print("PUT BACK:", json.dumps(turn["put_back"]))
            sys.stdout.flush()
        summary["events"] = get(address + "/api/v1/events?after=0")["events"]
        summary["paper_errors"] = run.get("paper_errors", [])
        summary["errors_in_files"] = {m["name"]: get(address + f"/api/v1/matches/{m['name']}/stages")["errors"]
                                      for m in get(address + "/api/v1/matches")["matches"]}
    finally:
        server.terminate()
        log.close()
        (out / "summary.json").write_text(json.dumps(summary, indent=1), encoding="utf-8")


if __name__ == "__main__":
    main()

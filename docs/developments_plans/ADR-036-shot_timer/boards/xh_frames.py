"""Her face moving, frame by frame, by XiaomanHID's own clock and composer (its tools/face_bake/animate.py), for
her_motion.py. Run with XiaomanHID's Python, which has what its tools need; her_motion.py starts it:

    <XiaomanHID>/venv/Scripts/python.exe xh_frames.py <job.json>

The job: {"xiaoman": its checkout, "girl": claude|deepseek, "layout": portrait, "fps": 20, "seed": 1,
"script": animate.py's script ([seconds, "express"|"look", ...]), "expressions": the timer's own expressions, each as
the seed of each part (as animation.json writes them), "out": a folder}. Writes out/0000.png, out/0001.png, ..."""
import json
import pathlib
import sys

job = json.loads(pathlib.Path(sys.argv[1]).read_text(encoding="utf-8"))
FACE_BAKE = pathlib.Path(job["xiaoman"]) / "tools" / "face_bake"
sys.path.insert(0, str(FACE_BAKE))
import animate                                                                  # noqa: E402

sim = animate.Sim(FACE_BAKE / "board" / f"{job['girl']}.bin", job.get("layout", "portrait"), job.get("seed", 1))
for name, e in job.get("expressions", {}).items():
    sim.ex[name] = dict({"glances": False, "turn": [0, 0]}, **e, name=name)
out = pathlib.Path(job["out"])
out.mkdir(parents=True, exist_ok=True)
for i, f in enumerate(animate.run(sim, job["script"], job.get("fps", 20))):
    f.save(out / f"{i:04d}.png")

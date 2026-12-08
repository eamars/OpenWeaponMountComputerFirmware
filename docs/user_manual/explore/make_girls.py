"""The girls for the themed boards, from the local image service (ComfyUI on :8191, one character route each).

    venv/Scripts/python docs/user_manual/explore/make_girls.py claude|deepseek [pose ...]

Writes art/<girl>_<pose>_<n>.png: three of each pose, to pick from. Only the picks girl_boards.py names are kept in
git, at half size (448 x 576); delete the rest once picked."""
import json
import pathlib
import sys
import time
import urllib.request

API = "http://127.0.0.1:8191"
ART = pathlib.Path(__file__).parent / "art"
PLAIN = ", simple background, white background"

GIRLS = {
    # Claude娘, "ors scholar"
    "claude": {
        "workflow": "claude-girl-anima-turbo",
        "identity": "masterpiece, best quality, ors scholar, 1girl, solo, adult, orange hair, very long hair, "
                    "orange eyes, hair flower, orange flower, black hair bow, white dress, black corset, "
                    "white capelet, gold chain, ",
        "poses": {
            "explain": "upper body, index finger raised, explaining, smile, looking at viewer",
            "wink": "cowboy shot, one eye closed, waving, open mouth, happy, looking at viewer",
        },
    },
    # DeepSeek's whale girl (大肥鱼), the navy maid
    "deepseek": {
        "workflow": "deepseek-whale-girl-anima-turbo",
        "identity": "masterpiece, best quality, deepseek_whale_girl_zipzippipe, 1girl, solo, adult, blue hair, "
                    "very long hair, gradient blue hair, whale fin ears, blue hair bows, ahoge, blue eyes, "
                    "deepseek_maid_outfit_zipzippipe, maid, maid headdress, white apron, navy blue dress, ",
        "poses": {
            "explain": "upper body, pointing to the side, index finger raised, smile, looking at viewer",
            "wink": "cowboy shot, one eye closed, waving, open mouth, happy, cetacean tail, looking at viewer",
        },
    },
}


def call(path, body=None):
    data = json.dumps(body).encode() if body is not None else None
    req = urllib.request.Request(API + path, data=data, headers={"Content-Type": "application/json"})
    with urllib.request.urlopen(req, timeout=60) as r:
        return json.load(r)


def main():
    girl = GIRLS[sys.argv[1]]
    poses = sys.argv[2:] or list(girl["poses"])
    ART.mkdir(exist_ok=True)
    for pose in poses:
        prompt = girl["identity"] + girl["poses"][pose] + PLAIN
        job = call("/project/generate", {"workflow": girl["workflow"],
                                         "parameters": {"prompt": prompt, "batch_size": 3, "seed": 20261208}})
        while True:
            state = call(job["job_url"])
            if state.get("state") in ("succeeded", "failed"):
                break
            time.sleep(2)
        if state["state"] != "succeeded":
            raise SystemExit(f"{pose}: {json.dumps(state)[:600]}")
        for i, out in enumerate(state["outputs"]):
            path = ART / f"{sys.argv[1]}_{pose}_{i}.png"
            path.write_bytes(urllib.request.urlopen(API + out["url"], timeout=60).read())
            print(path)


if __name__ == "__main__":
    main()

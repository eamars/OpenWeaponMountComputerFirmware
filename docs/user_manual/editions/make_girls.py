"""The girls for the themed boards, from the local image service (ComfyUI on :8191).

    venv/Scripts/python docs/user_manual/editions/make_girls.py claude|deepseek [pose ...]
    venv/Scripts/python docs/user_manual/editions/make_girls.py claude|deepseek --mood focus|worried|cheer|teach
    venv/Scripts/python docs/user_manual/editions/make_girls.py --extend art/<name>.png [left top right]
    venv/Scripts/python docs/user_manual/editions/make_girls.py --faces <XiaomanHID checkout>
    venv/Scripts/python docs/user_manual/editions/make_girls.py claude|deepseek --rail [sky|glasses|cut <png>]
    venv/Scripts/python docs/user_manual/editions/make_girls.py claude|deepseek --boot <png>
    venv/Scripts/python docs/user_manual/editions/make_girls.py deepseek --band <png>

A pose is drawn new by her character route (Anima Turbo with her LoRA): art/<girl>_<pose>_<n>.png. A mood is her
explaining picture (art/<girl>_explain_2.png) edited by Qwen-Image's edit route, so her face, outfit and style stay
those of the boards: art/<girl>_<mood>_<n>.png. Three of each, to pick from; keep the pick at half size and delete
the rest.

A board cuts her out as a sticker: everything near white joined to the edge goes, and she is kept from the top down
to her gesture (girl_boards.KEEP). So nothing of her may touch the picture's top or sides, or the sticker ends in a
straight cut: --extend grows a picture by Qwen's extend (default 128 px on top and 192 px each side) on the same
white. Anything white she holds (a whiteboard) needs a closed frame and a grey face, or it is cut out too.

--faces cuts her round faces (art/faces/<girl>_<expression>.png, 512 px, still on their white paper) from the
expression set of XiaomanHID, the owner's desktop companion with the same two girls
(tools/face_bake/characters/<girl>/seeds): the station says its one-line words beside her smile (ADR-035). The
timer shows her face moving instead, by XiaomanHID's own engine (ADR-036, boards/her_motion.py).

--rail is her picture for the station's rail (ADR-035), a tall window into her world: three scenes drawn by her
character route (art/<girl>_scene_<n>.png); `sky` grows the pick's sky upwards by Qwen's extend, so her face can sit
low; `glasses` puts proper eye protection on her (a tinted wraparound shield, never reading glasses); `cut` cuts the pick to the rail's shape (RAIL_CUT: her face between the fourth action and the status lines) as
art/<girl>_rail.jpg.

--boot is her picture for the station's boot screen (ADR-035, 35.23): the wide scene her band was cut from, given as
<png>, grown downwards by Qwen's extend, so her head stays where the band shows it. The pick is cut to 2240 x 784 from
the band's own top edge, as art/<girl>_boot.jpg.

--band grows that wide scene to the left (BAND_LEFT), so the station's band (ADR-035, 35.21) can show it smaller, her whole
face above the band's fading foot. Her moods keep their own pictures, joined to the new part over 200 px of its hills; each
is cut to 2064 x 256 from the top, as art/<girl>_band.jpg, _band_sent.jpg and _band_worried.jpg."""
import json
import pathlib
import sys
import time
import urllib.request
import uuid

API = "http://127.0.0.1:8191"
ART = pathlib.Path(__file__).parent / "art"
PLAIN = ", simple background, white background"
SEEDS = (20261201, 20261202, 20261203)
KEEP_SAME = (" Keep her face, hair, outfit, the art style and line work, the colours, the framing and the plain white "
             "background the same.")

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

# Each mood as an edit of her explaining picture. Her gesture must sit high, at her chest or above, or the sticker's
# fade takes it.
MOODS = {
    "focus": "Change her expression to calm concentration: eyes looking down at her hands, closed mouth, a slight "
             "serious frown. Change her arms so she holds an open round brass pocket compass just below her chin, its "
             "needle visible, and studies it.",
    "worried": "Change her expression to worried and apologetic: eyebrows raised and drawn together, a small nervous "
               "smile, a small sweat drop by her head. Change her arms so both hands are held together in front of "
               "her chest.",
    "cheer": "Change her expression to delighted: eyes bright, an open-mouthed happy smile. Change her arms: one hand "
             "is raised in a fist pump beside her shoulder, and her other hand is lowered away from her face, resting "
             "at her waist.",
    "teach": "Give her a pair of thin round glasses. Change her pose so she points with a slim wooden pointer stick at "
             "a small whiteboard beside her, with a complete wooden frame on all four sides, a very light grey "
             "surface and a simple line chart drawn on it, no writing. Her expression is calm and confident, a slight "
             "smile.",
}


# The case study's pictures (docs/user_manual/case_studies), as edits of her explaining picture: Claude-chan the
# spotter with the hand unit, DeepSeek-chan the shooter with the gun unit on her rifle. The character route draws a
# sporting rifle pointed sideways; the edit route a bolt rifle held safely, muzzle up unless she is aiming downrange
MOODS.update({
    "binoculars": "Change her pose so she holds a pair of black binoculars up to her eyes with both hands and looks "
                  "through them into the distance, a small smile.",
    "sight": "Change her pose so she holds a small black handheld device, the size of a phone, flat in both hands "
             "just below her chin, screen up, and looks along its top edge into the distance with one eye closed, "
             "concentrating.",
    "kestrel": "Change her pose so she holds up a small handheld weather meter, a slim device with a little round fan "
               "on top, in one raised hand above her shoulder into the wind, looking up at it, her hair blowing to "
               "one side, a cheerful smile.",
    "tap": "Change her pose so she holds a small black handheld device, the size of a phone, in one hand at chest "
           "height and taps its screen with the index finger of her other hand, smiling at the viewer.",
    "rifle_up": "Change her pose so she holds a long black bolt-action precision rifle with a scope and a bipod "
                "upright in front of her body with both hands, the muzzle pointing straight up above her head, her "
                "fingers away from the trigger. Calm, confident smile.",
    "rifle_screen": "Change her pose so she holds a long black bolt-action precision rifle with a scope upright "
                    "against her shoulder, muzzle pointing straight up, and looks down with a small smile at a small "
                    "black screen mounted on the side of the rifle, her fingers away from the trigger.",
    "aim": "Change her pose so she aims a long black bolt-action precision rifle with a scope towards the right side "
           "of the picture, the rifle level, her cheek on the stock and one eye at the scope, both hands on the "
           "stock, focused.",
})

# The planning station's and the shot timer's boards (ADR-035, ADR-036): her with each device
MOODS.update({
    "tablet": "Change her pose so she holds a small black tablet computer with a short keyboard below its screen in "
              "both hands at chest height, turned a little towards the viewer, and smiles at the viewer.",
    "stopwatch": "Change her pose so she holds a round black stopwatch up beside her cheek in one hand, her thumb on "
                 "its top button, and winks at the viewer with a playful smile.",
})


# The station's rail (ADR-035): her world, its sky grown upwards, and where the rail is cut from it
RAIL_SCENES = {
    # on a range in her own world, ear protection and shooting glasses on, looking left: the rail stands on the
    # right (35.18), so she looks at the page, as a spotter watches the shooter's work
    "claude": "cowboy shot, standing, wearing orange over-ear ear protection headphones, wearing clear safety glasses, "
              "looking to the left, three-quarter view, gentle smile, at an outdoor rifle range, a black bolt-action "
              "precision rifle with a scope resting on a wooden shooting bench beside her, small steel targets far "
              "away on a green hillside, orange flowers along the range, falling orange petals, warm golden afternoon "
              "light, cream and peach sky, soft pastel colours, bright, high key, headroom, scenery above her",
    "deepseek": "cowboy shot, standing, wearing navy blue over-ear ear protection headphones, wearing clear safety "
                "glasses, looking to the left, three-quarter view, smile, at a seaside rifle range on a grassy cliff, "
                "a black bolt-action precision rifle with a scope and a bipod resting on a shooting mat beside her, "
                "small steel targets far away along the shore, the bright turquoise ocean behind, two whales breaching "
                "in the sea, sea spray, soft pastel colours, bright, high key, headroom, scenery above her",
}
RAIL_SKY = {
    "claude": ("more of the warm golden evening sky above the range, soft peach clouds, orange petals drifting in the "
               "air, the same art style and colours", 640),
    "deepseek": ("more of the bright blue summer sky above the sea, soft white clouds, a few seabirds, the same art "
                 "style and colours", 384),
}
# Eye protection, never reading glasses: a wraparound shield, tinted, her eyes still seen through it
RAIL_GLASSES = {
    "claude": "amber orange tinted",
    "deepseek": "light ice blue tinted",
}
GLASSES = ("Replace her glasses with sporty wraparound shooting safety glasses: one single curved {tint} lens shield "
           "across both eyes that wraps around to the sides of her face, side shields, a thin black sporty frame along "
           "the top, black arms over her ears under the ear protection. No round frames, no reading glasses. Her eyes "
           "and expression stay clearly visible through the tinted lens. Keep her face, hair, ear protection, outfit, "
           "pose, the background, the art style and the colours the same.")
# Her rail as the stage stands (a proposal on the canvas): the same picture, only her face and a hand changed
RAIL_MOODS = {
    "sent": "Change her expression to a bright happy open-mouthed smile, eyes closed in delight. Raise one hand close "
            "beside her cheek in a thumbs-up, the thumb at the height of her eyes, the hand touching her hair. Keep her shooting glasses, ear protection, face, hair, outfit, the background, the art style "
            "and the colours the same.",
    "worried": "Change her expression to worried: eyebrows raised and drawn together, a small unsure frown, a small "
               "sweat drop by her head. Raise one hand to touch the side of her ear protection, at the height of "
               "her eyes, as if listening hard. Keep her shooting glasses, ear protection, face, hair, outfit, the background, the art style and "
               "the colours the same.",
}
RAIL_CUT = {"claude": (245, 71, 400), "deepseek": (255, 255, 420)}   # her eyes just under the fourth action      # left, top, width in the grown pick; 224:704


# The station's boot screen (ADR-035, 35.23): how far her band's scene is grown downwards, and what is there
BOOT_BELOW = {
    "claude": (376, "the rest of the picture below: the skirt of her white dress and her long orange hair to her "
                    "thighs, the wooden shelter's railing and plank floor, orange flowers and grass along the range, no "
                    "other people, no weapons, the same warm evening light, the same art style and colours"),
    "deepseek": (336, "the rest of the picture below: the skirt of her navy maid dress with its white apron and her "
                      "long blue hair to her thighs, the wooden railing's posts, grassy cliff top, the turquoise sea "
                      "and beach below, no other people, no weapons, the same bright light, the same art style and "
                      "colours"),
}


# Her band's scene (ADR-035, 35.21): how far it is grown to the left, and what is there
BAND_LEFT = {
    "deepseek": (512, "the same seaside landscape going on to the left: green grassy hills and blue mountains behind them, a "
                      "sandy bay, white summer clouds in a blue sky, the dark wooden edge of the shelter's roof along the "
                      "top, no people, no animals, no buildings, the same art style, line work and colours"),
}


def band(name, png):
    left, prompt = BAND_LEFT[name]
    source = upload(png)
    for i, seed in enumerate((20261223, 20261224)):         # a minute each
        run("qwen-image-2.1-edit", {"prompt": prompt, "extend": {"left": left, "top": 0, "right": 0, "bottom": 0},
                                    "seed": seed, "input_image": source}, png.with_name(f"{name}_band{i}"))


def boot(name, png):
    down, prompt = BOOT_BELOW[name]
    source = upload(png)
    for i, seed in enumerate(SEEDS[:2]):        # some 4 minutes each at this size
        run("qwen-image-2.1-edit", {"prompt": prompt, "extend": {"left": 0, "top": 0, "right": 0, "bottom": down},
                                    "seed": seed, "input_image": source}, png.with_name(f"{name}_boot{i}"))


def rail(name, args):
    girl = GIRLS[name]
    if not args:
        run(girl["workflow"], {"prompt": girl["identity"] + RAIL_SCENES[name], "batch_size": 3, "seed": 20261220,
                               "width": 704, "height": 1536}, ART / f"{name}_scene")
    elif args[0] == "sky":
        prompt, top = RAIL_SKY[name]
        png = pathlib.Path(args[1])
        for i, seed in enumerate(SEEDS[:2]):
            run("qwen-image-2.1-edit", {"prompt": prompt, "extend": {"left": 0, "top": top, "right": 0},
                                        "seed": seed, "input_image": upload(png)}, png.with_name(f"{png.stem}_sky{i}"))
    elif args[0] == "glasses":
        png = pathlib.Path(args[1])
        prompt = GLASSES.format(tint=RAIL_GLASSES[name])
        for i, seed in enumerate(SEEDS):
            run("qwen-image-2.1-edit", {"prompt": prompt, "seed": seed, "input_image": upload(png)},
                png.with_name(f"{png.stem}_eyes{i}"))
    elif args[0] == "mood":
        png = pathlib.Path(args[2])
        for i, seed in enumerate(SEEDS):
            run("qwen-image-2.1-edit", {"prompt": RAIL_MOODS[args[1]], "seed": seed, "input_image": upload(png)},
                png.with_name(f"{name}_rail_{args[1]}{i}"))
    elif args[0] == "cut":
        from PIL import Image
        left, top, width = RAIL_CUT[name]
        img = Image.open(args[1]).convert("RGB").crop((left, top, left + width, top + round(width * 704 / 224)))
        out = ART / (f"{name}_rail_{args[2]}.jpg" if len(args) > 2 else f"{name}_rail.jpg")   # a mood's own
        img.resize((448, 1408), Image.LANCZOS).save(out, quality=92)
        print(out)


def call(path, body=None):
    data = json.dumps(body).encode() if body is not None else None
    req = urllib.request.Request(API + path, data=data, headers={"Content-Type": "application/json"})
    with urllib.request.urlopen(req, timeout=60) as r:
        return json.load(r)


def upload(png):
    """The picture into the service's inputs; its name there."""
    b = "----" + uuid.uuid4().hex
    body = (f"--{b}\r\nContent-Disposition: form-data; name=\"type\"\r\n\r\ninput\r\n"
            f"--{b}\r\nContent-Disposition: form-data; name=\"image\"; filename=\"{png.name}\"\r\n"
            f"Content-Type: image/png\r\n\r\n").encode() + png.read_bytes() + f"\r\n--{b}--\r\n".encode()
    req = urllib.request.Request(API + "/upload/image", data=body,
                                 headers={"Content-Type": f"multipart/form-data; boundary={b}"})
    with urllib.request.urlopen(req, timeout=60) as r:
        got = json.load(r)
    return (got["subfolder"] + "/" if got.get("subfolder") else "") + got["name"]


def run(workflow, parameters, out):
    """One job; its pictures written as <out>_<n>.png."""
    job = call("/project/generate", {"workflow": workflow, "parameters": parameters})
    while True:
        state = call(job["job_url"])
        if state.get("state") in ("succeeded", "failed"):
            break
        time.sleep(2)
    if state["state"] != "succeeded":
        raise SystemExit(f"{out.name}: {json.dumps(state)[:600]}")
    for i, o in enumerate(state["outputs"]):
        path = out.with_name(f"{out.name}_{i}.png")
        path.write_bytes(urllib.request.urlopen(API + o["url"], timeout=60).read())
        print(path)


# Her head in her expression set's square pictures: its centre and side, as parts of the picture's side
FACES = {"claude": (0.5, 0.36, 0.66), "deepseek": (0.5, 0.36, 0.62)}
EXPRESSIONS = ("smile", "happy", "closed")


def faces(xiaoman):
    from PIL import Image
    (ART / "faces").mkdir(parents=True, exist_ok=True)
    for girl, (cx, cy, side) in FACES.items():
        for e in EXPRESSIONS:
            img = Image.open(pathlib.Path(xiaoman) / "tools" / "face_bake" / "characters" / girl / "seeds" / f"{e}.png")
            n = img.width
            x, y, s = (cx - side / 2) * n, (cy - side / 2) * n, side * n
            out = ART / "faces" / f"{girl}_{e}.png"
            img.convert("RGB").crop((round(x), round(y), round(x + s), round(y + s))).resize(
                (512, 512), Image.LANCZOS).save(out, optimize=True)
            print(out)


def main():
    args = sys.argv[1:]
    if args[0] == "--faces":
        return faces(args[1])
    if args[0] == "--extend":
        png = pathlib.Path(args[1])
        left, top, right = (int(v) for v in args[2:5]) if len(args) >= 5 else (192, 128, 192)
        run("qwen-image-2.1-edit", {"prompt": "the rest of her hair, her clothes and anything she holds, on the same "
                                              "plain white background",
                                    "extend": {"left": left, "top": top, "right": right}, "seed": SEEDS[0],
                                    "input_image": upload(png)}, png.with_name(png.stem + "_wide"))
        return
    name, girl = args[0], GIRLS[args[0]]
    ART.mkdir(exist_ok=True)
    if args[1:2] == ["--rail"]:
        return rail(name, args[2:])
    if args[1:2] == ["--band"]:
        return band(name, pathlib.Path(args[2]))
    if args[1:2] == ["--boot"]:
        return boot(name, pathlib.Path(args[2]))
    if args[1:2] == ["--mood"]:
        mood = args[2]
        source = upload(ART / f"{name}_explain_2.png")
        for i, seed in enumerate(SEEDS):
            run("qwen-image-2.1-edit", {"prompt": MOODS[mood] + KEEP_SAME, "seed": seed, "input_image": source},
                ART / f"{name}_{mood}_s{i}")
        return
    for pose in args[1:] or list(girl["poses"]):
        prompt = girl["identity"] + girl["poses"][pose] + PLAIN
        run(girl["workflow"], {"prompt": prompt, "batch_size": 3, "seed": 20261208}, ART / f"{name}_{pose}")


if __name__ == "__main__":
    main()

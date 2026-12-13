"""The comic's pictures, from the local image service (ComfyUI on :8191), by make_girls.py's calls.

    venv/Scripts/python docs/user_manual/comic/comic_art.py <name> [<name> ...]
    venv/Scripts/python docs/user_manual/comic/comic_art.py stage
    venv/Scripts/python docs/user_manual/comic/comic_art.py behind low_left|low_right|high_left|high_right ...

A scene (SCENES) is drawn by the general anime model with nobody in it: art/<name>_<n>.png, three to pick from. A
shot (SHOTS) is her explaining picture (editions/art/<girl>_explain_2.png) edited by Qwen-Image's edit route, so her
face, outfit and style stay those of the boards: art/<name>_s<i>_0.png. Keep the pick as art/<name>.png (a
scene or a close-up that fills a panel as art/<name>.jpg, it needs no transparency) and delete
the rest. A panel puts one or two of them together; nothing here draws both girls in one picture, which the edit
route cannot do from one reference."""
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "editions"))
import make_girls as mg                                                             # noqa: E402

ART = HERE / "art"
SCENE_STYLE = ("anime background art, scenery, no humans, detailed, soft morning light, clean line art, "
               "pastel colours, ")

# As make_girls' KEEP_SAME, less the framing: a shot may come closer than her explaining picture
KEEP = (" Keep her face, hair, outfit, the art style and line work, the colours and the plain white background the "
        "same.")

SCENES = {
    # The range, wide: the barricade in front, the two plates far off on the slope
    "range_wide": ("a long-range rifle range in a wide green grassy valley, a tall wooden barricade wall with square "
                   "ports in the foreground on a gravel firing line, two small white round steel targets on posts far "
                   "away on a hillside, a red wind flag on a pole, mountains, blue sky with light clouds"),
    # Behind the line: where the squad waits, the rifles in the rack
    "behind_line": ("the waiting area behind the firing line of a rifle range, a wooden rifle rack holding several "
                    "black bolt-action rifles upright, a small canopy tent, folding chairs, a table with ear "
                    "protection and water bottles, grass, mountains behind, blue sky"),
    # At the barricade: its ports up close, for the run's small panels
    "barricade_close": ("close view of a tall wooden barricade wall at a rifle range, rough planks, square shooting "
                        "ports at different heights, gravel on the ground, grass, a long green valley beyond, blue sky"),
    # The steel downrange, close
    "steel_plate": ("a single round white painted steel target plate hanging on chains from a metal frame on a grassy "
                    "hillside, seen up close, splashes of grey lead on the white paint, morning light, blue sky"),
}

SHOTS = {
    # Page 3: the gust, her eye at the scope
    "deepseek_gust": ("deepseek", "Change the picture into a close-up of her face in three-quarter view looking to "
                                  "the right, her right eye at the eyepiece of a black rifle scope that comes into the "
                                  "picture from the lower right, her other eye narrowed, a calm focused expression, "
                                  "closed mouth, her hair and the ribbons blown to the left by a strong wind."),
    # Page 1: the brief, read aloud
    "claude_brief": ("claude", "Change her pose so she holds a single sheet of white paper with printed lines in both "
                               "hands at chest height and reads it aloud, mouth open as she talks, eyes on the paper."),
    # Page 3: watching the run, tense
    "claude_watch": ("claude", "Change her pose so both hands are clasped tightly together under her chin, and she "
                               "looks to the right into the distance, anxious, lips pressed together, eyebrows raised."),
    # Page 4: after the run, kind
    "claude_kind": ("claude", "Change her pose so she gives a gentle thumbs up with one hand at chest height, her other "
                              "hand lowered, and smiles kindly with her eyes softly closed, her head tilted a little."),
    # Page 2: dialling A
    "deepseek_dial": ("deepseek", "Change the picture into a close-up of her face and hands: with two fingers she turns "
                                  "the top knob of a black rifle scope that crosses the lower part of the picture "
                                  "from left to right, and she looks down at the knob, concentrating, a small smile."),
    # Page 4: the last breath before the last shot
    "deepseek_breath": ("deepseek", "Change the picture into a close-up of her face with her eyes closed, calm and "
                                    "still, lips gently closed, as if holding her breath, her hair falling softly."),
    # Page 4: nine for ten
    "deepseek_pout": ("deepseek", "Change her expression to a pout: cheeks puffed out, lips pushed forward, eyebrows "
                                  "drawn together, a small tear at the corner of one eye, and both hands in small "
                                  "fists in front of her chest."),
}


# From behind the shooter: props.py's sketch (the barricade to the rules, a mannequin at the position, her reference
# on the right) redrawn as the scene, her in the mannequin's place
BEHIND = ("The left part of this picture is a rough sketch for a manga panel; the narrow right part is a character "
          "reference. Redraw the left part as a finished, detailed anime illustration in the art style of the "
          "reference: a sunny rifle range seen from behind a girl at a tall stepped wooden barricade. The girl is the "
          "one in the reference, with the same long blue hair, whale fin ears, maid headdress and navy maid dress, "
          "seen from behind, {pose}, aiming a black bolt-action rifle with a scope whose fore-end rests on the "
          "barricade's step, the muzzle pointing away from the viewer towards the two small white steel targets far "
          "away on the hill. Keep the barricade's stepped outline, the camera and where everything is exactly as in "
          "the sketch. Keep the right part unchanged.")
POSES = {"low_left": "kneeling at the barricade's low step on the left", "high_left": "standing at its high step on "
         "the left", "high_right": "standing at its high step on the right", "low_right": "kneeling at its low step on "
         "the right"}


STAGE = ("This picture is a rough sketch for a manga panel. Redraw it as a finished, detailed anime background "
         "painting of a sunny rifle range, no people: a tall stepped wooden barricade of rough planks on a gravel firing "
         "line, a wide green grassy valley behind it, two small white round steel targets on posts far away on the "
         "slope, a red wind flag on a pole at the side, hills and a blue sky with soft clouds. Keep the barricade's "
         "stepped outline, the camera and where everything is exactly as in the sketch.")


def stage():
    source = mg.upload(ART / "sketch_stage.png")
    for i, seed in enumerate(mg.SEEDS):
        mg.run("qwen-image-2.1-edit", {"prompt": STAGE, "seed": seed, "input_image": source}, ART / f"stage_s{i}")


def behind(position):
    source = mg.upload(ART / f"sketch_{position}.png")
    for i, seed in enumerate(mg.SEEDS[:2]):
        mg.run("qwen-image-2.1-edit", {"prompt": BEHIND.format(pose=POSES[position]), "seed": seed,
                                       "input_image": source}, ART / f"behind_{position}_s{i}")


def main():
    ART.mkdir(exist_ok=True)
    if sys.argv[1:2] == ["stage"]:
        stage()
        return
    if sys.argv[1:2] == ["behind"]:
        for position in sys.argv[2:]:
            behind(position)
        return
    for name in sys.argv[1:]:
        if name in SCENES:
            mg.run("anima-turbo-v1-1", {"prompt": SCENE_STYLE + SCENES[name], "width": 1472, "height": 960,
                                        "batch_size": 3, "seed": 20261213}, ART / name)
        else:
            girl, change = SHOTS[name]
            source = mg.upload(mg.ART / f"{girl}_explain_2.png")
            for i, seed in enumerate(mg.SEEDS):
                mg.run("qwen-image-2.1-edit", {"prompt": change + KEEP, "seed": seed, "input_image": source},
                       ART / f"{name}_s{i}")


if __name__ == "__main__":
    main()

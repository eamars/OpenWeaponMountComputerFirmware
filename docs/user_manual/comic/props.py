"""The comic's props, drawn by hand to the 2024 PRS rules, as sketches for the image service to finish.

    venv/Scripts/python docs/user_manual/comic/props.py

behind(position): the view from behind the shooter at the barricade, as the case study draws the barricade (66 in
wide, the low positions at 29 in, the high ones at 49 in, each 12 in wide, the top 6 in above them), with A and B far
off on the hill and a grey mannequin at the position, the rifle on the barricade; beside it, a strip with her
reference picture. comic_art.py hands it to Qwen's edit route to redraw as the scene, her in the mannequin's place."""
import pathlib
import sys

from PIL import Image, ImageDraw

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "editions"))
import girl_boards as gb                                                            # noqa: E402

ART = HERE / "art"
SCENE_W, H, STRIP_W = 1024, 768, 256
K = 8.0                                 # px an inch at the barricade
GROUND = 690                            # the barricade's foot
GX = (SCENE_W - 66 * K) / 2             # its left edge
W, LOW, HIGH, TOP, STEP, MID = 66, 29, 49, 55, 12, 18
HORIZON = 200

# Each position: where on the barricade the rifle rests (inches from its left edge, and up), and whether she kneels
POSITIONS = {
    "low_left": (STEP * 0.5, LOW, True),
    "high_left": (STEP * 1.5, HIGH, False),
    "high_right": (2.5 * STEP + MID, HIGH, False),
    "low_right": (3.5 * STEP + MID, LOW, True),
}


def at(x_in, y_in):
    return GX + x_in * K, GROUND - y_in * K


def scene(position):
    img = Image.new("RGB", (SCENE_W, H), "#bfe3f7")
    d = ImageDraw.Draw(img)
    for y in range(HORIZON):                                    # the sky, paler at the horizon
        t = y / HORIZON
        d.line([(0, y), (SCENE_W, y)], fill=(int(120 + 100 * t), int(190 + 45 * t), int(240 + 10 * t)))
    d.polygon([(0, HORIZON + 10), (180, HORIZON - 60), (420, HORIZON - 10), (650, HORIZON - 80), (1024, HORIZON - 20),
               (1024, HORIZON + 10)], fill="#7fae8a")           # far hills
    d.rectangle([0, HORIZON, SCENE_W, H], fill="#9ccf6b")       # the valley floor
    d.rectangle([0, GROUND - 6, SCENE_W, H], fill="#c9b99a")    # the gravel at the firing line
    # A and B, far off on the slope, small, B a little right of A and smaller
    for cx, cy, r in ((486, HORIZON + 14, 7), (522, HORIZON + 6, 5)):
        d.line([(cx, cy + r), (cx, cy + r + 9)], fill="#555", width=2)
        d.ellipse([cx - r, cy - r, cx + r, cy + r], fill="#ffffff", outline="#666")
    # The barricade from behind: its stepped outline, planks, its thickness on the right
    pts = [(0, 0), (0, LOW), (STEP, LOW), (STEP, HIGH), (2 * STEP, HIGH), (2 * STEP, TOP), (2 * STEP + MID, TOP),
           (2 * STEP + MID, HIGH), (3 * STEP + MID, HIGH), (3 * STEP + MID, LOW), (W, LOW), (W, 0)]
    poly = [at(x, y) for x, y in pts]
    side = [(x + 22, y - 10) for x, y in poly]
    d.polygon(side, fill="#6b4f36")
    d.polygon(poly, fill="#a77d55", outline="#4a3424")
    for i in range(1, 11):                                      # planks
        x = GX + i * W * K / 11
        d.line([(x, GROUND), (x, GROUND - LOW * K if (x < at(STEP, 0)[0] or x > at(3 * STEP + MID, 0)[0])
                                else GROUND - (HIGH if (x < at(2 * STEP, 0)[0] or x > at(2 * STEP + MID, 0)[0])
                                               else TOP) * K)], fill="#7d5a3c", width=2)
    if position is None:                                        # the stage alone, nobody at it
        return img
    # The mannequin at the position, from behind, the rifle on the barricade, pointing downrange
    rx, ry, kneel = POSITIONS[position]
    px, py = at(rx, ry)
    grey, dark = "#8c8c94", "#26262b"
    shoulder_y = py + 18
    body_x = px - 40
    head_r = 34
    d.ellipse([body_x - head_r, shoulder_y - 2 * head_r - 6, body_x + head_r, shoulder_y - 6], fill=grey)
    d.polygon([(body_x - 60, shoulder_y), (body_x + 55, shoulder_y), (body_x + 45, shoulder_y + 170),
               (body_x - 50, shoulder_y + 170)], fill=grey)
    if kneel:
        d.polygon([(body_x - 50, shoulder_y + 170), (body_x + 45, shoulder_y + 170), (body_x + 70, GROUND),
                   (body_x - 80, GROUND)], fill="#7a7a82")
    else:
        d.rectangle([body_x - 45, shoulder_y + 170, body_x - 8, GROUND], fill="#7a7a82")
        d.rectangle([body_x + 5, shoulder_y + 170, body_x + 40, GROUND], fill="#7a7a82")
    d.line([(body_x + 30, shoulder_y + 20), (px + 6, py - 4)], fill=dark, width=16)        # the stock to the rest
    d.line([(px + 6, py - 4), (px + 26, py - 46)], fill=dark, width=8)                     # the barrel, downrange
    d.rectangle([px - 22, py - 38, px + 18, py - 24], fill=dark)                           # the scope
    return img


def behind(position, girl="deepseek_explain_2.png"):
    """The sketch and, on its right, her reference cut out on white."""
    sheet = Image.new("RGB", (SCENE_W + STRIP_W, H), "white")
    sheet.paste(scene(position), (0, 0))
    ref = Image.open(gb.ART / girl).convert("RGB")
    ref.thumbnail((STRIP_W - 16, H - 16))
    sheet.paste(ref, (SCENE_W + (STRIP_W - ref.width) // 2, (H - ref.height) // 2))
    ImageDraw.Draw(sheet).line([(SCENE_W, 0), (SCENE_W, H)], fill="#000", width=4)
    return sheet


if __name__ == "__main__":
    ART.mkdir(exist_ok=True)
    scene(None).save(ART / "sketch_stage.png")
    for name in POSITIONS:
        path = ART / f"sketch_{name}.png"
        behind(name).save(path)
        print(path)

---
name: manga-storyboard
description: Plan and make a short comic or manga page with the project's girls (Claude-chan, DeepSeek-chan) from the local image service and the board kit. Use when asked for a comic, manga, storyboard (分镜), yonkoma or illustrated story, or when a picture of the girls must show a scene, a prop or an action rather than a pose on white. Covers the storyboard rules, which image route does what, the prop sketch trick, the cut-out, lettering, and the traps found making docs/user_manual/comic.
---

# Comics with the girls: storyboard and pictures

The first comic, `docs/user_manual/comic` ("One Hold to Remember", four pages), is the worked example: read its
`comic.py` (panels, lettering, layers), `comic_art.py` (every prompt that worked) and `props.py` (a prop drawn to the
rules) before starting another.

## Plot first, then the storyboard

- **Write the plot as pages and panels before any picture,** and agree it. Four pages of about 22 panels is a good
  size: enough for a story, small enough to finish in one session.
- **起承转合** (set-up, development, turn, payoff). The turn carries a strip; a plot that only follows the steps is a
  manual. Make the turn come from the facts (here the gust, and the card's own gust value), not from invented drama.
- **Keep it true.** Every beat the unit does must be something it really does (check the boards, ADRs and the
  posters), and the sport must follow its rules: the owner corrected the run to the real course of fire (at each
  position one shot at A, then B; four positions, then the repeat). A 9/10 with a reason teaches more than a 10/10.
- A small device that tells the state with no words helps: here a ten-dot tally of the run's shots in each panel.

## Storyboard rules that mattered

- **Shot size changes make rhythm:** wide (where we are), medium (who does what), close-up (what matters now). Three
  medium shots in a row read flat.
- **Angle:** low makes her confident (stepping up), high gives the overview.
- **The 180° line:** a girl on the left stays on the left; her eyeline points at what the next panel shows.
- **Reading order** left to right for English text; bubbles in reading order, the first speaker top left.
- **Time:** a bigger panel is longer; a wide silent panel is a pause; a panel with no border, bleeding off the page,
  is the impact (the last shot). Thin eye-band strip before the climax.
- **Not every panel is a box** (the owner asked for creativity): slanted panels for fast action, a diagonal between
  two girls talking, the shot bleeding off the page, a calm square ending. `panel(..., shape=[corners])` in
  `comic.py` clips to any polygon and keeps the border inside it.

## Which image route does what (ComfyUI on :8191, `make_girls.py`'s calls)

| Need | Route | Notes |
|---|---|---|
| Her in a new pose or expression | `qwen-image-2.1-edit` of `editions/art/<girl>_explain_2.png` | Keeps face, outfit, style. One reference only. Good for one girl, one gesture. |
| Her with a rifle | the same edit route | The anime character route (Anima with her LoRA) drew AR-style rifles pointed sideways; the edit route draws a bolt rifle held safely. Say "fingers away from the trigger", "muzzle up". |
| Her without a rifle, livelier pose | the character route (`claude-girl-anima-turbo`, `deepseek-whale-girl-anima-turbo`) | The owner's recommendation; not yet tried in the comic. |
| A mood background, nobody in it | `anima-turbo-v1-1`, "anime background art, scenery, no humans", 1472x960 | Fast and pretty, but it invents props (a rifle lying on the gravel, old wooden military rifles in a rack). Pick, then crop. |
| A scene with an exact prop (the barricade) | your own sketch, then the edit route | See the prop sketch below. |
| Exact placement by coordinates | `moss-image-sft-t2i`, layout JSON | Text only, no reference: it cannot keep the girls' faces. Not used yet. |
| A picture too narrow for its panel | the edit route's `extend` (left, top, right) | Grows a scene sideways for a wide panel instead of cropping it to nothing. |
| Restyle a realistic picture as anime | `anima-turbo-v1-1` image-to-image, `denoise` 0.45 | Keeps shapes; at 0.6 it changes them. It re-invents small details (the count of targets). |

Each edit takes about a minute; ask three seeds and pick. Run long batches in the background and lay out pages
meanwhile.

## The prop sketch: the trick that worked best

The generic models do not know a PRS barricade. Draw it yourself (`props.py`, PIL, to the rules' inches), put a grey
mannequin where she stands and the rifle where it rests, and put her reference picture in a narrow strip on the
right of the same image. Ask the edit route to redraw the left part as the finished scene "with the girl in the
reference, seen from behind, kneeling at the low step", and to keep the outline, camera and placement. Crop the strip
off. Three of four tries came out right; one kept the mannequin beside her (discard it). A sketch with nobody in it
comes back semi-realistic: restyle it (table above).

Shooting from behind the shooter shows which position she is on, which a front view cannot.

## Composing panels (comic.py)

- **Compose, don't ask for a page.** Each panel is a scene (`fill`), the girls cut out of their pictures (`girl` +
  `place`), the unit's real screens (`screen`, the boards' code in her skin), and the lettering.
- **Whole-page redraw by the edit route: don't.** Fed the composed page and asked to unify it, it barely changed the
  drawing, moved panels by some pixels (so screens and lettering no longer land) and in two of three tries merged or
  changed panels. Use the image service to make new content (a shot, a scene), not to polish a page.
- **The cut-out:** take away the white joined to the picture's edge, as the boards' stickers do, but no white sticker
  edge and no fade (in a panel she stands in the scene and the border cuts her), and close gaps narrower than about
  12 px in the mask, or the white between strands of hair shows as specks. Wide gaps in curly hair still show.
- **Embed opaque pictures as JPEG** (scenes, close-ups) and only cut-outs as PNG: a page's canvas board fell from
  10 MB to 3 MB.

## Lettering

- **Never let a model draw text** (bubbles, sound effects, screens): it garbles it. All lettering is HTML and SVG.
- Speech bubble with a tail to the speaker; a cloud with a trail of small bubbles for a thought (she is silent on the
  clock); square captions for narration; sound effects in Mochiy Pop One with a dark outline and a white halo; focus
  lines and wind streaks as SVG.
- **Don't name a colour the skin changes.** The level's canted colour is yellow in Standard but coral in DeepSeek's
  skin: write "the level says canted", not "yellow".
- **Check timing against the story:** a screen must show what exists at that moment (no worked-out holds before she
  has planned them).

## The first comic's storyboard (the worked example)

"One Hold to Remember", four pages, Claude-chan the spotter, DeepSeek-chan the shooter:

1. **Set-up.** Wide: the empty stage, the real barricade, the title over the sky. Claude-chan reads the brief ("400,
   then 500. Near, far. One forty-five!"); DeepSeek-chan worried ("Ten shots… five positions…"); Claude-chan waves:
   "Leave the planning to me ♪".
2. **Development.** Binoculars ("There's B, past A"); sighting along the hand unit, the aim screens for A and B; the
   Kestrel into the wind with the wind screen; the target card close up ("Both holds, worked out"); "Send!"; close-up
   of DeepSeek-chan dialling with "pi-pi" and "click click", the received dope card: "A dialled: 1.7 up, 0.2 left. B:
   0.8 up. One hold to remember ♡".
3. **The turn: the run.** Tall slanted panel, port arms with the armed timer; "BEEP!" over focus lines; position 1
   from behind (A, B: KANG KANG); position 2 from behind, the level says canted, A rushed ("puff…"), B KANG; position
   3 close-up in the gust, a thought "Gust… B takes 0.1 left", Claude-chan watching ("Go…!"); B's plate KANG;
   position 4 from behind. The ten-dot tally fills in every panel.
4. **Payoff.** Dark strip, the timer red at 0:09, "pi… pi… pi…"; eye-band strip, silent; the last shot bleeding off
   the page, "KANG!", 0:03; "Nine for ten!" from off panel and her pout ("I rushed A on position two…"); Claude-chan's
   thumbs up ("Your level saw it, didn't it? Next time ♪"), "Turrets to zero, card cleared. Next stage!".

## Checks before calling a page done

Look at every page at full size: lettering on faces or screens, captions clipped by a slanted edge, a muzzle pointed
at a person, a finger on the trigger off the clock, a prop count that contradicts the story, white specks in hair,
the same picture used twice in a row.

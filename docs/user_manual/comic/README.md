# One Hold to Remember

A four-page comic, for fun: Claude-chan and DeepSeek-chan shoot the PRS Barricade Skills Stage, the stage of the
case study (`docs/user_manual/case_studies`). Claude-chan plans it on her hand unit and sends the holds; DeepSeek-chan
dials A, holds B and runs the course of fire on the barricade with the gun unit's level and timer.

```
venv/Scripts/python docs/user_manual/comic/comic.py            # all four pages, into docs/user_manual/build/comic_p<n>.png
venv/Scripts/python docs/user_manual/comic/comic.py 3          # page 3 only
```

- `comic.py`: the pages. Each panel is composed here from the pictures in `art/`, the girls cut out of them, the
  unit's real screens in each girl's skin (the boards' own drawing code), and the lettering, drawn as HTML and SVG.
- `comic_art.py`: the pictures, from the local image service (ComfyUI on :8191): scenes, her shots edited from her
  explaining picture, the views from behind her at the barricade, the opening stage.
- `props.py`: the barricade, drawn by hand to the 2024 PRS rules, as sketches the image service finishes.

How it was made, and what worked, is in `.agents/skills/manga-storyboard`.

The pictures in `art/` are not under the firmware's licence:

- the DeepSeek whale girl is a design by 上善无形 (ZipZipPipe), CC BY-NC-SA 4.0; these pictures are drawn from it and
  shared on the same terms;
- the Claude girl is fan art; non-commercial use only.

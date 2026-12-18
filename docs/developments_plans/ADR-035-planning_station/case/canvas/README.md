# The case's design canvas

The case was worked out with the owner on a design canvas, [Station case research](https://claude.ai/artifact/GLm4YKbsJrKy6YLmxS91A6)
(claude.ai artifact `7c3b5d77-ab2f-4e8c-86ab-47889c943abf`, in the owner's account, private to them). This folder is
its copy: the canvas's own files and the pictures on it, as of 2026-12-18.

## How the canvas is stored

The artifact is made from the canvas type, which supplies the page itself (its `index.html` and scripts); it holds only
the project's own files:

| Here | In the artifact | What it is |
|---|---|---|
| `canvas.json` | `project/canvas.json` | The layout: each board's place, size and title |
| `*.dc.html` | `project/*.dc.html` | One board each: plain HTML, a card layout, its text and its pictures |
| `pictures/<id>.png` | an uploaded picture, `/_blob/<id>` | The pictures the boards show, named by the upload's id, byte for byte as uploaded |

A board refers to a picture as `/_blob/<id>`; the same id names its file in `pictures/`. To view a board here, replace
`/_blob/` with `pictures/`. One picture is not here: `c471eaf24b75f99b0c62aacb38df1dcc`, the first concept's exploded
view (`FirstConcept.dc.html`), which exists only in the artifact. The other pictures came from this folder's renders
(git history has each version) and from the fastening variants' study.

## Changing it

1. Edit the board here (and `canvas.json` if a board's size changes). A new picture: render it into `case/`
   (`render_case.py`), upload it to the artifact (the claude-artifacts tools: `upload_asset`), put its id in the board
   and copy the file to `pictures/<id>.png`.
2. Before sending, check the artifact's files against these (`list_files` gives each one's sha256): the owner may have
   changed a board on the canvas; take that change in first.
3. Send the changed files to the artifact (`publish_files`, mode `patch`, each as `project/<name>`, with the live
   version as `base_version`), then commit here.

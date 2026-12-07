"""Pieces for the manual boards: each screen is drawn (screens.py), in the board's frame."""
from parts import CSS as BASE_CSS
from screens import SCREENS

CSS = BASE_CSS + """
.snap{display:block;border-radius:30px;box-shadow:0 0 0 3px #303033;flex:none}
.sP{width:280px;height:456px}.sL{width:456px;height:280px}
.cap2{font-family:Inter,sans-serif;font-size:13px;color:#8e8e93;margin-top:8px}
.steps{margin:8px 0 0;padding-left:20px;font-size:14px;line-height:22px;color:#c8c8cc}
.steps b{color:#f0f0f0;font-weight:600}
.kv td:first-child{color:#fff}"""


def snap(name, caption=None):
    """A screen, drawn: the name says which (screens.SCREENS)."""
    cap = f'<div class="cap2">{caption}</div>' if caption else ""
    return f'<div>{SCREENS[name]()}{cap}</div>'


def head(label):
    return f'<div class="h">{label}</div>'


def row(*items, gap=36, top=32):
    return (f'<div style="display:flex;gap:{gap}px;margin-top:{top}px;align-items:flex-start;flex-wrap:wrap">' +
            "".join(items) + '</div>')


def col(width, *items):
    return f'<div style="width:{width}px">' + "".join(items) + '</div>'


def note(text, top=12):
    return f'<p class="note" style="margin-top:{top}px">{text}</p>'


def table(headers, rows, width=1264, widths=None):
    th = "".join(f'<th style="width:{w}px">{h}</th>' if widths and w else f'<th>{h}</th>'
                 for h, w in zip(headers, widths or [None] * len(headers)))
    body = "".join("<tr>" + "".join(f'<td{" style=\"color:#fff\"" if i == 0 else ""}>{c}</td>'
                                    for i, c in enumerate(r)) + "</tr>" for r in rows)
    return f'<table style="width:{width}px"><thead><tr>{th}</tr></thead><tbody>{body}</tbody></table>'


def title(text, sub):
    return (f'<h1 style="margin:0;font-size:28px;font-weight:600">{text}</h1>'
            f'<p style="margin:8px 0 0;font-size:15px;color:#a8a8ad;max-width:1180px">{sub}</p>')

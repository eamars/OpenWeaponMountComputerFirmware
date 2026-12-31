"""The printed frame under the GNSS module's bare board, and the module's antenna, plug and cable behind the keyboard.

M5Stack's own plastic frame is left off; this one fills the gap between the board and the Tab5's back, and holds the
SMA socket. The antenna, its plug and the coiled cable lie in the back cover, in the pockets build_station_case.py cuts for them. Drawn with
OpenCASCADE from Python (cadquery-ocp), without Fusion:

    python gnss_frame.py            builds it, checks the fit, writes gnss_frame_asa.step, print/gnss_frame_asa.stl
                                    and gnss_frame_fit.step (all the parts, placed)
    python gnss_frame.py picture    the same, and gnss_frame.png

Sizes are millimetres. For the module, x and y are its own, as M5Stack draws it: seen from the Tab5's front, its corner
at (27, 13) on the Tab5, and h is the height off the Tab5's back, away from the screen. The antenna's parts are placed in
the Tab5's own x, y, z (build_station_parts.py).
"""
import math
import sys
from pathlib import Path

from OCP.Bnd import Bnd_Box
from OCP.BRepAdaptor import BRepAdaptor_Surface
from OCP.BRepAlgoAPI import BRepAlgoAPI_Common, BRepAlgoAPI_Cut, BRepAlgoAPI_Fuse
from OCP.BRepBndLib import BRepBndLib
from OCP.BRepBuilderAPI import BRepBuilderAPI_GTransform, BRepBuilderAPI_MakeFace, BRepBuilderAPI_MakePolygon, BRepBuilderAPI_Transform
from OCP.BRepCheck import BRepCheck_Analyzer
from OCP.BRepExtrema import BRepExtrema_DistShapeShape
from OCP.BRepGProp import BRepGProp
from OCP.BRepMesh import BRepMesh_IncrementalMesh
from OCP.BRepPrimAPI import BRepPrimAPI_MakeBox, BRepPrimAPI_MakeCylinder, BRepPrimAPI_MakePrism
from OCP.gp import gp_Ax1, gp_Ax2, gp_Dir, gp_GTrsf, gp_Pnt, gp_Trsf, gp_Vec
from OCP.GProp import GProp_GProps
from OCP.ShapeUpgrade import ShapeUpgrade_UnifySameDomain
from OCP.STEPControl import STEPControl_AsIs, STEPControl_Reader, STEPControl_Writer
from OCP.StlAPI import StlAPI_Writer
from OCP.TopAbs import TopAbs_SOLID
from OCP.TopExp import TopExp_Explorer

HERE = Path(__file__).resolve().parent
MX, MY, BACK = 27.0, 13.0, -12.0        # the module's corner on the Tab5; the Tab5's back

# ---- the module, bare ------------------------------------------------------------------------------------------------
TOP = 3.5               # the board's outer face over the Tab5's back, plugged in without a frame (the owner, measured)
BOARD = 1.0             # its thickness (the owner, measured)
ON_FRAME = 3.8          # the same, on the printed frame (the owner, measured): a layer more than drawn
GAP = TOP - BOARD       # what the frame fills; the drawing's header stands 2.5 off the board too
EDGE = (1.85, 52.15)    # the board's outline, both ways (drawing)
CUTOUT = (11.95, 33.0, 29.93)           # x0, y0, x1: open to the top edge (drawing)
HOLES = [(x, y) for x in (5.0, 49.0) for y in (5.0, 49.0)]      # M3
SOCKET_TOP = 5.1        # the stacking socket over the board's inner face: the most that lets a second module stack
BOARD_M2 = [(x, y) for x in (9.0, 45.0) for y in (5.0, 49.0)]   # the holes its plastic frame was screwed to
CAP = ((6.8, 10.9), 6.5, 2.5)           # the round capacitor: centre, Ø, height over the board (a photo; an M3 head fits beside it)
IPEX = (29.6, 19.5)     # the antenna cable's plug on the board (drawing)
# ---- the antenna, in the Tab5's x, y, z ------------------------------------------------------------------------------
ANTENNA = (47.42, 41.45, 14.83)         # along x (its cable leaves at this end), along y, thick (the owner, measured)
ANTENNA_AT = (62.7, -50.0, -12.3)       # its corner nearest the plug, and its flat base: 0.3 behind the keyboard's back
ANTENNA_R, ANTENNA_DOME = 10.0, 5.0     # its corners; how far its top's edge is cut back (photos; both on the safe side)
LEAD = 38.0             # from the board's small plug to the SMA socket's flange (the owner, measured, to about 1)
SPARE = 4.0             # what that lead has to have over the straight way
SMA_AT = (47.8, 1.0, -18.2)             # the socket's flange, its face towards the board, on its axis
FLANGE = (16.0, 5.7, 1.8)               # wide, tall, thick (drawing)
FLANGE_HOLES = (12.0, 2.6)              # their spacing, Ø (drawing)
THREAD, REACH = 6.35, 7.8               # 1/4-36, its length past the flange
SLEEVE = (4.4, 15.0)                    # Ø and length of the stiff part towards the board
NUT, BOOT = (9.24, 12.0), (6.6, 19.5)   # the antenna's own plug: Ø and length of its nut and of its boot (photo)
TIGHT = (0.5, 4.4)      # between the flange and the nut screwed home: the least it could be, and what is expected, as the
                        # plug stops on the socket's end with its nut some 3.4 over the thread
WIRE = 2.8                              # its cable, RG174, a metre long
LEAVES = 6.0                            # where that cable leaves the antenna, off its flat base (photo)
BEND = 8.0                              # the tightest the cable may turn: as it was shipped, coiled (photo)
COIL = (9.0, -49.0, 41.0, -14.0)        # the cable coiled: 3 beside each other, 4 deep
COIL_Z = -13.0

# ---- the frame -------------------------------------------------------------------------------------------------------
LAYER = 0.2
THICK = LAYER * math.ceil(GAP / LAYER - 1e-6)   # up to the next layer: too thin would bend the board, 0.1 over is nothing
OUT = (1.2, 52.8, 3.0)                  # the outline both ways, its corners: two beads and more round each screw
ROOM = (6.2, 7.8, 50.2, 46.2)           # open: the header, the Tab5's windows
M3_CLEAR, M2_TAP = 3.4, 1.8
# M3 socket heads go in from the top of the board, through it and the frame into the Tab5, at three of the four corners
# (the owner tried them; the one beside the battery is left empty). Nothing else holds the board. The frame has all four.
SCREWED = [(5.0, 5.0), (5.0, 49.0), (49.0, 5.0)]
M3_LONG = 8.0
# The SMA socket's holder: the frame runs on under the board's edge to it. Its flange is on the holder's outer face, its two
# M2 go through it into the holder.
HOLD_W, HOLD_LONG, HOLD_HIGH = 18.0, 9.6, 8.6
SLOT = 5.0                              # for the socket's sleeve, open away from the Tab5
FOOT, JOIN_R = 2.0, 1.5                 # the 45 degree foot behind the holder; the arm's corners with the ring
EDGE_CUT = 0.4                          # two layers, on the bed's edges and the top ones
M2_LONG, M2_DEEP = (8.0, 10.0), 8.8     # either length the owner has; the hole takes the longer
SHRINK_XY = 0.0055                      # as the case's print files


def at(x, y, h):
    return gp_Pnt(MX + x, MY + y, BACK - h)


def box(x0, y0, h0, x1, y1, h1):
    a, b = at(x0, y0, h1), at(x1, y1, h0)
    return BRepPrimAPI_MakeBox(a, b).Shape()


def rod(x, y, h, d, length, along='h'):
    way = {'h': gp_Dir(0, 0, -1), 'y': gp_Dir(0, 1, 0)}[along]
    return BRepPrimAPI_MakeCylinder(gp_Ax2(at(x, y, h), way), d / 2, length).Shape()


def cone(x, y, h0, d0, h1, d1):
    from OCP.BRepPrimAPI import BRepPrimAPI_MakeCone
    return BRepPrimAPI_MakeCone(gp_Ax2(at(x, y, h0), gp_Dir(0, 0, -1)), d0 / 2, d1 / 2, h1 - h0).Shape()


def poly(points, push):
    p = BRepBuilderAPI_MakePolygon()
    for q in points:
        p.Add(at(*q))
    p.Close()
    return BRepPrimAPI_MakePrism(BRepBuilderAPI_MakeFace(p.Wire()).Face(), gp_Vec(*push)).Shape()


def fuse(*shapes):
    s = shapes[0]
    for t in shapes[1:]:
        s = BRepAlgoAPI_Fuse(s, t).Shape()
    u = ShapeUpgrade_UnifySameDomain(s, True, True, False)
    u.Build()
    return u.Shape()


def cut(s, *tools):
    for t in tools:
        s = BRepAlgoAPI_Cut(s, t).Shape()
    return s


def plate(x0, y0, x1, y1, r, h0, h1):
    """A plate with round corners."""
    s = [box(x0 + r, y0, h0, x1 - r, y1, h1), box(x0, y0 + r, h0, x1, y1 - r, h1)]
    return fuse(*s, *(rod(x, y, h0, 2 * r, h1 - h0) for x in (x0 + r, x1 - r) for y in (y0 + r, y1 - r)))


def edges(shape, pick):
    """The shape's edges, each once, that pick(x0, y0, h0, x1, y1, h1) takes: the edge's box, x and y the module's."""
    from OCP.TopAbs import TopAbs_EDGE
    from OCP.TopoDS import TopoDS
    out, e = [], TopExp_Explorer(shape, TopAbs_EDGE)
    while e.More():
        b = bounds(e.Current())
        if not any(e.Current().IsSame(o) for o in out) and pick(b[0] - MX, b[1] - MY, BACK - b[5], b[3] - MX, b[4] - MY, BACK - b[2]):
            out.append(e.Current())
        e.Next()
    return [TopoDS.Edge(e) for e in out]


def eased(shape, size, pick, how='chamfer'):
    """The picked edges chamfered or rounded."""
    from OCP.BRepFilletAPI import BRepFilletAPI_MakeChamfer, BRepFilletAPI_MakeFillet
    m = (BRepFilletAPI_MakeChamfer if how == 'chamfer' else BRepFilletAPI_MakeFillet)(shape)
    found = edges(shape, pick)
    assert found, 'no edge picked'
    for e in found:
        m.Add(size, e)
    return m.Shape()


def frame():
    x, y, h = SMA_AT[0] - MX, SMA_AT[1] - MY, BACK - SMA_AT[2]
    left, right, end = x - HOLD_W / 2, x + HOLD_W / 2, y + HOLD_LONG
    near = lambda a, b: abs(a - b) < 1e-3
    up = lambda e: e[5] - e[2] > 1.5 and near(e[0], e[3]) and near(e[1], e[4])
    # The ring, and from it the arm to the SMA's holder, which rises from the arm by a 45 degree foot
    side = [(y, 0), (OUT[0] + 3, 0), (OUT[0] + 3, THICK), (end + FOOT, THICK), (end, THICK + FOOT), (end, HOLD_HIGH), (y, HOLD_HIGH)]
    s = fuse(plate(*OUT[:1] * 2, *OUT[1:2] * 2, OUT[2], 0, THICK), poly([(left, b, d) for b, d in side], (HOLD_W, 0, 0)))
    s = cut(s, plate(*ROOM, 1.0, -1, THICK + 1), rod(x, y - 1, h, SLOT, HOLD_LONG + 2, 'y'),
            box(x - SLOT / 2, y - 1, h, x + SLOT / 2, end + 1, HOLD_HIGH + 1))
    # Upright edges round: where the arm leaves the ring, the holder's corners, the slot's mouths
    s = eased(s, JOIN_R, lambda *e: up(e) and near(e[1], OUT[0]) and (near(e[0], left) or near(e[0], right)), 'round')
    s = eased(s, 0.8, lambda *e: up(e) and (near(e[1], y) or near(e[1], end)), 'round')
    # The edges on the bed and the top ones, chamfered
    s = eased(s, EDGE_CUT, lambda *e: e[5] < 1e-3)
    s = eased(s, EDGE_CUT, lambda *e: near(e[2], HOLD_HIGH))
    s = eased(s, EDGE_CUT, lambda *e: near(e[2], THICK) and (near(e[5], THICK) and not near(e[1], end + FOOT) or
                                                             near(e[5], THICK + FOOT) and near(e[0], e[3])))
    for i in (-1, 1):
        s = cut(s, rod(x + i * FLANGE_HOLES[0] / 2, y - 1, h, M2_TAP, M2_DEEP + 1, 'y'))
    for hx, hy in HOLES:
        s = cut(s, rod(hx, hy, -1, M3_CLEAR, THICK + 2), cone(hx, hy, 0, M3_CLEAR + 0.8, 0.4, M3_CLEAR))
    return s


# ---- what it has to fit ----------------------------------------------------------------------------------------------

def module(lift=THICK, thick=BOARD, dx=0.0, dy=0.0):
    """The bare board on the frame: name -> solid. `lift` is its inner face's height."""
    a, b = EDGE
    c = 2.1
    board = poly([(a + c, a, lift), (b - c, a, lift), (b, a + c, lift), (b, b - c, lift), (b - c, b, lift),
                  (a + c, b, lift), (a, b - c, lift), (a, a + c, lift)], (0, 0, -thick))
    board = cut(board, box(CUTOUT[0], CUTOUT[1], lift - 1, CUTOUT[2], b + 1, lift + thick + 1),
                *(rod(x, y, lift - 1, 3.1, thick + 2) for x, y in HOLES),
                *(rod(x, y, lift - 1, 2.2, thick + 2) for x, y in BOARD_M2))
    face = lift + thick
    parts = {'board': board,
             "header's feet": box(42.4, 9.0, lift - 1.0, 49.7, 45.0, lift),
             "header's block": box(43.55, 8.25, lift - 2.5, 48.55, 45.75, lift - 1.0),
             "header's pins": fuse(*(box(x, 9.185, lift - 5.5, x + 0.63, 44.815, lift - 2.5) for x in (44.48, 46.98))),
             'stacking socket': box(43.55, 7.95, face, 48.55, 46.05, lift + SOCKET_TOP),
             'capacitor': rod(*CAP[0], face, CAP[1], CAP[2]),
             'satellite receiver': box(16.5, 5.5, face, 32.5, 17.7, face + 2.4),     # NEO-M9N: its size, placed by a photo
             'antenna plug': rod(*IPEX, face, 4.0, 2.0)}
    return {n: moved(s, dx, dy) for n, s in parts.items()}


def moved(s, dx, dy, dz=0.0):
    t = gp_Trsf()
    t.SetTranslation(gp_Vec(dx, dy, dz))
    return BRepBuilderAPI_Transform(s, t, True).Shape()


def on_tab5(shape):
    """A shape drawn by the helpers above with the Tab5's x and y and h = -z, put where it lies."""
    return moved(shape, -MX, -MY, -BACK)


def cable_run():
    """The antenna's cable from where it leaves, under the plug's boot: two arcs, one each way. -> solid, their radius."""
    from OCP.BRepBuilderAPI import BRepBuilderAPI_MakeEdge, BRepBuilderAPI_MakeWire
    from OCP.BRepOffsetAPI import BRepOffsetAPI_MakePipe
    from OCP.GC import GC_MakeArcOfCircle
    from OCP.gp import gp_Circ
    x0, y, z0 = ANTENNA_AT[0], ANTENNA_AT[1] + ANTENNA[1] / 2, ANTENNA_AT[2] - LEAVES
    x1, z1 = SMA_AT[0] + BOOT[0] / 2, SMA_AT[2] - BOOT[0] / 2 - WIRE / 2 - 0.2
    along, down = x0 - x1, z0 - z1
    r = (along ** 2 + down ** 2) / (4 * down)
    turn = math.asin(along / 2 / r)
    mid = gp_Pnt((x0 + x1) / 2, y, (z0 + z1) / 2)
    first = gp_Pnt(x0 - r * math.sin(turn / 2), y, z0 - r + r * math.cos(turn / 2))
    second = gp_Pnt(x1 + r * math.sin(turn / 2), y, z1 + r - r * math.cos(turn / 2))
    a, b, c = gp_Pnt(x0, y, z0), gp_Pnt(x1, y, z1), gp_Pnt(COIL[2], y, z1)
    wire = BRepBuilderAPI_MakeWire(BRepBuilderAPI_MakeEdge(GC_MakeArcOfCircle(a, first, mid).Value()).Edge(),
                                   BRepBuilderAPI_MakeEdge(GC_MakeArcOfCircle(mid, second, b).Value()).Edge(),
                                   BRepBuilderAPI_MakeEdge(b, c).Edge()).Wire()
    end = BRepBuilderAPI_MakeFace(BRepBuilderAPI_MakeWire(BRepBuilderAPI_MakeEdge(
        gp_Circ(gp_Ax2(a, gp_Dir(1, 0, 0)), WIRE / 2)).Edge()).Wire()).Face()
    return BRepOffsetAPI_MakePipe(wire, end).Shape(), r


def plug(gap=TIGHT[1]):
    """The antenna's SMA plug, its nut `gap` from the socket's flange."""
    x, y, z = SMA_AT
    y -= FLANGE[2] + gap + NUT[1]
    return on_tab5(fuse(rod(x, y, -z, NUT[0], NUT[1], 'y'), rod(x, y - BOOT[1], -z, BOOT[0], BOOT[1], 'y')))


def antenna():
    """name -> solid: the antenna, the SMA socket, the antenna's plug, its cable coiled."""
    from OCP.BRepFilletAPI import BRepFilletAPI_MakeChamfer
    from OCP.TopAbs import TopAbs_EDGE
    from OCP.TopoDS import TopoDS
    (x, y, z), (long, wide, thick) = ANTENNA_AT, ANTENNA
    puck = on_tab5(plate(x, y, x + long, y + wide, ANTENNA_R, -z, -z + thick))
    m, e, seen = BRepFilletAPI_MakeChamfer(puck), TopExp_Explorer(puck, TopAbs_EDGE), []
    while e.More():
        b = bounds(e.Current())
        if abs(b[5] - (z - thick)) < 1e-4 and not any(e.Current().IsSame(o) for o in seen):
            seen.append(e.Current())
            m.Add(ANTENNA_DOME, TopoDS.Edge(e.Current()))
        e.Next()
    x, y, z = SMA_AT
    wide, tall, deep = FLANGE
    front = y - deep
    socket = cut(fuse(box(x - wide / 2, front, -z - tall / 2, x + wide / 2, y, -z + tall / 2), rod(x, y, -z, SLEEVE[0], SLEEVE[1], 'y'),
                      rod(x, front - REACH, -z, THREAD, REACH, 'y')),
                 *(rod(x + i * FLANGE_HOLES[0] / 2, front - 1, -z, FLANGE_HOLES[1], deep + 2, 'y') for i in (-1, 1)))
    x0, y0, x1, y1 = COIL
    r, w = min(x1 - x0, y1 - y0) / 2 - 0.01, 3 * WIRE
    coil = cut(plate(x0, y0, x1, y1, r, -COIL_Z, -COIL_Z + 4 * WIRE),
               plate(x0 + w, y0 + w, x1 - w, y1 - w, r - w, -COIL_Z - 1, -COIL_Z + 4 * WIRE + 1))
    # The plug as the parts' model shows it: hollow where the socket's thread is in it
    return {'antenna': m.Shape(), 'SMA socket': on_tab5(socket), "antenna's SMA plug": cut(plug(), on_tab5(rod(x, front - REACH, -z, THREAD, REACH + 1, 'y'))),
            "antenna's cable, coiled": on_tab5(coil)}


def screws():
    """name -> its head and its shank."""
    face = THICK + BOARD
    out = {f'M3 at {x:.0f}, {y:.0f}': (rod(x, y, face, 5.5, 3.0), rod(x, y, face - M3_LONG, 3.0, M3_LONG)) for x, y in SCREWED}
    x, y, h = SMA_AT[0] - MX, SMA_AT[1] - MY - FLANGE[2], BACK - SMA_AT[2]
    for n, i in (('left', -1), ('right', 1)):
        at_x = x + i * FLANGE_HOLES[0] / 2
        out[f"SMA's {n} M2"] = rod(at_x, y - 2, h, 3.8, 2.0, 'y'), rod(at_x, y, h, 1.7, M2_LONG[0], 'y')
    return out


# ---- checks ----------------------------------------------------------------------------------------------------------

def bounds(s):
    b = Bnd_Box()
    BRepBndLib.AddOptimal_s(s, b, False, False)
    return b.GetXMin(), b.GetYMin(), b.GetZMin(), b.GetXMax(), b.GetYMax(), b.GetZMax()


def volume(s):
    g = GProp_GProps()
    BRepGProp.VolumeProperties_s(s, g)
    return g.Mass()


def shared(a, b):
    return volume(BRepAlgoAPI_Common(a, b).Shape())


def apart(a, b):
    return BRepExtrema_DistShapeShape(a, b).Value()


def solids(path):
    r = STEPControl_Reader()
    if int(r.ReadFile(str(path))) != 1:
        raise FileNotFoundError(path)
    r.TransferRoots()
    out, e = [], TopExp_Explorer(r.OneShape(), TopAbs_SOLID)
    while e.More():
        out.append(e.Current())
        e.Next()
    return out


def kit():
    """The Tab5 and its battery out of station_parts.step, known by their sizes: a STEP file drops the names."""
    found = {}
    for s in solids(HERE / 'station_parts.step'):
        b = bounds(s)
        size = tuple(round(b[i + 3] - b[i], 1) for i in range(3))
        if size == (128.0, 80.0, 12.0):
            found['Tab5'] = s
        elif size == (38.4, 70.4, 20.5):
            found['battery'] = s
        elif size[0] == 128.0 and b[1] < -50:
            found['keyboard'] = s
    assert len(found) == 3, 'the Tab5, its battery or its keyboard is not in station_parts.step'
    return found


def check(f):
    bad = []

    def say(ok, words):
        print(('ok    ' if ok else 'FAIL  ') + words)
        if not ok:
            bad.append(words)

    def clear(a, b, words, least):
        over = shared(a, b)
        gap = 0.0 if over > 1e-3 else apart(a, b)
        say(over <= 1e-3 and gap >= least - 1e-6, f'{words}: ' + (f'{over:.2f} mm3 inside each other' if over > 1e-3 else f'{gap:.2f} mm apart')
            + f' (at least {least:.2f})')

    count = TopExp_Explorer(f, TopAbs_SOLID)
    n = 0
    while count.More():
        n += 1
        count.Next()
    say(BRepCheck_Analyzer(f).IsValid() and n == 1, f'the frame is {n} sound solid, {volume(f) / 1000:.2f} cm3')
    k, m, a, screw = kit(), module(), antenna(), screws()

    print('\nThe frame in its place')
    clear(f, k['Tab5'], 'frame and Tab5 (they touch)', 0.0)
    clear(f, k['battery'], 'frame and battery', 0.6)
    for name, part in m.items():
        clear(f, part, f'frame and {name}', 0.0 if name == 'board' else 0.3)
    worst = 0.25        # the board on its screws: 3.0 in 3.1 and in 3.4
    for dx, dy in ((worst, 0), (-worst, 0), (0, worst), (0, -worst)):
        moved_board = module(dx=dx, dy=dy)
        clear(f, moved_board["header's block"], f"frame and header's block, the board {dx:+.2f}, {dy:+.2f} off", 0.1)

    print('\nThe antenna, its plug and its cable')
    for name, part in a.items():
        for other, thing in {'the keyboard': k['keyboard'], 'the Tab5': k['Tab5'], 'the battery': k['battery'], 'the board': m['board'],
                             'the stacking socket': m['stacking socket'], 'the frame': f}.items():
            if shared(part, thing) > 1e-3 or apart(part, thing) < 5:
                held = (name, other) == ('SMA socket', 'the frame')
                clear(part, thing, f'{name} and {other}' + (' (screwed to it)' if held else ''), 0.0 if held else 0.3)
    names = list(a)
    for i, one in enumerate(names):
        for two in names[i + 1:]:
            if 'SMA' not in one or 'SMA' not in two:
                clear(a[one], a[two], f'{one} and {two}', 1.0)
    x, y, z = SMA_AT
    way = SLEEVE[1] + math.dist((x, y + SLEEVE[1], z), (MX + IPEX[0], MY + IPEX[1], BACK - THICK - BOARD - 1.0))
    say(LEAD - way >= SPARE, f"the board's lead: {way:.1f} mm to go, {LEAD:.1f} long, {LEAD - way:.1f} to spare (at least {SPARE:.1f})")
    run, r = cable_run()
    say(r >= BEND, f"the antenna's cable turns no tighter than {r:.1f} mm to pass under the plug (at least {BEND:.1f})")
    clear(run, a["antenna's SMA plug"], "the antenna's cable and the plug over it", 0.2)
    clear(run, k['keyboard'], "the antenna's cable and the keyboard", 0.3)
    x0, y0, x1, y1 = COIL
    long, wide = max(x1 - x0, y1 - y0), min(x1 - x0, y1 - y0)
    turns = 12 * (math.pi * (wide - 3 * WIRE) + 2 * (long - wide))
    say(turns > 900, f'the coil takes {turns / 10:.0f} cm of the metre of cable, bent to {wide / 2 - 2.5 * WIRE:.0f} mm at the tightest')

    print('\nScrewing the plug on, before the back cover is on')
    on = [('home, as far as it could go', TIGHT[0]), ('home', TIGHT[1]), ('off its thread', TIGHT[1] + REACH + 1)]
    for words, gap in on:
        for other, thing in {'the keyboard': k['keyboard'], 'the Tab5': k['Tab5'], 'the frame': f}.items():
            clear(plug(gap), thing, f'the plug {words}, and {other}', 0.5)
    for n in ('left', 'right'):
        clear(plug(), screw[f"SMA's {n} M2"][0], f"the plug home, and the head of the SMA's {n} M2", 0.3)

    print('\nThe screws')
    for name, (head, shank) in screw.items():
        sma = 'SMA' in name
        for other, part in {**m, **k, **a}.items():
            touches = other == ('SMA socket' if sma else 'board')
            if other != 'antenna plug' and (shared(head, part) > 1e-3 or apart(head, part) < 1.5):
                clear(head, part, f"{name}'s head and {other}" + (' (it presses there)' if touches else ''), 0.0 if touches else 0.1)
        clear(head, f, f"{name}'s head and frame", 0.0)
        if not sma:
            say(shared(shank, f) < 1e-3, f'{name} goes through the frame, {BACK * -1 + bounds(shank)[5]:.1f} into the Tab5')
    for long in M2_LONG:
        say(4 <= long - FLANGE[2] <= M2_DEEP - 0.5, f'an M2 x {long:.0f} holds the SMA by {long - FLANGE[2]:.1f} of thread, {M2_DEEP - long + FLANGE[2]:.1f} short of the hole\'s end')

    print('\nPrinted as it stands, the Tab5 side down')
    from OCP.TopAbs import TopAbs_FACE, TopAbs_REVERSED
    from OCP.TopoDS import TopoDS
    from OCP.GeomAbs import GeomAbs_SurfaceType
    e, off, steep = TopExp_Explorer(f, TopAbs_FACE), [], []
    while e.More():
        face = BRepAdaptor_Surface(TopoDS.Face(e.Current()))
        if face.GetType() == GeomAbs_SurfaceType.GeomAbs_Plane:
            d = face.Plane().Axis().Direction()
            up = -d.Z() * (-1 if e.Current().Orientation() == TopAbs_REVERSED else 1) * (1 if face.Plane().Direct() else -1)
            h = BACK - face.Plane().Location().Z()
            if abs(abs(up) - 1) < 1e-6 and abs(h / LAYER - round(h / LAYER)) > 1e-4:
                off.append(round(h, 3))
            if up < -math.cos(math.radians(45)) - 1e-6 and h > 1e-4:
                steep.append(round(h, 3))
        e.Next()
    say(not off, f'every level on the {LAYER} grid' + (f', but {off}' if off else ''))
    say(not steep, 'no overhang past 45 degrees' + (f', but at {steep}' if steep else ''))

    print('\nThe case')
    cover, housing = solids(HERE / 'case_back_cover_asa.step')[0], solids(HERE / 'case_front_housing_asa.step')[0]
    # The board, and the M3 heads on it, as high as the printed frame holds them
    high = module(lift=ON_FRAME - BOARD)
    heads = {f"{n}'s head": moved(h, 0, 0, THICK + BOARD - ON_FRAME) if 'M3' in n else h for n, (h, _) in screw.items()}
    clear(a['SMA socket'], high['board'], "the SMA's sleeve and the board on the printed frame", 0.15)
    stands = {'frame': f, **a, **high, **heads,
              'an M3 head in the fourth corner': rod(49, 49, ON_FRAME, 5.5, 3.0), 'the plug as near as it could be': plug(TIGHT[0])}
    for name, part in stands.items():
        clear(part, cover, f'{name} and the back cover', 0.25)
        clear(part, housing, f'{name} and the front housing', 0.25)
    clear(cable_run()[0], cover, "the antenna's cable on its way to the coil, and the back cover", 0.15)
    return bad


# ---- files -----------------------------------------------------------------------------------------------------------

NATURAL, TEAL, GOLD, STEEL, LILAC, SKY, ROSE = (0.96, 0.93, 0.84), (0.62, 0.82, 0.80), (0.93, 0.78, 0.40), (0.80, 0.83, 0.87), (0.86, 0.84, 0.92), (0.72, 0.84, 0.95), (0.95, 0.78, 0.74)


def fitted(f):
    """Everything in its place: name -> (solid, colour)."""
    out = {'GNSS frame (ASA)': (f, NATURAL)}
    out |= {f'GNSS {n}': (p, GOLD if 'SMA' in n else ROSE if 'cable' in n else SKY) for n, p in antenna().items()}
    out |= {f'GNSS {n}': (p, TEAL if n == 'board' else LILAC) for n, p in module().items()}
    return out | {f'GNSS screw, {n}': (fuse(*v), STEEL) for n, v in screws().items()}


def step_named(parts, path):
    """A STEP file whose parts keep their names and colours."""
    from OCP.Quantity import Quantity_Color, Quantity_TOC_sRGB
    from OCP.STEPCAFControl import STEPCAFControl_Writer
    from OCP.TCollection import TCollection_ExtendedString
    from OCP.TDataStd import TDataStd_Name
    from OCP.TDocStd import TDocStd_Document
    from OCP.TopLoc import TopLoc_Location
    from OCP.XCAFDoc import XCAFDoc_ColorSurf, XCAFDoc_DocumentTool
    doc = TDocStd_Document(TCollection_ExtendedString('XmlXCAF'))
    tool, colours = XCAFDoc_DocumentTool.ShapeTool_s(doc.Main()), XCAFDoc_DocumentTool.ColorTool_s(doc.Main())
    top = tool.NewShape()
    TDataStd_Name.Set_s(top, TCollection_ExtendedString('GNSS module, fitted'))
    for name, (shape, rgb) in parts.items():
        label = tool.AddShape(shape, False)
        TDataStd_Name.Set_s(label, TCollection_ExtendedString(name))
        colours.SetColor(label, Quantity_Color(*rgb, Quantity_TOC_sRGB), XCAFDoc_ColorSurf)
        TDataStd_Name.Set_s(tool.AddComponent(top, label, TopLoc_Location()), TCollection_ExtendedString(name))
    tool.UpdateAssemblies()
    w = STEPCAFControl_Writer()
    w.SetColorMode(True)
    w.SetNameMode(True)
    w.Transfer(doc, STEPControl_AsIs)
    w.Write(str(path))


def step(shape, path):
    w = STEPControl_Writer()
    w.Transfer(shape, STEPControl_AsIs)
    w.Write(str(path))


def printed(f):
    """On the bed, the Tab5 side down, larger across by what ASA shrinks."""
    t = gp_Trsf()
    t.SetRotation(gp_Ax1(gp_Pnt(MX + 27, 0, BACK), gp_Dir(0, 1, 0)), math.pi)
    s = moved(BRepBuilderAPI_Transform(f, t, True).Shape(), -MX - 27, -MY - 27, -BACK)
    g = gp_GTrsf()
    g.SetValue(1, 1, 1 + SHRINK_XY)
    g.SetValue(2, 2, 1 + SHRINK_XY)
    return BRepBuilderAPI_GTransform(s, g, True).Shape()


def picture(f, path):
    import numpy as np
    import vtk
    from OCP.BRep import BRep_Tool
    from OCP.TopAbs import TopAbs_FACE
    from OCP.TopLoc import TopLoc_Location
    from OCP.TopoDS import TopoDS

    def actor(shape, rgb):
        BRepMesh_IncrementalMesh(shape, 0.05, False, 0.2)
        pts, tris, e = vtk.vtkPoints(), vtk.vtkCellArray(), TopExp_Explorer(shape, TopAbs_FACE)
        while e.More():
            loc = TopLoc_Location()
            t = BRep_Tool.Triangulation_s(TopoDS.Face(e.Current()), loc)
            k = pts.GetNumberOfPoints()
            for i in range(1, t.NbNodes() + 1):
                p = t.Node(i).Transformed(loc.Transformation())
                pts.InsertNextPoint(p.X(), p.Y(), p.Z())
            for i in range(1, t.NbTriangles() + 1):
                tris.InsertNextCell(3)
                for j in t.Triangle(i).Get():
                    tris.InsertCellPoint(k + j - 1)
            e.Next()
        data = vtk.vtkPolyData()
        data.SetPoints(pts)
        data.SetPolys(tris)
        clean = vtk.vtkCleanPolyData()
        clean.SetInputData(data)
        edges = vtk.vtkFeatureEdges()
        edges.SetInputConnection(clean.GetOutputPort())
        edges.SetFeatureAngle(25)
        edges.ManifoldEdgesOff()
        out = []
        for source, colour, wide in ((clean, rgb, 1), (edges, (0.25, 0.28, 0.32), 2)):
            m = vtk.vtkPolyDataMapper()
            m.SetInputConnection(source.GetOutputPort())
            m.ScalarVisibilityOff()
            a = vtk.vtkActor()
            a.SetMapper(m)
            a.GetProperty().SetColor(*colour)
            a.GetProperty().SetLineWidth(wide)
            a.GetProperty().SetAmbient(0.35)
            a.GetProperty().SetDiffuse(0.7)
            out.append(a)
        return out

    k, parts = kit(), fitted(f)
    pale = (0.90, 0.92, 0.95)
    # In the open back cover, seen from the kit's side with the Tab5 and the keyboard taken off
    home = [(solids(HERE / 'case_back_cover_asa.step')[0], (0.93, 0.89, 0.80)), (k['battery'], (0.85, 0.88, 0.80)), *parts.values()]

    def out(name):
        return 14 if 'frame' in name else 44 if 'screw' in name else 30
    open_ = [(k['Tab5'], pale)] + [(moved(s, 0, 0, -out(n)), rgb) for n, (s, rgb) in parts.items()
                                   if n not in ('GNSS antenna', "GNSS antenna's SMA plug", "GNSS antenna's cable, coiled")]
    window = vtk.vtkRenderWindow()
    window.SetOffScreenRendering(1)
    window.SetSize(2100, 800)
    window.SetMultiSamples(8)
    mid = np.array([MX + 27, MY + 27, BACK - 4])
    for i, (scene, eye, zoom, about) in enumerate((([(f, NATURAL)], (60, 95, -110), 42, mid + [0, -7, 0]),
                                                  (open_, (-85, 100, -95), 62, mid + [8, 2, -14]),
                                                  (home, (-25, -70, 130), 80, np.array([64.0, 14.0, -20.0])))):
        r = vtk.vtkRenderer()
        r.SetViewport(i / 3, 0, (i + 1) / 3, 1)
        r.SetBackground(1, 1, 1)
        for shape, rgb in scene:
            for a in actor(shape, rgb):
                r.AddActor(a)
        c = r.GetActiveCamera()
        c.ParallelProjectionOn()
        c.SetFocalPoint(*about)
        c.SetPosition(*(about + np.array(eye)))
        c.SetViewUp(0, 1, 0)
        c.SetParallelScale(zoom)
        r.ResetCameraClippingRange()
        window.AddRenderer(r)
    window.Render()
    grab = vtk.vtkWindowToImageFilter()
    grab.SetInput(window)
    grab.ReadFrontBufferOff()
    w = vtk.vtkPNGWriter()
    w.SetFileName(str(path))
    w.SetInputConnection(grab.GetOutputPort())
    w.Write()


def main():
    f = frame()
    bad = check(f)
    step(f, HERE / 'gnss_frame_asa.step')
    step_named(fitted(f), HERE / 'gnss_frame_fit.step')
    p = printed(f)
    BRepMesh_IncrementalMesh(p, 0.01, False, 0.2)
    StlAPI_Writer().Write(p, str(HERE / 'print' / 'gnss_frame_asa.stl'))
    print('\nPrint file: ' + ' x '.join(f'{bounds(p)[i + 3] - bounds(p)[i]:.1f}' for i in range(3)) + f', from z {bounds(p)[2]:.2f}')
    if 'picture' in sys.argv:
        picture(f, HERE / 'gnss_frame.png')
    print(f"\n{'FAIL: ' + str(len(bad)) + ' of the checks' if bad else 'PASS'}")
    return bool(bad)


if __name__ == '__main__':
    sys.exit(main())

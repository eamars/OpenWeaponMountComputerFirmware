"""Builds the station's case around the parts that build_station_parts.py builds (ADR-035 step 7, case/plan.md).

A front housing and a back cover, both ASA, splash-resistant; a TPU 95A door over USB-C and a TPU 95A power button;
a station screen on the Tab5's screen, for the renders. Run it in the design that holds the parts, after the parts'
builder has been run (it uses that file's helpers):

    g = {'__name__': 'station_case'}
    exec(open(CASE_DIR + 'build_station_parts.py').read(), g)
    exec(open(CASE_DIR + 'build_station_case.py').read(), g)
    g['CASE_FILE'] = CASE_DIR + 'build_station_case.py'
    g['build_case']()

The frame is the parts': the screen faces +Z, the kit's front is z = 0, the Tab5's back z = -12; x 0..128 along the
long edge, y -52..80 from the keyboard's bottom edge to the Tab5's top edge. The front housing prints on its front
face (-Z up), the back cover on its back (+Z up), the door on its outer face (+X up), the button on its inner face
(-X up). Every level a part prints at is on the 0.2 mm layer grid from its bed. Colours are light, never dark.

The numbers under KIT are the kit's, not yet measured on a real one: measure them and change them here.
"""
import math
import os

# ---- KIT: the kit's numbers still to measure (plan.md, Not known yet) -----------------------------------------------
SCREEN = TAB5_SCREEN                    # the active area (the parts' builder)
KEY_FIELD = (4.5, -47.13, 123.5, -4.87)  # round the keys, 1.0 outside them (the keyboard's drawing)
TAB5_SCREW_DEPTH = 3.0                  # how far an M3 goes into a Tab5 back screw hole: at least 3 assumed (not given)
KEYBOARD_SCREW_DEPTH = 3.0              # the same, into the keyboard's M3 holes
POWER_BUTTON = TAB5_POWER_BUTTON        # the Tab5's power button: its centre (y, z) on the left edge (the parts')
POWER_BUTTON_PROUD = TAB5_POWER_BUTTON_PROUD     # how far its cap stands out of the edge
POWER_BUTTON_CAP = TAB5_POWER_BUTTON_OPENING     # the outline the wall's recess clears: its opening, round the cap
USB_C = (40.0, -8.5)                    # the USB-C port's centre (y, z) on the left edge
SMA = (61.0, -15.85)                    # the GNSS module's SMA axis (x, z), through the top edge
ANTENNA = 'outside'                     # 'outside': an SMA bulkhead hole in the top wall; 'inside': no hole
CAMERA = (123.55, 40.0, 5.0)            # the camera's centre (x, y) and Ø on the front (drawing)
MICS = [(23.5, 77.0), (57.2, 77.0)]     # the two microphones' centres (x, y) on the front (drawing), Ø1
OPEN_CAMERA = True                      # False closes the camera behind the front skin
OPEN_MICS = True                        # False closes the microphones behind the front skin

# ---- FIT: clearances, by design (plan.md, Fit by design) ------------------------------------------------------------
SIDE_GAP = 0.6          # wall to the kit's sides: still open at 0.7% shrink
FOAM_GAP = 0.6          # skin to the kit's face: a 1.0 foam strip squeezed to 0.6
SCREEN_MARGIN = 1.0     # the screen's opening outside the active area: still clear at full shrink and screw play
CAMERA_MARGIN = 1.0     # the camera's opening, a side, past its Ø5 window
LED_MARGIN = 0.5        # the LEDs' notch past their light, a side
MIC_HOLE = 1.5          # each microphone's hole, over its Ø1 port
BLOCK_GAP = 0.2         # the back cover's block to the housing's walls (printed to printed)
BACK_GAP = 0.2          # the block's top to the kit's back, outside the lands
BATTERY_GAP = 0.6       # round the battery (its drawing: ±0.2)
GNSS_GAP = 0.3          # round the GNSS module
TONGUE_GAP = 0.2        # the tongue in its groove, a side
BUTTON_GAP = 0.0        # the power button's inner face to the Tab5's button: just touching, no dead travel
BUTTON_CLEAR = 0.3      # the wall's recess round the Tab5's button, a side
DOOR_GAP = 0.1          # the USB-C door's edge in its pocket, a side
PLUG_FIT = 0.05         # the door's plug over the opening, a side: a light press fit in TPU
KEY_GAP = 0.15          # the back cover's key in the antenna slot, a side
SHRINK_XY = 0.0055      # ASA's shrink across the bed with the profile's no compensation (0.4-0.7 %): the print files
                        # for the ASA parts are made this much larger in X and Y, not in Z (the layer grid)

# ---- SHAPE ----------------------------------------------------------------------------------------------------------
# How the housing is held to the back cover. Whatever holds it must lie outside the kit's outline: the kit and the
# back cover's block go in through the parting line, so anything inside their outline below the kit is in their way.
# That leaves the wall and the gap. 'side_screws': flush countersunk M3 through the side walls into the block.
# 'snaps': 45° beads inside the walls in a groove round the block. 'wall_screws': walls thick enough to take M3
# from the back (8.2 mm: the counterbore clear of the back chamfer, the thread 1.9 mm from the room).
FASTENING = globals().get('FASTENING', 'side_screws')
WALL = 8.2 if FASTENING == 'wall_screws' else 2.4   # walls; 2.4 is 5 lines
SKIN = 1.6              # the front skin, 8 layers
FRONT = FOAM_GAP + SKIN  # the front face: 2.2 in front of the kit
PART = -22.4            # the parting line: below the SMA's nut, and low enough for the side screws' inserts
BACK = -29.4            # the back: 2.4 behind the battery's pocket floor
FLOOR = -27.0           # the battery pocket's floor: 0.5 behind the battery (-26.5)
X0, X1 = -SIDE_GAP - WALL, 128 + SIDE_GAP + WALL      # outside: -3.0 .. 131.0
Y0, Y1 = -52 - SIDE_GAP - WALL, 80 + SIDE_GAP + WALL  # -55.0 .. 83.0
R_OUT = 8.0             # corners in plan
R_ROOM = 4.6            # the room's corners: the Tab5's R4 and the keyboard's R5, plus the gap
FRONT_CHAMFER = 1.5     # 45°, round the front edge (on the bed)
OPENING_CHAMFER = 0.8   # 45°, round the screen's and the keys' openings
BACK_CHAMFER = 1.5      # 45°, round the back (on the bed), as the front
REVEAL = 0.4            # the V at the parting line: a 45° chamfer on each half's outer edge
BUTTON_IN = -POWER_BUTTON_PROUD - BUTTON_GAP   # the power button's inner face: -0.6, its bed (it prints on it)
BUTTON_FLANGE = 1.2     # the power button's flange, 6 layers
BUTTON_CAP = 1.6        # its cap, 8 layers, through the wall and out of it: 2.8 tall in all
BUTTON_SEAT = BUTTON_IN - BUTTON_FLANGE         # where the flange seats in the wall's recess: -1.8, 1.2 of wall outside it
BUTTON_OUT = BUTTON_SEAT - BUTTON_CAP           # the cap's face: -3.4, 0.4 out of the wall

# Screws. The kit to the back cover: six M3 into the Tab5's own back screw holes, two into the keyboard's; their
# heads (socket, Ø5.5) in Ø6.0 counterbores at the back (the owner's fit: smooth, clear enough). The housing to the
# back cover: see FASTENING.
KIT_SCREWS = [(4, 4), (4, 76), (77, 4), (77, 76), (124, 4), (124, 76), (16, -8), (112, -8)]
LAND_D = {(77, 76): 6.8, (124, 76): 7.6}   # the lands are Ø8; these two stand beside the battery
# The kit's screws: the longest standard M3 whose head stays under the back with the assumed thread, so the head sits in
# a shallow counterbore at the back (1.4 under it) and not down a deep bore; one length for all eight.
KIT_SCREW_LEN = 16.0
WEB = KIT_SCREW_LEN - min(TAB5_SCREW_DEPTH, KEYBOARD_SCREW_DEPTH)   # under the head, up to the kit's back: 13
M3_CLEAR, M3_HEAD_BORE, M3_TAP, M3_BUTTON_CB = 3.4, 6.0, 2.8, 6.0
# 'wall_screws': M3 x 10 button heads from the back, 4.9 from the outside (the counterbore 0.4 inside the chamfer).
HOUSING_SCREWS = [(X0 + 4.9, -40), (X0 + 4.9, 50), (X1 - 4.9, -40), (X1 - 4.9, 30), (64.0, Y0 + 4.9), (20.0, Y1 - 4.9)]
TAP_DEPTH = 5.0           # the tapped hole's depth from the parting line; an M3 x 10 goes 4.0 in
# 'side_screws': M3 x 8 countersunk (ISO 10642), on the left and right walls, (wall, along); centred 5.8 above the
# parting line: the countersink (Ø6.8) ends 2.0 above the seam's chamfer. Each goes into a brass insert in the
# block's side, whose seat keeps 2.05 to the block's top and 1.9 all round.
SIDE_SCREWS = [('L', -35), ('L', 15), ('L', 65), ('R', -35), ('R', 15), ('R', 65)]
SIDE_Z = PART + 5.8
SIDE_DEPTH = 6.0          # the insert's seat, deep in the block: the M3 x 8's tip stops 1.0 short of its floor
M3_INSERT = 4.7           # the seat for the Voron M3 x 5 x 4 heat-set insert
INSERT_D, INSERT_L = 5.0, 3.85   # the insert itself (the owner's model): pressed in flush with the block's face
M3_CSK = 6.8              # the countersink: ISO 10642 allows the head 6.72 across, so it sits flush or just below
# 'snaps': (wall, middle, length) of each bead; the bead 0.4 high at 45° both sides, so it prints face down and
# lets go to a firm pull. It stands 0.2 into the block's 0.2 gap: the wall springs 0.2 as the block passes.
BEADS = [('L', 15, 30), ('R', 15, 30), ('B', 64, 30), ('T', 37, 24)]
BEAD_Z, BEAD_H = PART + 3.6, 0.4

ASA = ('ASA natural', (240, 230, 205))
TPU = ('TPU 95A orange, light', (240, 140, 80))


def rect(x0, y0, x1, y1, r=0):
    return ('rect', x0, y0, x1, y1, r)


def bodies_of(c):
    return [c.bRepBodies.item(i) for i in range(c.bRepBodies.count)]


def chamfer_face_loops(c, body, v, dist, which='outer', axis='z', near=None):
    """Chamfers the loops of body's flat faces at axis = v: 'outer', 'inner' or 'all' of each face's loops; with
    near=(x, y, z) in mm, only the loops whose box holds that point."""
    edges = adsk.core.ObjectCollection.create()
    for f in body.faces:
        g = f.geometry
        if not isinstance(g, adsk.core.Plane):
            continue
        o = [g.origin.x, g.origin.y, g.origin.z][AX[axis]] * 10
        n = [g.normal.x, g.normal.y, g.normal.z][AX[axis]]
        if abs(o - v) < 1e-3 and abs(abs(n) - 1) < 1e-6:
            for lp in f.loops:
                if which == 'all' or (which == 'outer') == lp.isOuter:
                    if near:
                        bb = lp.boundingBox
                        lo = (bb.minPoint.x * 10, bb.minPoint.y * 10, bb.minPoint.z * 10)
                        hi = (bb.maxPoint.x * 10, bb.maxPoint.y * 10, bb.maxPoint.z * 10)
                        if not all(lo[i] - 1e-3 <= near[i] <= hi[i] + 1e-3 for i in range(3) if i != AX[axis]):
                            continue
                    for e in lp.edges:
                        edges.add(e)
    ch = c.features.chamferFeatures
    inp = ch.createInput2()
    inp.chamferEdgeSets.addEqualDistanceChamferEdgeSet(edges, VI.createByReal(dist / 10), True)
    return ch.add(inp)


def ring(c, name, axis, v0, v1, outer, inner, bodies):
    """Adds the band between two outlines (a tongue), from v0 to v1."""
    prism(c, name, axis, v0, v1, [outer], JOIN, bodies)
    prism(c, name + ' (inside)', axis, v0 - 0.1, v1, [inner], CUT, bodies_of(c))


def wall_frame(wall):
    """A wall's frame: (its normal axis, the axis along it, its inside face, its outside face, the sign into the room)."""
    return {'L': ('x', 'y', -SIDE_GAP, X0, 1), 'R': ('x', 'y', 128 + SIDE_GAP, X1, -1),
            'B': ('y', 'x', -52 - SIDE_GAP, Y0, 1), 'T': ('y', 'x', 80 + SIDE_GAP, Y1, -1)}[wall]


def through(axis, a, b, shapes, comp, name, bodies, op=CUT):
    """A prism between a and b along axis, whichever is larger."""
    return prism(comp, name, axis, min(a, b), max(a, b), shapes, op, bodies)


def outline(inset, r=None):
    return rect(X0 + inset, Y0 + inset, X1 - inset, Y1 - inset, (R_OUT - inset) if r is None else r)


def sharp_edges(body, pred, concave=False):
    """The body's convex (or concave) edges where two faces meet at a corner (90 degrees or so, not a chamfer's 45),
    for which pred(mid, n1, n2, edge) holds; mid in mm, n1 and n2 the faces' normals there."""
    out = adsk.core.ObjectCollection.create()
    for e in body.edges:
        if e.faces.count != 2:
            continue
        ok, ps, pe = e.evaluator.getParameterExtents()
        ok, mid = e.evaluator.getPointAtParameter((ps + pe) / 2)
        ns = []
        for f in e.faces:
            ok, prm = f.evaluator.getParameterAtPoint(mid)
            ok, n = f.evaluator.getNormalAtParameter(prm)
            ns.append((n.x, n.y, n.z))
        dot = sum(a * b for a, b in zip(*ns))
        if dot > math.cos(math.radians(50)):
            continue
        # n1 - n2 leaves a convex corner into the air and goes into the solid at a concave one
        d = [a - b for a, b in zip(*ns)]
        k = math.sqrt(sum(v * v for v in d)) or 1
        q = adsk.core.Point3D.create(mid.x + d[0] / k * 0.002, mid.y + d[1] / k * 0.002, mid.z + d[2] / k * 0.002)
        if (body.pointContainment(q) == adsk.fusion.PointContainment.PointInsidePointContainment) != concave:
            continue
        if pred((mid.x * 10, mid.y * 10, mid.z * 10), ns[0], ns[1], e):
            out.add(e)
    return out


ROUND_OUT, ROUND_IN = (0.8, 0.5, 0.3, 0.2), (0.3, 0.2)   # vertical edges' fillets, the first that fits
left_sharp = []


def _vertical(e):
    g = e.geometry
    if not isinstance(g, adsk.core.Line3D):
        return False
    a, b = g.startPoint, g.endPoint
    d = math.sqrt((a.x - b.x) ** 2 + (a.y - b.y) ** 2 + (a.z - b.z) ** 2)
    return d > 0 and abs(a.z - b.z) / d > 0.999


def _fillet(c, edges, r, name):
    inp = c.features.filletFeatures.createInput()
    inp.addConstantRadiusEdgeSet(edges, adsk.core.ValueInput.createByReal(r / 10), True)
    try:
        c.features.filletFeatures.add(inp).name = name
        return True
    except RuntimeError:
        return False


def _face_width(f, e):
    """How wide face f is across the vertical edge e at the edge's height, in mm: to the nearest other vertical edge of
    the face beside it, or the face's box where it has none."""
    def span(x):
        return min(x.startVertex.geometry.z, x.endVertex.geometry.z), max(x.startVertex.geometry.z, x.endVertex.geometry.z)
    lo, hi = span(e)
    p = e.startVertex.geometry
    best = None
    for x in f.edges:
        if x == e or not _vertical(x):
            continue
        a, b = span(x)
        if b <= lo + 1e-4 or a >= hi - 1e-4:
            continue
        q = x.startVertex.geometry
        d = math.hypot(q.x - p.x, q.y - p.y) * 10
        if d > 1e-3 and (best is None or d < best):
            best = d
    if best is not None:
        return best
    bb = f.boundingBox
    return max(bb.maxPoint.x - bb.minPoint.x, bb.maxPoint.y - bb.minPoint.y) * 10


def round_vertical(c, body, limit, part):
    """Fillets every sharp vertical edge (along the print's Z), with the edges tangent to it (a hole's mouth all
    round): outside corners at the first of ROUND_OUT that fits, inside ones at ROUND_IN, never more than half the
    narrower face beside the edge (a 0.8 rib keeps its ends). limit(mid) gives an edge's largest radius on purpose (0:
    left sharp), or None. An edge no radius fits is listed in left_sharp."""
    for concave, radii, kind in ((False, ROUND_OUT, 'outside'), (True, ROUND_IN, 'inside')):
        edges = sharp_edges(body, lambda m, n1, n2, e: _vertical(e) and limit(m) != 0, concave)
        spots = []   # (mid in mm, the radii that fit); edges go stale as their neighbours are filleted
        for i in range(edges.count):
            e = edges.item(i)
            cap = 0.5 * min(_face_width(f, e) for f in e.faces)
            ok, ps, pe = e.evaluator.getParameterExtents()
            ok, m = e.evaluator.getPointAtParameter((ps + pe) / 2)
            most = limit((m.x * 10, m.y * 10, m.z * 10))
            cap = min(cap, most) if most is not None else cap
            spots.append(((m.x * 10, m.y * 10, m.z * 10), [r for r in radii if r <= cap + 1e-6]))
        def at(spot):
            return lambda mm, n1, n2, e: _vertical(e) and all(abs(a - b) < 1e-3 for a, b in zip(mm, spot))
        # first all of a radius together, then the ones that failed one at a time down their ladder
        rest = []
        for r in radii:
            group = [s for s, fit in spots if fit and fit[0] == r]
            if not group:
                continue
            es = adsk.core.ObjectCollection.create()
            for s in group:
                for e in sharp_edges(body, at(s), concave):
                    es.add(e)
            if es.count and _fillet(c, es, r, 'Vertical edges, %s, r%.1f' % (kind, r)):
                continue
            rest += [(s, fit) for s, fit in spots if fit and fit[0] == r]
        rest += [(s, fit) for s, fit in spots if not fit]
        for s, fit in rest:
            done = False
            for r in fit:
                es = sharp_edges(body, at(s), concave)
                if es.count == 0 or _fillet(c, es, r, 'Vertical edge, %s, r%.1f' % (kind, r)):
                    done = True
                    break
            if not done and sharp_edges(body, at(s), concave).count:
                left_sharp.append('%s %s at (%.1f, %.1f, %.1f), widest fit %s' % (
                    part, kind, s[0], s[1], s[2], fit[0] if fit else 'under %.1f' % radii[-1]))


def soften(c, body, groups, vertical=lambda m: None, part=''):
    """Fillets the vertical edges (round_vertical), then chamfers each group of edges: groups = [(name, distance mm,
    pred)], one chamfer each, in order."""
    round_vertical(c, body, vertical, part)
    for name, dist, pred in groups:
        edges = sharp_edges(body, pred)
        if edges.count == 0:
            continue   # rounded already with a vertical edge's mouth
        inp = c.features.chamferFeatures.createInput2()
        inp.chamferEdgeSets.addEqualDistanceChamferEdgeSet(edges, adsk.core.ValueInput.createByReal(dist / 10), False)
        try:
            c.features.chamferFeatures.add(inp).name = name
        except RuntimeError as err:
            raise RuntimeError('soften: %s (%d edges, %.1f mm) failed: %s' % (name, edges.count, dist, str(err)[:80]))


def _near(a, b):
    return abs(a - b) < 1e-3


def front_housing():
    c = component('Case front housing (ASA)')
    h = prism(c, 'Case front housing (ASA)', 'z', PART, FRONT, [outline(0)])[0]
    chamfer_face_loops(c, h, FRONT, FRONT_CHAMFER, 'outer')
    # The room for the kit: the gap round its sides, the foam's gap in front.
    room = rect(-SIDE_GAP, -52 - SIDE_GAP, 128 + SIDE_GAP, 80 + SIDE_GAP, R_ROOM)
    prism(c, 'Room for the kit', 'z', PART - 0.1, FOAM_GAP, [room], CUT, [h])
    chamfer_face_loops(c, h, PART, REVEAL, 'outer')
    # The front: one opening over the screen and the keys, the camera's and the microphones' openings, chamfered. The
    # keyboard butts against the Tab5, so no strip of skin is kept between screen and keys: the opening runs on across
    # the Tab5's bottom bezel and the keyboard's top band, its speaker slot included. It is symmetric about the case's
    # middle: over the keyboard as wide as the keys; over the Tab5, from the seam up, as wide as the screen and
    # SCREEN_MARGIN past it on the side where it is nearer the edge, so no bezel shows beside it. The camera's opening
    # would leave under 1 mm of skin beside the screen's, so it is a lobe of it: a slot from the screen's edge, round
    # at the camera's end. A notch below the keys lets the keyboard's two LEDs show.
    m = SCREEN_MARGIN
    mid = (X0 + X1) / 2
    half = max(mid - (SCREEN[0] - m), SCREEN[2] + m - mid)
    keys = rect(mid - (mid - KEY_FIELD[0]), KEY_FIELD[1], mid + (mid - KEY_FIELD[0]), 0.0, 2.0)
    scr = rect(mid - half, -3.0, mid + half, SCREEN[3] + m, 2.0)   # its bottom corners inside the keys' part
    front = [keys, scr]
    if OPEN_CAMERA:
        cx, cy, cd = CAMERA
        r = cd / 2 + CAMERA_MARGIN
        front.append(rect(mid + half - 1.0, cy - r, cx + r, cy + r, r - 0.01))
    lx0, lx1 = KEYBOARD_LEDS[0] - 2.0 - LED_MARGIN, KEYBOARD_LEDS[-1] + 2.0 + LED_MARGIN
    front.append(rect(lx0, -52 + 2.0 - LED_MARGIN, lx1, KEY_FIELD[1] + 1.0, 1.0))
    if OPEN_MICS:
        front += [('circle', x, y, MIC_HOLE) for x, y in MICS]
    prism(c, 'Screen opening', 'z', FOAM_GAP - 0.1, FRONT + 0.1, front, CUT, [h])
    chamfer_face_loops(c, h, FRONT, OPENING_CHAMFER, 'inner')
    # What holds it to the back cover (FASTENING).
    if FASTENING == 'wall_screws':
        prism(c, 'Housing screw holes', 'z', PART - 0.1, PART + TAP_DEPTH,
              [('circle', x, y, M3_TAP) for x, y in HOUSING_SCREWS], CUT, [h])
    elif FASTENING == 'side_screws':
        for wall, a in SIDE_SCREWS:
            n, _, inside, outside, s = wall_frame(wall)
            through(n, outside - 0.1 * s, inside + 0.1 * s, [('circle', a, SIDE_Z, M3_CLEAR)], c, 'Side screw hole', [h])
            near = (outside, a, SIDE_Z) if n == 'x' else (a, outside, SIDE_Z)
            chamfer_face_loops(c, h, outside, (M3_CSK - M3_CLEAR) / 2, 'inner', n, near=near)
    elif FASTENING == 'snaps':
        for wall, a, length in BEADS:
            n, along, w, _, s = wall_frame(wall)
            k = lambda r: w + s * r
            z = BEAD_Z
            poly = [(k(-0.5), z - BEAD_H), (k(0), z - BEAD_H), (k(BEAD_H), z), (k(0), z + BEAD_H), (k(-0.5), z + BEAD_H)]
            prism(c, 'Snap bead', along, a - length / 2, a + length / 2, [('poly', poly)], JOIN, [h])
    # The tongue under the walls, into the back cover's groove: 0.8 wide, 0.8 deep, in the wall's middle.
    mid = WALL / 2
    ring(c, 'Tongue', 'z', PART - 0.8, PART, outline(mid - 0.4), outline(mid + 0.4), [h])
    # Drains, at the parting line: two at the bottom edge's corners, two at the top's.
    for x in (8.0, 112.0):
        prism(c, 'Drain', 'y', Y0 - 0.1, -52 - SIDE_GAP + 0.1, [rect(x, PART - 0.9, x + 8.0, PART + 1.0)], CUT, [h])
        prism(c, 'Drain', 'y', 80 + SIDE_GAP - 0.1, Y1 + 0.1, [rect(x, PART - 0.9, x + 8.0, PART + 1.0)], CUT, [h])
    # USB-C: a rounded opening; round it a pocket 1.2 deep for the door, its sides at 45° below a 0.4 rim (printed
    # face down, a straight pocket's top edge would be a 1.2 ledge); the tether's hole; a nail notch, a diamond.
    uy, uz = USB_C
    w_in, w_out = X0 + 1.2, -SIDE_GAP
    prism(c, 'USB-C opening', 'x', w_in - 0.1, w_out + 0.1, [rect(uy - 6.0, -11.8, uy + 6.0, -5.2, 3.2)], CUT, [h])
    prism(c, 'USB-C door pocket', 'x', X0 - 0.1, w_in, [door_outline(0.8)], CUT, [h])
    chamfer_face_loops(c, h, w_in, 0.8, 'outer', 'x', near=(w_in, uy, uz))
    prism(c, 'USB-C door tether hole', 'x', w_in - 0.1, w_out + 0.1, [('circle', uy + 9.0, uz, 2.0)], CUT, [h])
    ny = uy - 9.6
    prism(c, 'USB-C door nail notch', 'x', X0 - 0.1, X0 + 0.8,
          [('poly', [(ny - 1.4, uz), (ny, uz - 1.4), (ny + 1.4, uz), (ny, uz + 1.4)])], CUT, [h])
    # The power button: a rounded hole, and the recess on the inside for the cap's flange. The Tab5's own button
    # stands into the recess, so the recess clears its outline by BUTTON_CLEAR a side; R1.5 clears its ~R1 corners.
    by, bz = POWER_BUTTON
    prism(c, 'Power button hole', 'x', X0 - 0.1, BUTTON_SEAT, [rect(by - 3.4, -8.6, by + 3.4, -4.6, 1.9)], CUT, [h])
    ry, rz = POWER_BUTTON_CAP[0] / 2 + BUTTON_CLEAR, POWER_BUTTON_CAP[1] / 2 + BUTTON_CLEAR
    prism(c, 'Power button recess', 'x', BUTTON_SEAT, w_out + 0.1, [rect(by - ry, bz - rz, by + ry, bz + rz, 1.5)], CUT,
          [h])
    # The antenna's SMA bulkhead: a U-slot from the parting line, so the housing goes on over the adapter already
    # screwed to the module; the back cover's key fills the slot below the adapter, the bulkhead's nut covers it.
    if ANTENNA == 'outside':
        sx, sz = SMA
        prism(c, 'SMA bulkhead slot', 'y', 80 + SIDE_GAP - 0.1, Y1 + 0.1,
              [('circle', sx, sz, 6.5), rect(sx - 3.25, PART - 1.0, sx + 3.25, sz)], CUT, bodies_of(c))
    # The edges left sharp by the cuts above: softened where they show or where a part slides past them. Left sharp:
    # hole exits on inside faces, the USB-C plug's seat (its seal line), the skin's inside round the openings (the foam).
    drains = [(8, 16), (112, 120)]
    uy = USB_C[0]
    def housing_vertical(m):
        if _near(m[1], Y1) and 55 < m[0] < 67:
            return 0.3   # the antenna slot's outer mouth: the bulkhead's O-ring seals on this face
        if X0 - 0.01 < m[0] < w_out + 0.01 and uy - 6.1 < m[1] < uy + 6.1 and -10.6 < m[2] < -6.4:
            return 0     # the USB-C opening, both its mouths: the door's plug presses in it the whole way
        return None
    soften(c, h, [
        ('Power button hole', 0.3, lambda m, n1, n2, e: _near(m[0], X0) and 60 < m[1] < 73 and -13.6 < m[2] < -3.2),
        # the door pocket's rim, its nail notch left as cut (its edges are too short to chamfer)
        ('Door pocket rim', 0.3, lambda m, n1, n2, e: _near(m[0], X0) and 28 < m[1] < 56 and -13.6 < m[2] < -3.2
         and e.length * 10 > 1.5),
        ('Antenna slot and drains', 0.3, lambda m, n1, n2, e: (_near(m[1], Y1) or _near(m[1], Y0)) and (
            (ANTENNA == 'outside' and 55 < m[0] < 67) or any(a - 0.1 < m[0] < b + 0.1 for a, b in drains))),
        ('Tongue tip', 0.2, lambda m, n1, n2, e: _near(m[2], PART - 0.8)),
        ('Wall ends, inside', 0.4, lambda m, n1, n2, e: _near(m[2], PART) and -0.7 < m[0] < 128.7 and -52.7 < m[1] < 80.7),
    ], vertical=housing_vertical, part='front housing')
    look(h, *ASA)
    return h


def door_outline(grow):
    """The USB-C door pocket's floor, grown by grow a side."""
    uy = USB_C[0]
    return rect(uy - 8.8 - grow, -12.6 - grow, uy + 10.8 + grow, -4.4 + grow, 4.1 + grow)


def back_cover():
    c = component('Case back cover (ASA)')
    b = prism(c, 'Case back cover (ASA)', 'z', BACK, PART, [outline(0)])[0]
    chamfer_face_loops(c, b, BACK, BACK_CHAMFER, 'outer')
    chamfer_face_loops(c, b, PART, REVEAL, 'outer')
    # The groove for the housing's tongue (a sealed case puts an O-ring cord in it).
    mid = WALL / 2
    prism(c, 'Groove', 'z', PART - 1.0, PART + 0.1, [outline(mid - 0.4 - TONGUE_GAP)], CUT, [b])
    prism(c, 'Groove (inside)', 'z', PART - 1.0, PART, [outline(mid + 0.4 + TONGUE_GAP)], JOIN, bodies_of(c))
    b = bodies_of(c)[0]
    # The block: up inside the housing's walls to the kit's back, solid at a low infill.
    g = SIDE_GAP - BLOCK_GAP
    top = -12.0 - BACK_GAP
    block = rect(-g, -52 - g, 128 + g, 80 + g, R_ROOM - BLOCK_GAP)
    prism(c, 'Block', 'z', PART - 0.1, top, [block], JOIN, [b])
    # Under the keyboard's thinner part (its back at -9.8) the block comes up to 0.2 behind it, round its feet.
    prism(c, 'Under the keyboard', 'z', top, -9.8 - BACK_GAP, [rect(0.6, -51.4, 127.4, -18.2, 4.4)], JOIN, [b])
    prism(c, 'Keyboard feet', 'z', top - 0.2, -9.6,
          [rect(6.8, -49.4, 25.2, -44.6, 1.4), rect(102.8, -49.4, 121.2, -44.6, 1.4)], CUT, [b])
    # Lands under the kit's screws: the only places the kit's back touches.
    prism(c, 'Lands', 'z', top, -12.0, [('circle', x, y, LAND_D.get((x, y), 8.0)) for x, y in KIT_SCREWS], JOIN, [b])
    # Pockets: the GNSS module and its SMA, the battery, the battery's release button. A pocket that opens into another
    # or through the block's face runs on past it by its corner radius, so its walls meet that face square (filleted
    # after) and not at the end of a corner's arc, which leaves a knife edge.
    gg, bg = GNSS_GAP, BATTERY_GAP
    prism(c, 'GNSS pocket', 'z', -20.0, top + 0.1, [rect(27 - gg, 13 - gg, 81 + gg + 5 + gg, 67 + gg, 5 + gg)], CUT,
          [b])   # its right end inside the battery's pocket
    # The SMA's bracket is 16 wide; past it, room for the plug or a bulkhead adapter.
    prism(c, 'SMA pocket', 'z', -21.4, top + 0.1, [rect(SMA[0] - 8.3, 66.0, SMA[0] + 8.3, 80 + g + 1.1, 1.0)], CUT, [b])
    prism(c, 'Battery pocket', 'z', FLOOR, top + 0.1, [rect(81.08 - bg, 9.49 - bg, 119.48 + bg, 80 + g + 1.1, 1.0)],
          CUT, [b])
    prism(c, 'Release button pocket', 'z', -26.6, top + 0.1, [rect(121.1, 46.1, 126.3, 53.9, 1.0)], CUT, [b])
    # What holds the housing (FASTENING): the side screws' insert seats, the beads' grooves.
    if FASTENING == 'side_screws':
        for wall, a in SIDE_SCREWS:
            n, _, inside, _, s = wall_frame(wall)
            through(n, inside, inside + s * (BLOCK_GAP + SIDE_DEPTH), [('circle', a, SIDE_Z, M3_INSERT)], c,
                    'Side screw insert seat', [b])
    elif FASTENING == 'snaps':
        for wall, a, length in BEADS:
            n, along, w, _, s = wall_frame(wall)
            k = lambda r: w + s * r
            z = BEAD_Z
            poly = [(k(0.1), z - BEAD_H - 0.15), (k(BEAD_H + 0.15), z), (k(0.1), z + BEAD_H + 0.15)]
            prism(c, 'Snap groove', along, a - length / 2 - 0.5, a + length / 2 + 0.5, [('poly', poly)], CUT, [b])
    # The key that fills the antenna's slot below the bulkhead.
    if ANTENNA == 'outside':
        sx, sz = SMA
        key_top = BACK + 0.2 * int((sz - 3.25 - 0.1 - BACK) / 0.2)   # below the adapter's thread, on the grid
        prism(c, 'Antenna slot key', 'z', PART, key_top,
              [rect(sx - 3.25 + KEY_GAP, 80 + SIDE_GAP - BLOCK_GAP - 0.1, sx + 3.25 - KEY_GAP, Y1)], JOIN, [b])
    # The kit's screws: a bore from the back for the head, the stacked bridge layers, the hole through the web.
    seat = -12.0 - WEB
    prism(c, 'Kit screw bores', 'z', BACK - 0.1, seat, [('circle', x, y, M3_HEAD_BORE) for x, y in KIT_SCREWS], CUT, [b])
    prism(c, 'Kit screw bridge 1', 'z', seat, seat + 0.2,
          [rect(x - M3_HEAD_BORE / 2, y - M3_CLEAR / 2, x + M3_HEAD_BORE / 2, y + M3_CLEAR / 2) for x, y in KIT_SCREWS],
          CUT, [b])
    prism(c, 'Kit screw bridge 2', 'z', seat + 0.2, seat + 0.4,
          [rect(x - M3_CLEAR / 2, y - M3_CLEAR / 2, x + M3_CLEAR / 2, y + M3_CLEAR / 2) for x, y in KIT_SCREWS],
          CUT, [b])
    prism(c, 'Kit screw holes', 'z', seat + 0.4, -11.9, [('circle', x, y, M3_CLEAR) for x, y in KIT_SCREWS], CUT, [b])
    # The housing's screws from the back ('wall_screws'): counterbore, bridge layers, the hole up to the parting line.
    if FASTENING == 'wall_screws':
        cb, hs = BACK + 1.8, HOUSING_SCREWS
        prism(c, 'Housing screw counterbores', 'z', BACK - 0.1, cb, [('circle', x, y, M3_BUTTON_CB) for x, y in hs], CUT, [b])
        prism(c, 'Housing screw bridge 1', 'z', cb, cb + 0.2,
              [rect(x - 3.0, y - M3_CLEAR / 2, x + 3.0, y + M3_CLEAR / 2) for x, y in hs], CUT, [b])
        prism(c, 'Housing screw bridge 2', 'z', cb + 0.2, cb + 0.4,
              [rect(x - M3_CLEAR / 2, y - M3_CLEAR / 2, x + M3_CLEAR / 2, y + M3_CLEAR / 2) for x, y in hs], CUT, [b])
        prism(c, 'Housing screw holes', 'z', cb + 0.4, PART + 0.1, [('circle', x, y, M3_CLEAR) for x, y in hs], CUT, [b])
    chamfer_face_loops(c, b, BACK, 0.4, 'inner')
    # Lead-ins where the kit and the inserts meet the cover; hidden steps in the pockets and the bores' bridge layers
    # stay sharp. Not the groove's mouth: 0.2 mm from the seam's V, a chamfer there leaves a knife edge; the tongue's
    # chamfered tip is its lead-in.
    groups = [
        ('Block top and pocket mouths', 0.4, lambda m, n1, n2, e: _near(m[2], -12.2)),
        ('Lands', 0.2, lambda m, n1, n2, e: _near(m[2], -12.0)),
        ('Keyboard plateau', 0.4, lambda m, n1, n2, e: _near(m[2], -10.0)),
    ]
    if FASTENING == 'side_screws':
        groups.append(('Insert seat mouths', 0.4, lambda m, n1, n2, e: (_near(m[0], -SIDE_GAP + BLOCK_GAP) or
                       _near(m[0], 128 + SIDE_GAP - BLOCK_GAP)) and abs(m[2] - SIDE_Z) < M3_INSERT / 2 + 0.1))
    if ANTENNA == 'outside':
        kt = BACK + 0.2 * int((SMA[1] - 3.25 - 0.1 - BACK) / 0.2)   # the key's top, as cut above
        groups.append(('Antenna key', 0.2, lambda m, n1, n2, e: 55 < m[0] < 67 and m[1] > 80.2 and (
            _near(m[2], kt) or (_near(m[1], Y1) and abs(n1[2]) < 0.01 and abs(n2[2]) < 0.01))))
    # the bores' stacked bridge layers: one layer each, inside the bore
    soften(c, b, groups, vertical=lambda m: 0 if seat - 0.01 < m[2] < seat + 0.41 else None, part='back cover')
    look(b, *ASA)
    return b


def usb_c_door():
    """A flush plug: its face in the pocket, the plug in the opening, a pin through the tether hole with a knob behind
    the wall, so the door hangs on it when open."""
    c = component('Case USB-C door (TPU 95A)')
    uy, uz = USB_C
    w_in = X0 + 1.2
    d = prism(c, 'Case USB-C door (TPU 95A)', 'x', X0, w_in, [door_outline(0.8 - DOOR_GAP)])[0]
    chamfer_face_loops(c, d, w_in, 0.8, 'outer', 'x')
    f = PLUG_FIT
    prism(c, 'Plug', 'x', w_in, -SIDE_GAP, [rect(uy - 6.0 - f, -11.8 - f, uy + 6.0 + f, -5.2 + f, 3.2 + f)], JOIN, [d])
    chamfer_face_loops(c, d, -SIDE_GAP, 0.3, 'outer', 'x')
    prism(c, 'Tether pin', 'x', w_in, -SIDE_GAP, [('circle', uy + 9.0, uz, 1.8)], JOIN, [d])
    prism(c, 'Tether knob', 'x', -SIDE_GAP, -0.4, [('circle', uy + 9.0, uz, 2.4)], JOIN, [d])
    prism(c, 'Tether knob rim', 'x', -0.4, -0.2, [('circle', uy + 9.0, uz, 3.0)], JOIN, [d])
    chamfer_face_loops(c, d, X0, 0.2, 'outer', 'x')
    look(d, *TPU)
    return d


def power_button():
    """A cap through the wall, standing out of it; its flange inside, in the wall's recess, kept there by the Tab5's
    button, which it just touches (BUTTON_GAP)."""
    c = component('Case power button (TPU 95A)')
    by, bz = POWER_BUTTON
    k = prism(c, 'Case power button (TPU 95A)', 'x', BUTTON_SEAT, BUTTON_IN, [rect(by - 3.7, -9.6, by + 3.7, -3.6, 2.3)])[0]
    prism(c, 'Cap', 'x', BUTTON_OUT, BUTTON_SEAT, [rect(by - 3.25, -8.45, by + 3.25, -4.75, 1.75)], JOIN, [k])
    chamfer_face_loops(c, k, BUTTON_IN, 0.4, 'outer', 'x')
    chamfer_face_loops(c, k, BUTTON_OUT, 0.3, 'outer', 'x')   # the cap's face
    look(k, *TPU)
    return k


def show_screen(png='screen_35.2_stage.png'):
    """Shows a station screen (1280 x 720, cut from its board) on the Tab5's screen, for the renders. Fusion's API has
    no decal: a copy of the library's "Fabric (White)", its picture swapped for the screen and its bump made flat, is
    projected onto the screen's face. Its tile is sized in mm, but its offset is counted in inches from the face's
    centre; the two offsets below were set by looking, and put the picture's edges on the active area's to about
    0.5 mm."""
    folder = os.path.dirname(os.path.abspath(CASE_FILE))
    name = 'Screen, station stage'
    ap = des.appearances.itemByName(name)
    if not ap:
        lib = app.materialLibraries.itemByName('Fusion Appearance Library')
        ap = des.appearances.addByCopy(lib.appearances.itemByName('Fabric (White)'), name)
    flat = os.path.join(folder, 'flat_normal.png')
    adsk.core.AppearanceTextureProperty.cast(ap.appearanceProperties.itemById('surface_normal')).value \
        .changeTextureImage(flat)
    for pid in ('opaque_albedo', 'surface_albedo'):
        tex = adsk.core.ColorProperty.cast(ap.appearanceProperties.itemById(pid)).connectedTexture
        tex.changeTextureImage(os.path.join(folder, png))
        props = tex.properties
        for key, value in (('texture_ScaleLock', False), ('texture_RealWorldScaleX', 110.7),
                           ('texture_RealWorldScaleY', 62.3), ('texture_RealWorldOffsetX', 54.472),
                           ('texture_RealWorldOffsetY', 33.114), ('unifiedbitmap_Blur', 0.0),
                           ('unifiedbitmap_RGBAmount', 1.15)):
            props.itemById(key).value = value
    for c in des.allComponents:
        for b in c.bRepBodies:
            if b.name == 'Screen (active area)':
                b.appearance = ap
                tm = adsk.core.ProjectedTextureMapControl.cast(b.textureMapControl)
                tm.projectedTextureMapType = adsk.core.ProjectedTextureMapTypes.PlanarTextureMapProjection


# The parts as printed: (component, file, the model's axis that points up on the bed, scaled for ASA's shrink).
PRINT = [('Case front housing (ASA)', 'case_front_housing_asa', '-Z', True),
         ('Case back cover (ASA)', 'case_back_cover_asa', '+Z', True),
         ('Case USB-C door (TPU 95A)', 'case_usb_c_door_tpu95a', '+X', False),
         ('Case power button (TPU 95A)', 'case_power_button_tpu95a', '-X', False)]


def export_parts(folder=None):
    """Writes each part twice: <file>.step at its true size in the model's frame, for CAD; print/<file>.stl turned
    to its print orientation on z = 0, the ASA parts made larger by SHRINK_XY in X and Y, for the slicer as it is."""
    import struct, tempfile
    folder = folder or os.path.dirname(os.path.abspath(CASE_FILE))
    os.makedirs(os.path.join(folder, 'print'), exist_ok=True)
    em = des.exportManager
    turn = {'+Z': lambda x, y, z: (x, y, z), '-Z': lambda x, y, z: (x, -y, -z),
            '+X': lambda x, y, z: (-z, y, x), '-X': lambda x, y, z: (z, y, -x)}
    occs = {o.component.name: o for o in root.occurrences}
    for name, f, up, asa in PRINT:
        o = occs[name]
        em.execute(em.createSTEPExportOptions(os.path.join(folder, f + '.step'), o.component))
        tmp = os.path.join(tempfile.gettempdir(), f + '_model.stl')
        op = em.createSTLExportOptions(o.bRepBodies.item(0), tmp)
        op.meshRefinement = adsk.fusion.MeshRefinementSettings.MeshRefinementHigh
        em.execute(op)
        b = open(tmp, 'rb').read()
        n = struct.unpack('<I', b[80:84])[0]
        k = 1 / (1 - SHRINK_XY) if asa else 1.0
        tris = []
        for i in range(n):
            v = struct.unpack('<12f', b[84 + 50 * i:84 + 50 * i + 48])
            tris.append([turn[up](*v[j:j + 3]) for j in (0, 3, 6, 9)])
        z0 = min(q[2] for tr in tris for q in tr[1:])
        out = bytearray(('%s, printed %s up, XY x %.4f' % (f, up, k)).encode().ljust(80)[:80]) + struct.pack('<I', n)
        for tr in tris:
            out += struct.pack('<3f', *tr[0])
            for q in tr[1:]:
                out += struct.pack('<3f', q[0] * k, q[1] * k, q[2] - z0)
            out += bytes(2)
        open(os.path.join(folder, 'print', f + '.stl'), 'wb').write(out)
        os.remove(tmp)
        print('exported', f, up, 'x %.4f' % k)


# ---- The bought screws and inserts ------------------------------------------------------------------------------------
# From the owner's Fusion fastener library when this account can reach it (each part's origin where its head or its wide
# end seats, as measured there); otherwise modelled here to the standards' largest sizes, so the checks still see what
# goes in.
LIBRARY = ('Admin Project', 'Fasterners')
LIB_KIT_SCREW = 'M3x%d SHCS' % KIT_SCREW_LEN
LIB_HOUSING_SCREW, LIB_INSERT = 'M3x8 FHCS', 'VORON2.4_Assembly_M3 Threaded Insert'
LIB_FHCS_HEAD_D, LIB_FHCS_HEAD_H = 6.0, 1.86   # the library's countersunk head: its top 1.86 behind its origin
LIB_FHCS_BAND = LIB_FHCS_HEAD_H - (LIB_FHCS_HEAD_D - 3.0) / 2   # the straight band above its 90° cone
ISO4762_M3 = {'head_d': 5.5, 'head_h': 3.0, 'socket': 2.5, 'socket_depth': 1.3}    # socket head cap screw
ISO10642_M3 = {'head_d': 6.72, 'head_h': 1.86, 'socket': 2.0, 'socket_depth': 1.1}  # countersunk socket head
SCREW_LEN = 8.0
KIT_SCREW_COMP = 'Case screws, kit (M3 x %d ISO 4762)' % KIT_SCREW_LEN
HOUSING_SCREW_COMP = 'Case screws, housing %s (M3 x 8 ISO 10642)'
INSERT_COMP = 'Case inserts, %s (M3 x 5 x 4 heat-set)'


def screw_body(tbm, origin, axis, sign, countersunk):
    """One M3 x 8 as a temporary body: its head's top face at origin (mm), the shank going sign along axis."""
    k = AX[axis]
    def pt(d, u=0.0, v=0.0):
        q = list(origin)
        q[k] += sign * d
        o = [i for i in range(3) if i != k]
        q[o[0]] += u
        q[o[1]] += v
        return adsk.core.Point3D.create(q[0] / 10, q[1] / 10, q[2] / 10)
    s = ISO10642_M3 if countersunk else ISO4762_M3
    if countersunk:
        body = tbm.createCylinderOrCone(pt(0), s['head_d'] / 20, pt(s['head_h']), 0.15)
    else:
        body = tbm.createCylinderOrCone(pt(0), s['head_d'] / 20, pt(s['head_h']), s['head_d'] / 20)
    shank_from = s['head_h'] - 0.05 if countersunk else s['head_h'] - 0.05
    shank_to = SCREW_LEN if countersunk else s['head_h'] + KIT_SCREW_LEN
    tbm.booleanOperation(body, tbm.createCylinderOrCone(pt(shank_from), 0.15, pt(shank_to), 0.15),
                         adsk.fusion.BooleanTypes.UnionBooleanType)
    # the hex socket: three boxes, 60 degrees apart, the size across flats
    af, dep = s['socket'], s['socket_depth']
    o = [i for i in range(3) if i != k]
    hexa = None
    for i in range(3):
        a = math.radians(60 * i)
        d1 = [0.0, 0.0, 0.0]; d1[o[0]] = math.cos(a); d1[o[1]] = math.sin(a)
        d2 = [0.0, 0.0, 0.0]; d2[k] = 1.0
        c = pt(dep / 2)
        box = tbm.createBox(adsk.core.OrientedBoundingBox3D.create(
            c, adsk.core.Vector3D.create(*d1), adsk.core.Vector3D.create(*d2), af / 10, (dep + 0.2) / 10,
            af / math.sqrt(3) * 2 / 10))
        if hexa is None:
            hexa = box
        else:
            tbm.booleanOperation(hexa, box, adsk.fusion.BooleanTypes.IntersectionBooleanType)
    tbm.booleanOperation(body, hexa, adsk.fusion.BooleanTypes.DifferenceBooleanType)
    return body


def add_bodies(name, bodies):
    c = component(name)
    bf = c.features.baseFeatures.add()
    bf.startEdit()
    for b in bodies:
        c.bRepBodies.add(b, bf)
    bf.finishEdit()
    lib = app.materialLibraries.itemByName('Fusion Appearance Library')
    steel = lib.appearances.itemByName('Steel - Satin') if lib else None
    for b in c.bRepBodies:
        b.name = name.split(' (')[0]
        if steel:
            b.appearance = steel
    return c


_library = {}


def library_files():
    """{name: [data files]} in the owner's fastener library, or {} when this account has no such folder."""
    if not _library:
        for proj in app.data.dataProjects:
            if proj.name != LIBRARY[0]:
                continue
            for f in proj.rootFolder.dataFolders:
                if f.name == LIBRARY[1]:
                    for d in f.dataFiles:
                        _library.setdefault(d.name, []).append(d)
        _library.setdefault(None, [])
    return _library


def _frame(origin, ax_x, ax_y, ax_z):
    m = adsk.core.Matrix3D.create()
    m.setWithCoordinateSystem(adsk.core.Point3D.create(*[v / 10 for v in origin]),
                              adsk.core.Vector3D.create(*ax_x), adsk.core.Vector3D.create(*ax_y),
                              adsk.core.Vector3D.create(*ax_z))
    return m


def link_parts(name, part, frames):
    """A component holding one linked copy of the library's part at each frame; None when the library lacks it. Of
    two files of one name, the one whose origin is on the part (where it seats) is taken."""
    files = library_files().get(part, [])
    if not files:
        return None
    c = component(name)
    o = frames[0].getAsCoordinateSystem()[0]
    for df in files:
        first = c.occurrences.addByInsert(df, frames[0], True)
        bodies = _occ_bodies(first)
        if bodies and bodies[0].boundingBox.contains(o):
            for m in frames[1:]:
                c.occurrences.addByInsert(df, m, True)
            return c
        first.deleteMe()
    [x for x in root.occurrences if x.component.name == name][0].deleteMe()
    return None


def fasteners():
    """The kit's eight socket heads, seated on the web in their bores, and the housing's six countersunk heads, flush
    in their countersinks, one component a wall, so each step of the assembly can move them as they go in."""
    tbm = adsk.fusion.TemporaryBRepManager.get()
    seat = -12.0 - WEB
    used = []
    # the library's screws lie along their x, the head's underside at the origin: x to +z, under the kit
    if link_parts(KIT_SCREW_COMP, LIB_KIT_SCREW,
                  [_frame((x, y, seat), (0, 0, 1), (1, 0, 0), (0, 1, 0)) for x, y in KIT_SCREWS]):
        used.append('kit screws')
    else:
        add_bodies(KIT_SCREW_COMP, [screw_body(tbm, (x, y, seat - ISO4762_M3['head_h']), 'z', 1, False)
                                    for x, y in KIT_SCREWS])
    if FASTENING == 'side_screws':
        # the head sits where its Ø6.72 meets the Ø6.8 countersink: (6.8 - 6.72) / 2 in from the face
        for wall, side in (('L', 'left'), ('R', 'right')):
            n, _, inside, _, s = wall_frame(wall)
            face = inside + s * BLOCK_GAP
            # the library's insert lies along its z, pilot end at the origin and its wide end 3.85 behind: z inward
            if link_parts(INSERT_COMP % side, LIB_INSERT,
                          [_frame((face + s * INSERT_L, a, SIDE_Z), (0, 0, 1), (0, -s, 0), (s, 0, 0))
                           for w, a in SIDE_SCREWS if w == wall]):
                used.append('inserts, ' + side)
            # its cone seats on the 90° countersink: the cone's Ø6.0 where the countersink is Ø6.0, (6.8 - 6.0) / 2 in,
            # and the head's top a band's height above that; x inward
            top = (M3_CSK - LIB_FHCS_HEAD_D) / 2 - LIB_FHCS_BAND
            if link_parts(HOUSING_SCREW_COMP % side, LIB_HOUSING_SCREW,
                          [_frame((wall_frame(wall)[3] + s * (top + LIB_FHCS_HEAD_H), a, SIDE_Z), (s, 0, 0),
                                  (0, s, 0), (0, 0, 1)) for w, a in SIDE_SCREWS if w == wall]):
                used.append('housing screws, ' + side)
        inserts = {'L': [], 'R': []}
        for wall, a in SIDE_SCREWS:
            if ('inserts, ' + ('left' if wall == 'L' else 'right')) in used:
                continue
            n, _, inside, _, s = wall_frame(wall)
            face = inside + s * BLOCK_GAP
            k = AX[n]
            def pt(d, r=0.0):
                q = [0.0, a, SIDE_Z] if n == 'x' else [a, 0.0, SIDE_Z]
                q[k] = face + s * d
                return adsk.core.Point3D.create(q[0] / 10, q[1] / 10, q[2] / 10)
            ins = tbm.createCylinderOrCone(pt(0), INSERT_D / 20, pt(INSERT_L), INSERT_D / 20)
            # its bore at the thread's minor diameter, so the check sees the screw take the thread
            tbm.booleanOperation(ins, tbm.createCylinderOrCone(pt(-0.1), 0.125, pt(INSERT_L + 0.1), 0.125),
                                 adsk.fusion.BooleanTypes.DifferenceBooleanType)
            inserts[wall].append(ins)
        lib = app.materialLibraries.itemByName('Fusion Appearance Library')
        brass = lib.appearances.itemByName('Brass - Polished') if lib else None
        for wall, side in (('L', 'left'), ('R', 'right')):
            if not inserts[wall]:
                continue
            c = add_bodies(INSERT_COMP % side, inserts[wall])
            for b in c.bRepBodies:
                if brass:
                    b.appearance = brass
        for wall in ('L', 'R'):
            if ('housing screws, ' + ('left' if wall == 'L' else 'right')) in used:
                continue
            n, along, inside, outside, s = wall_frame(wall)
            sink = (M3_CSK - ISO10642_M3['head_d']) / 2
            add_bodies(HOUSING_SCREW_COMP % ('left' if wall == 'L' else 'right'),
                       [screw_body(tbm, (outside + s * sink, a, SIDE_Z), n, s, True)
                        for w, a in SIDE_SCREWS if w == wall])
    print('from the fastener library: ' + (', '.join(used) if used else 'none (modelled here)'))


def _label(b):
    """A body by where it is: its own name, or for a part linked inside a group, the group and the part's number."""
    o = b.assemblyContext
    if o is None or o.assemblyContext is None:
        return b.name
    return '%s, #%s' % (o.assemblyContext.component.name.split(' (')[0], o.name.rsplit(':', 1)[-1])


def _occ_bodies(o):
    """Every body under an occurrence, linked parts inside it included; keep-outs left out."""
    out = [b for b in o.bRepBodies if not b.name.startswith('Keep-out')]
    for c in o.childOccurrences:
        out += _occ_bodies(c)
    return out


def _holding(bodies, p):
    """The body of bodies that p lies in or on."""
    out = adsk.fusion.PointContainment.PointOutsidePointContainment
    for b in bodies:
        if b.boundingBox.contains(p) and b.pointContainment(p) != out:
            return b
    return None


def _clashes(moving, still):
    """Every touch between a body in moving and one in still: {(moving label, still label): mm3}. Fusion gives a linked
    part's body back without the occurrence it is in, so each touch is matched to its two bodies by where it is."""
    coll = adsk.core.ObjectCollection.create()
    for b in moving + still:
        coll.add(b)
    res = des.analyzeInterference(des.createInterferenceInput(coll))
    out = {}
    for i in range(res.count):
        ib = res.item(i).interferenceBody
        p = ib.faces.item(0).pointOnFace
        one, two = _holding(moving, p), _holding(still, p)
        if one is None or two is None:
            continue
        key = (_label(one), _label(two))
        out[key] = out.get(key, 0) + ib.volume * 1000
    return out


def _bodies(pred):
    return [b for o in root.occurrences if pred(o.component.name) for b in _occ_bodies(o)]


def fastener_check():
    """Each screw on its way in and home: what it touches. A screw should touch only what it threads into, and only
    over its last few millimetres: the kit (its own holes, modelled 2 deep, so the rest shows as a touch) or, for the
    housing's, its brass insert (modelled at the thread's minor diameter). The inserts go in with the cover."""
    report = []
    def walk(comp_name, axis, sign, steps, still_pred, label):
        occ = [o for o in root.occurrences if o.component.name == comp_name][0]
        screws = _occ_bodies(occ)
        still = _bodies(still_pred)
        first = {}
        try:
            for off in steps:
                m = adsk.core.Matrix3D.create()
                v = [0.0, 0.0, 0.0]; v[AX[axis]] = -sign * off / 10
                m.translation = adsk.core.Vector3D.create(*v)
                occ.transform = m
                for (a, b), vol in _clashes(screws, still).items():
                    first[b] = max(first.get(b, 0), off)
                    if off == 0:
                        report.append('%s home: touches %s, %.1f mm3' % (label, b, vol))
        finally:
            occ.transform = adsk.core.Matrix3D.create()
        for b, off in sorted(first.items()):
            report.append('%s: first touches %s %g mm short of home' % (label, b, off))
        if not first:
            report.append('%s: touches nothing on the way in' % label)
    steps = (20, 12, 8, 6, 5, 4, 3, 2, 1, 0.5, 0)
    # step 3: the kit screws from the back, through the cover, into the kit (the housing not yet on)
    walk(KIT_SCREW_COMP, 'z', 1, steps,
         lambda n: not n.startswith(('Case front', 'Case USB', 'Case power', 'Case screws', 'Screen')), 'kit screws')
    for side in ('left', 'right'):
        name = HOUSING_SCREW_COMP % side
        if any(o.component.name == name for o in root.occurrences):
            sgn = 1 if side == 'left' else -1
            walk(name, 'x', sgn, steps, lambda n: not n.startswith('Case screws'), 'housing screws, ' + side)
    for line in report:
        print(line)
    return report


def assembly_check(steps=(24, 20, 16, 12, 10, 8, 6, 4, 3, 2, 1, 0.5, 0)):
    """Walks assembly step 4: the kit on its back cover slides into the housing (with its door and button) along the
    kit's axis, and at each distance short of home lists what touches. Something touching on the way in is a dead end
    (or, for 'snaps', the beads springing the walls). Keep-outs are left out; the transforms are put back."""
    house, moving, movocc = [], [], []
    for o in root.occurrences:
        if o.component.name.startswith('Case screws, housing'):
            continue   # they go in at step 5
        bs = _occ_bodies(o)
        if o.component.name.startswith(('Case front', 'Case USB', 'Case power')):
            house += bs
        else:
            moving += bs
            movocc.append(o)
    found = {}
    try:
        for off in steps:
            m = adsk.core.Matrix3D.create()
            m.translation = adsk.core.Vector3D.create(0, 0, -off / 10)
            for o in movocc:
                o.transform = m
            for (b, a), vol in _clashes(moving, house).items():
                k = (a, b)
                if k not in found or vol > found[k][1]:
                    found[k] = (off, vol)
    finally:
        for o in movocc:
            o.transform = adsk.core.Matrix3D.create()
    for (a, b), (off, vol) in sorted(found.items()):
        print('step 4: %s touches %s, %.2f mm3 at %g mm short of home' % (a, b, vol, off))
    print('step 4: the kit and cover go in clear' if not found else 'step 4: %d contacts on the way in' % len(found))
    return found


def build_case():
    for occ in [o for o in root.occurrences if o.component.name.startswith(('Case', 'Port door'))]:
        occ.deleteMe()
    del left_sharp[:]
    front_housing()
    print('built the front housing')
    back_cover()
    print('built the back cover')
    usb_c_door()
    power_button()
    print('built the USB-C door and the power button')
    show_screen()
    print("the screen shows the station's stage")
    fasteners()
    print('the screws are in')
    print('vertical edges no fillet fits: ' + ('; '.join(left_sharp) if left_sharp else 'none'))
    print('kit screws: M3 x %.0f (socket heads), %.0f into the Tab5 and the keyboard' % (KIT_SCREW_LEN, KIT_SCREW_LEN - WEB))

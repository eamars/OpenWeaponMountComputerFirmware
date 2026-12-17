"""Builds the station's case around the parts that build_station_parts.py builds (ADR-035 step 7, case/plan.md).

One ASA rear shell that encloses the back, the battery and the GNSS module; four TPU 95A corner bumpers; a TPU 95A
door over the left edge's ports. Run it in the design that holds the parts, after the parts' builder has been run
(it uses that file's helpers):

    g = {'__name__': 'station_case'}
    exec(open(CASE_DIR + 'build_station_parts.py').read(), g)
    exec(open(CASE_DIR + 'build_station_case.py').read(), g)
    g['build_case']()

The frame is the parts': the screen faces +Z, the front is z = 0, the Tab5's back z = -12; x 0..128 along the long
edge, y -52..80 from the keyboard's bottom edge to the Tab5's top edge. The shell prints on its back (+Z up), the
bumpers on their front lip (-Z up), the door on its flange (+X up).
"""

INTERSECT = adsk.fusion.FeatureOperations.IntersectFeatureOperation

# The kit's outline and the shell around it.
KX0, KX1, KY0, KY1 = 0.0, 128.0, -52.0, 80.0
GAP = 0.3                    # the kit in the shell, each side
WALL = 2.4                   # the shell's walls (5 lines at 0.457 + 0.5)
FLOOR_IN = -27.0             # the floor's inside: 0.5 behind the battery's back (-26.5)
BACK = FLOOR_IN - WALL       # the back, on the bed: -29.4
SX0, SX1 = KX0 - GAP - WALL + 0.3, KX1 + GAP + WALL - 0.3   # walls 2.4 outside a 0.3 gap: -2.4 .. 130.4
SY0, SY1 = KY0 - GAP - WALL + 0.3, KY1 + GAP + WALL - 0.3   # -54.4 .. 82.4
SR = 6.0                     # the shell's outside corners
BACK_CHAMFER = 2.0           # 45°, round the back's edge
GROOVE_Z = (-14.4, -13.4)    # the line round the shell where the bumpers catch: 15.0 to 16.0 above the bed

# The screws, from the back: all six of the Tab5's own back screw holes, the keyboard's two M3 holes. Button heads
# (ISO 7380, Ø5.7, 1.65 high) in Ø6.0 counterbores 1.8 deep; bosses Ø8 up to the Tab5's and keyboard's backs, Ø7 at
# (77, 76), which stands 0.6 from the battery.
SCREWS = [(4, 4), (4, 76), (77, 4), (77, 76), (124, 4), (124, 76), (16, -8), (112, -8)]
BOSS_D, CB_D, CB_H, HOLE = 8.0, 6.0, 1.8, 3.4
BOSS_D_AT = {(77, 76): 7.0}

# The bumpers: 2.0 thick outside the shell, 20 along each edge, a lip 3 wide over the kit's front corner, 1.5 proud
# of the screen; a bead 0.4 into the shell's groove holds them.
BT, BLEG, BLIP, BH = 2.0, 20.0, 3.0, 1.6


def rect(x0, y0, x1, y1, r=0):
    return ('rect', x0, y0, x1, y1, r)


def bodies_of(c):
    return [c.bRepBodies.item(i) for i in range(c.bRepBodies.count)]


def chamfer_face_loops(c, body, z, dist, outer_only, axis='z'):
    """Chamfers the edges of the flat face of body at axis = z (its outer loop only, or every loop)."""
    edges = adsk.core.ObjectCollection.create()
    for f in body.faces:
        g = f.geometry
        o = [g.origin.x, g.origin.y, g.origin.z][AX[axis]] * 10 if isinstance(g, adsk.core.Plane) else None
        n = [g.normal.x, g.normal.y, g.normal.z][AX[axis]] if isinstance(g, adsk.core.Plane) else 0
        if o is not None and abs(o - z) < 1e-3 and abs(abs(n) - 1) < 1e-6:
            for lp in f.loops:
                if lp.isOuter or not outer_only:
                    for e in lp.edges:
                        edges.add(e)
    ch = c.features.chamferFeatures
    inp = ch.createInput2()
    inp.chamferEdgeSets.addEqualDistanceChamferEdgeSet(edges, VI.createByReal(dist / 10), True)
    return ch.add(inp)


def ring(c, name, z0, z1, x0, y0, x1, y1, r, depth, op_bodies):
    """Cuts a band z0..z1, depth deep, into the outside of a rounded box (x0, y0, x1, y1, r)."""
    prism(c, name, 'z', z0, z1, [rect(x0 - 1, y0 - 1, x1 + 1, y1 + 1)], CUT, op_bodies)
    prism(c, name + ' (floor)', 'z', z0, z1, [rect(x0 + depth, y0 + depth, x1 - depth, y1 - depth, r - depth)],
          JOIN, bodies_of(c))


def shell():
    c = component('Case shell (ASA)')
    s = prism(c, 'Case shell (ASA)', 'z', BACK, 0, [rect(SX0, SY0, SX1, SY1, SR)])[0]
    # The groove round the outside: the bumpers' beads catch in it, and between the bumpers it is the line that
    # parts the shell's back from its rim.
    # Its roof steps in at 45° (0.2 a layer), so no layer overhangs more than its own height.
    z0, z1 = GROOVE_Z
    ring(c, 'Groove', z0, z1 - 0.4, SX0, SY0, SX1, SY1, SR, 0.6, [s])
    ring(c, 'Groove step 1', z1 - 0.4, z1 - 0.2, SX0, SY0, SX1, SY1, SR, 0.4, bodies_of(c))
    ring(c, 'Groove step 2', z1 - 0.2, z1, SX0, SY0, SX1, SY1, SR, 0.2, bodies_of(c))
    s = bodies_of(c)[0]
    # The kit's room: 0.3 round it, down to 0.5 behind the battery.
    prism(c, 'Room for the kit', 'z', FLOOR_IN, 0.1, [rect(KX0 - GAP, KY0 - GAP, KX1 + GAP, KY1 + GAP, 4 + GAP)], CUT, [s])
    # Bosses from the floor up to the Tab5's and the keyboard's backs; two ribs up to the keyboard's thinner back.
    prism(c, 'Screw bosses', 'z', FLOOR_IN, -12.0, [('circle', x, y, BOSS_D_AT.get((x, y), BOSS_D)) for x, y in SCREWS],
          JOIN, [s])
    prism(c, 'Ribs under the keyboard', 'z', FLOOR_IN, -9.8,
          [rect(26, -41.0, 102, -39.1), rect(26, -29.0, 102, -27.1)], JOIN, [s])
    # The screws: counterbore from the bed, the stacked bridge layers (a slot, then a square), the clearance hole.
    prism(c, 'Counterbores', 'z', BACK - 0.1, BACK + CB_H, [('circle', x, y, CB_D) for x, y in SCREWS], CUT, [s])
    prism(c, 'Bridge layer 1', 'z', BACK + CB_H, BACK + CB_H + 0.2,
          [rect(x - 2.5, y - HOLE / 2, x + 2.5, y + HOLE / 2) for x, y in SCREWS], CUT, [s])
    prism(c, 'Bridge layer 2', 'z', BACK + CB_H + 0.2, BACK + CB_H + 0.4,
          [rect(x - HOLE / 2, y - HOLE / 2, x + HOLE / 2, y + HOLE / 2) for x, y in SCREWS], CUT, [s])
    prism(c, 'Screw holes', 'z', BACK + CB_H + 0.4, -11.9, [('circle', x, y, HOLE) for x, y in SCREWS], CUT, [s])
    # The left edge: one notch, open to the front so it prints with no bridge, over the four ports (the door closes
    # it) and the power button (left open).
    prism(c, 'Ports and power button', 'x', SX0 - 0.1, KX0 - GAP + 0.1, [rect(7.5, -13.6, 72.5, 0.1)], CUT, [s])
    # The top edge: the first MMCX port; the second with the GNSS antenna's SMA in one opening, its roof at 45°.
    prism(c, 'MMCX port', 'y', KY1 + GAP - 0.1, SY1 + 0.1, [('circle', 16.0, -7.25, 7.0)], CUT, [s])
    prism(c, 'Antenna and MMCX port', 'y', KY1 + GAP - 0.1, SY1 + 0.1,
          [('poly', [(61.0, -21.35), (57.1, -19.74), (55.5, -15.85), (55.5, -11.5), (65.0, -2.0), (68.0, -5.0),
                     (68.0, -13.0), (66.5, -15.85), (64.9, -19.74)])], CUT, [s])
    # Edges: 45° round the back (on the bed), 0.6 round the rim.
    chamfer_face_loops(c, s, BACK, BACK_CHAMFER, True)
    chamfer_face_loops(c, s, 0.0, 0.6, False)
    look(s, 'ASA graphite', (84, 89, 96))
    return s


def corner_square(cx, cy):
    """The 20 x 20 square of the bumper at the shell's corner (cx, cy), reaching 3 past the shell."""
    sx = 1 if cx < 64 else -1
    sy = 1 if cy < 14 else -1
    xs = sorted([cx - sx * (BT + 1), cx + sx * BLEG])
    ys = sorted([cy - sy * (BT + 1), cy + sy * BLEG])
    return rect(xs[0], ys[0], xs[1], ys[1], 1.0)


def bumpers():
    c = component('Case corners (TPU 95A)')
    top = BACK + BACK_CHAMFER
    out = []
    for name, cx, cy in (('bottom left', SX0, SY0), ('bottom right', SX1, SY0), ('top left', SX0, SY1),
                         ('top right', SX1, SY1)):
        b = prism(c, 'Corner bumper, ' + name, 'z', top, BH,
                  [rect(SX0 - BT, SY0 - BT, SX1 + BT, SY1 + BT, SR + BT)])[0]
        prism(c, 'Inside, ' + name, 'z', top - 0.1, 0, [rect(SX0, SY0, SX1, SY1, SR)], CUT, [b])
        prism(c, 'Lip, ' + name, 'z', -0.1, BH + 0.1,
              [rect(KX0 + BLIP, KY0 + BLIP, KX1 - BLIP, KY1 - BLIP, 3)], CUT, [b])
        # The bead: 0.4 into the groove, in two steps of 0.2 so it prints (the bumper prints lip down).
        z0, z1 = GROOVE_Z
        prism(c, 'Bead, ' + name, 'z', z0 + 0.2, z1 - 0.2, [rect(SX0, SY0, SX1, SY1, SR)], JOIN, [b])
        prism(c, 'Bead inside, ' + name, 'z', z0, z1 - 0.6,
              [rect(SX0 + 0.4, SY0 + 0.4, SX1 - 0.4, SY1 - 0.4, SR - 0.4)], CUT, [b])
        prism(c, 'Bead step, ' + name, 'z', z1 - 0.6, z1,
              [rect(SX0 + 0.2, SY0 + 0.2, SX1 - 0.2, SY1 - 0.2, SR - 0.2)], CUT, [b])
        prism(c, 'Corner only, ' + name, 'z', top - 1, BH + 1, [corner_square(cx, cy)], INTERSECT, [b])
        b = bodies_of(c)[-1]
        chamfer_face_loops(c, b, BH, 0.4, True)
        out.append(b)
    # The top left bumper reaches the MMCX port and the power button: open there too.
    tl = [b for b in bodies_of(c) if b.name.endswith('top left')][0]
    prism(c, 'MMCX port in the bumper', 'y', SY1 - 0.1, SY1 + BT + 0.1, [('circle', 16.0, -7.25, 7.0)], CUT, [tl])
    prism(c, 'Power button in the bumper', 'x', SX0 - BT - 0.1, SX0 + 0.1, [rect(62.0, -13.6, 72.5, BH + 0.1)], CUT, [tl])
    for b in bodies_of(c):
        look(b, 'TPU 95A orange', (216, 90, 48))
    return out


def port_door():
    c = component('Port door (TPU 95A)')
    # A flange 1.2 over the notch, a plug 2.0 into it (0.4 short of the Tab5), a pull tab in the flange's plane
    # standing 2 in front of the screen: 3.2 tall on its flange.
    d = prism(c, 'Port door (TPU 95A)', 'x', SX0 - 1.2, SX0,
              [rect(6.0, -15.0, 62.0, 0.0, 1.0), rect(30.0, -1.0, 40.0, 2.0, 1.0)])[0]
    prism(c, 'Plug', 'x', SX0, KX0 - 0.4, [rect(7.65, -13.35, 61.9, 0.0, 0.8)], JOIN, [d])
    chamfer_face_loops(c, d, SX0 - 1.2, 0.4, True, 'x')
    look(d, 'TPU 95A orange', (216, 90, 48))
    return d


def build_case():
    for occ in [o for o in root.occurrences if o.component.name.startswith(('Case ', 'Port door'))]:
        occ.deleteMe()
    shell()
    print('built the shell')
    bumpers()
    print('built the corners')
    port_door()
    print('built the port door')

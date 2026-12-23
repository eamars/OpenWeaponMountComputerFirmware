"""Builds the station's four bought parts in the active Fusion design (an Assembly design).

Run through the Fusion MCP script call, or as a Fusion script: set PARTS to the parts to build, then call run().
Every size is in millimetres and comes from the sources in README.md; where a number was read off a drawing by its
pixels, or off M5Stack's mesh, the comment says so.

The frame is the Tab5's: its screen faces +Z, its front is z = 0 and its back z = -12; x runs 0..128 along its long
edge, y 0..80 from its bottom edge (the keyboard's) to its top edge (the battery's end). Seen from the front, the
ports are on the left (x = 0), the battery on the right half of the back.
"""

import adsk.core
import adsk.fusion

PARTS = ('Tab5', 'NP-F550', 'GNSS Module', 'Tab5 Keyboard')

app = adsk.core.Application.get()
des = adsk.fusion.Design.cast(app.activeProduct)
root = des.rootComponent
VI = adsk.core.ValueInput
NEW = adsk.fusion.FeatureOperations.NewBodyFeatureOperation
CUT = adsk.fusion.FeatureOperations.CutFeatureOperation
JOIN = adsk.fusion.FeatureOperations.JoinFeatureOperation
AX = {'x': 0, 'y': 1, 'z': 2}


# ---- helpers ------------------------------------------------------------------------------------------------------

def component(name):
    for occ in root.occurrences:
        if occ.component.name == name:
            return occ.component
    occ = root.occurrences.addNewComponent(adsk.core.Matrix3D.create())
    occ.component.name = name
    return occ.component


_planes = {}


def plane(comp, axis, v):
    """The plane square to axis at v (mm), and the sign of its normal along that axis."""
    base = {'z': comp.xYConstructionPlane, 'y': comp.xZConstructionPlane, 'x': comp.yZConstructionPlane}[axis]
    n = base.geometry.normal
    s = 1 if [n.x, n.y, n.z][AX[axis]] > 0 else -1
    if abs(v) < 1e-9:
        return base, s
    key = (comp.name, axis, round(v, 4))
    if key not in _planes:
        pi = comp.constructionPlanes.createInput()
        pi.setByOffset(base, VI.createByReal(v * s / 10))
        pl = comp.constructionPlanes.add(pi)
        pl.name = '%s = %g' % (axis, v)
        pl.isLightBulbOn = False
        _planes[key] = pl
    return _planes[key], s


def point(axis, v, a, b):
    """A model point on the plane axis = v; (a, b) are the other two coordinates in x, y, z order."""
    if axis == 'z':
        return adsk.core.Point3D.create(a / 10, b / 10, v / 10)
    if axis == 'y':
        return adsk.core.Point3D.create(a / 10, v / 10, b / 10)
    return adsk.core.Point3D.create(v / 10, a / 10, b / 10)


def prism(comp, name, axis, v0, v1, shapes, op=NEW, bodies=None):
    """Extrudes shapes drawn on the plane axis = v0 to axis = v1.

    shapes: ('rect', a0, b0, a1, b1[, corner radius]), ('circle', a, b, diameter) or ('poly', [(a, b), ...]), in
    model millimetres. Returns the new bodies (NEW) or the feature.
    """
    pl, s = plane(comp, axis, v0)
    sk = comp.sketches.add(pl)
    sk.name = name
    sk.isLightBulbOn = False
    sk.isComputeDeferred = True
    m = lambda a, b: sk.modelToSketchSpace(point(axis, v0, a, b))
    for sh in shapes:
        if sh[0] == 'rect':
            a0, b0, a1, b1 = sh[1:5]
            r = sh[5] if len(sh) > 5 else 0
            lines = sk.sketchCurves.sketchLines.addTwoPointRectangle(m(a0, b0), m(a1, b1))
            if r > 0:
                for i in range(4):
                    l1, l2 = lines.item(i), lines.item((i + 1) % 4)
                    sk.sketchCurves.sketchArcs.addFillet(l1, l1.endSketchPoint.geometry,
                                                         l2, l2.startSketchPoint.geometry, r / 10)
        elif sh[0] == 'poly':
            pts = [m(a, b) for a, b in sh[1]]
            for i in range(len(pts)):
                sk.sketchCurves.sketchLines.addByTwoPoints(pts[i], pts[(i + 1) % len(pts)])
        else:
            a, b, d = sh[1:4]
            sk.sketchCurves.sketchCircles.addByCenterRadius(m(a, b), d / 20)
    sk.isComputeDeferred = False
    profiles = adsk.core.ObjectCollection.create()
    for i in range(sk.profiles.count):
        profiles.add(sk.profiles.item(i))
    ext = comp.features.extrudeFeatures
    inp = ext.createInput(profiles, op)
    inp.setDistanceExtent(False, VI.createByReal((v1 - v0) * s / 10))
    if bodies:
        inp.participantBodies = bodies
    feat = ext.add(inp)
    feat.name = name
    if op == NEW:
        out = [feat.bodies.item(i) for i in range(feat.bodies.count)]
        for b in out:
            b.name = name
        return out
    return feat


_looks = {}


def look(body, name, rgb, opacity=1.0):
    if name not in _looks:
        ap = des.appearances.itemByName(name)
        if not ap:
            lib = app.materialLibraries.itemByName('Fusion Appearance Library')
            base = None
            for i in range(lib.appearances.count):
                a = lib.appearances.item(i)
                if a.name.startswith('Plastic - Matte'):
                    base = a
                    break
            ap = des.appearances.addByCopy(base, name)
            for i in range(ap.appearanceProperties.count):
                p = ap.appearanceProperties.item(i)
                if isinstance(p, adsk.core.ColorProperty) and p.name == 'Color':
                    p.value = adsk.core.Color.create(rgb[0], rgb[1], rgb[2], 255)
        _looks[name] = ap
    body.appearance = _looks[name]
    body.opacity = opacity


def keep_out(comp, name, axis, v0, v1, shapes):
    """A keep-out: room the case must leave open, as a body a case can subtract."""
    for b in prism(comp, 'Keep-out: ' + name, axis, v0, v1, shapes):
        look(b, 'Keep-out', (220, 40, 40), 0.3)


def fillet_face_edges(comp, body, z, radius):
    """Fillets the outer edges of the flat face of body at height z."""
    edges = adsk.core.ObjectCollection.create()
    for f in body.faces:
        g = f.geometry
        if isinstance(g, adsk.core.Plane) and abs(g.origin.z * 10 - z) < 1e-3 and abs(abs(g.normal.z) - 1) < 1e-6:
            for e in f.edges:
                edges.add(e)
    fl = comp.features.filletFeatures
    inp = fl.createInput()
    inp.edgeSetInputs.addConstantRadiusEdgeSet(edges, VI.createByReal(radius / 10), True)
    return fl.add(inp)


# ---- the Tab5 -----------------------------------------------------------------------------------------------------

# The screen's active area (x0, y0, x1, y1): 110.7 x 62.3 (a 5" 16:9 panel). Across, centred at x 63.8: M5Stack's
# square-on front picture (C145_02, 6.76 px/mm) and the owner's look at a real Tab5 agree on that centre; the
# drawing's pixels had it 2.55 nearer the ports. In height, centred (the drawing; the picture agrees to 0.6).
TAB5_SCREEN = (63.8 - 110.7 / 2, 40.0 - 62.3 / 2, 63.8 + 110.7 / 2, 40.0 + 62.3 / 2)
# The power button on the left edge: its centre (y, z); its cap 7.2 x 7.2, R1, standing 0.6 out of the edge (a real
# one); its opening round it 7.8 x 8.1. Sizes from M5Stack's square-on picture of the edge (9.6 px/mm, to about 0.3);
# the mesh's opening, 8 x 6.75, is too short for that cap and is not used.
TAB5_POWER_BUTTON = (68.0, -6.6)
TAB5_POWER_BUTTON_CAP = (7.2, 7.2, 1.0)
TAB5_POWER_BUTTON_PROUD = 0.6
TAB5_POWER_BUTTON_OPENING = (7.8, 8.1)


def tab5():
    c = component('Tab5')
    # Outline: 128 x 80 x 12, R4 corners (drawing). Front edge R0.5 (drawing); the back edge is left square, since
    # the ports' openings run into it.
    body = prism(c, 'Tab5', 'z', -12, 0, [('rect', 0, 0, 128, 80, 4)])[0]
    fillet_face_edges(c, body, 0, 0.5).name = 'Front edge R0.5'
    tb = [body]

    # Front. The screen's active area (TAB5_SCREEN). The camera, Ø5, 4.45 from the right edge at mid height; the
    # two microphones, Ø1, 3 below the top edge at x 23.5 and 57.2 (drawing).
    scr = ('rect',) + TAB5_SCREEN
    prism(c, 'Screen recess', 'z', 0, -0.2, [scr], CUT, tb)
    look(prism(c, 'Screen (active area)', 'z', -0.2, 0, [scr])[0], 'Screen, light', (160, 190, 225))
    prism(c, 'Camera', 'z', 0, -1, [('circle', 123.55, 40, 5)], CUT, tb)
    prism(c, 'Microphones', 'z', 0, -1, [('circle', 23.5, 77, 1), ('circle', 57.2, 77, 1)], CUT, tb)

    # Back. The battery's pocket, from M5Stack's mesh: 43.5 wide, 9 up from the bottom edge and open through the top
    # edge, its floor 6 from the front. The battery's front sits on that floor, so the kit is 26.5 thick (M5Stack:
    # 26.7).
    prism(c, 'Battery pocket', 'z', -13, -6, [('rect', 78.75, 9.0, 122.25, 81)], CUT, tb)
    # The battery's release button, its face 0.5 under the back (mesh).
    prism(c, 'Battery release button', 'z', -12.5, -11.5, [('rect', 121.7, 46.7, 125.7, 53.3)], CUT, tb)
    # The Tab5's own M3 x 10 screws, six (drawing: 4, 51, 124 across and 4, 76 down, seen from the back). A case can
    # fix to the Tab5 here with longer screws. Marked 2 deep; their real holes and heads are not modelled.
    prism(c, 'Tab5 screws (M3 x 10)', 'z', -12, -10,
          [('circle', x, y, 3) for x in (4, 77, 124) for y in (4, 76)], CUT, tb)
    # The module's four M3 holes, 44 x 44 (drawing: 52 and 96 across from the edge, 18 and 62 down, seen from the
    # back; the mesh has them there too).
    prism(c, 'Module holes (M3)', 'z', -12, -9,
          [('circle', x, y, 3) for x in (32, 76) for y in (18, 62)], CUT, tb)
    # The M5-Bus slot, 6 x 39 through the back plate (mesh), where the module's header goes in. The socket inside
    # is not modelled: the slot goes as deep as the module's pins reach.
    prism(c, 'M5-Bus slot (the socket inside is not modelled)', 'z', -12.5, -7.0,
          [('rect', 70.0, 20.5, 76.0, 59.5)], CUT, tb)
    # Windows through the back plate to the board, which is not modelled (mesh). The one 4 x 10 at x 62.5 is the
    # size of Ext.Port2's HC1.25-6P (RS-485); the module covers it. The 68 x 5 along the top is open to the
    # antenna ports' channel.
    windows = [(10.5, 36.5, 14.5, 43.5), (27.0, 37.0, 29.0, 43.0), (51.0, 10.0, 57.0, 12.0), (51.0, 65.0, 57.0, 67.0),
               (62.5, 35.0, 66.5, 45.0), (63.5, 48.0, 66.0, 54.5), (39.0, 25.0, 43.5, 55.5), (54.5, 25.0, 59.0, 55.5),
               (44.5, 25.0, 53.5, 26.0), (44.5, 54.5, 53.5, 55.5), (6.5, 74.0, 74.5, 79.0)]
    prism(c, 'Windows in the back plate', 'z', -12.5, -10.0, [('rect',) + w for w in windows], CUT, tb)

    # Left edge (x = 0), from the mesh; names from M5Stack's pin map and drawing. Openings that reach the back are
    # notches open to it, as in the mesh. The power button's opening is from its picture (TAB5_POWER_BUTTON_OPENING).
    (by, bz), (bw, bh) = TAB5_POWER_BUTTON, TAB5_POWER_BUTTON_OPENING
    left = [('Port A (HY2.0-4P)', 8.75, 19.25, -12.5, -6.75),
            ('3.5 mm jack', 24.25, 29.75, -12.5, -6.5),
            ('USB-C', 35.75, 44.25, -9.75, -7.25),
            ('USB-A', 48.25, 61.75, -12.5, -5.25),
            ('Power button', by - bw / 2, by + bw / 2, bz - bh / 2, bz + bh / 2)]
    for name, y0, y1, z0, z1 in left:
        prism(c, name, 'x', -1, 3, [('rect', y0, z0, y1, z1)], CUT, tb)
    # The power button's cap in its opening, standing out of the edge (TAB5_POWER_BUTTON_*).
    cw, ch, cr = TAB5_POWER_BUTTON_CAP
    look(prism(c, 'Power button cap', 'x', -TAB5_POWER_BUTTON_PROUD, 2,
               [('rect', by - cw / 2, bz - ch / 2, by + cw / 2, bz + ch / 2, cr)])[0], 'Tab5 shell, light', (214, 214, 222))
    # The keyboard's latch: a groove 3 deep up each side, as far as the slit its hook catches (6 to 7.5 up).
    prism(c, 'Keyboard latch groove, left', 'x', -1, 3.1, [('rect', -1, -9.05, 7.5, -2.95)], CUT, tb)
    prism(c, 'Keyboard latch groove, right', 'x', 129, 124.9, [('rect', -1, -9.05, 7.5, -2.95)], CUT, tb)
    # Right edge (x = 128): a slot beside the battery's release button; what it is for is not known.
    prism(c, 'Slot (purpose not known)', 'x', 129, 125, [('rect', 40, -12.5, 60, -10)], CUT, tb)

    # Bottom edge (y = 0), behind the keyboard.
    # Ext.Port1's top edge is -6.75 in the mesh, to its 0.25 grid; the keyboard's pins reach -6.73, so -6.5 here.
    prism(c, 'Ext.Port1 (2 x 5, the keyboard)', 'y', -1, 7, [('rect', 19.25, -12.5, 32.75, -6.5)], CUT, tb)
    prism(c, 'Holes beside Ext.Port1', 'y', -1, 2, [('circle', 16.5, -8, 1.5), ('circle', 35.5, -8, 1.5)], CUT, tb)
    # The two Ø2 holes 114 apart (drawing), at mid thickness: the keyboard's pegs go in them. Their depth is not
    # given: 2, enough for the pegs (1 long).
    prism(c, 'Holes for the keyboard pegs (Ø2)', 'y', -1, 2, [('circle', 7, -6, 2), ('circle', 121, -6, 2)], CUT, tb)
    prism(c, 'microSD', 'y', -1, 3, [('rect', 42.5, -8.5, 55, -6.75)], CUT, tb)
    prism(c, 'Tripod nut (1/4"-20)', 'y', -1, 3, [('circle', 64, -6, 7)], CUT, tb)
    grille = [('circle', 91.5 + 3 * k, z, 1) for k in range(7) for z in (-7.5, -4.5)]
    grille += [('circle', 93 + 3 * k, z, 1) for k in range(6) for z in (-9, -6, -3)]
    prism(c, 'Speaker grille', 'y', -1, 2, grille, CUT, tb)

    # Top edge (y = 80): the two round openings match M5Stack's two MMCX antenna ports; the pair between them is not
    # named by any source.
    prism(c, 'Antenna ports (MMCX)', 'y', 81, 77,
          [('rect', 13.5, -9.25, 18.5, -5.25), ('rect', 62.5, -9.25, 67.5, -5.25)], CUT, tb)
    prism(c, 'Openings (purpose not known)', 'y', 81, 77,
          [('rect', 48.25, -10, 52.25, -5.25), ('rect', 53.75, -10, 57.75, -5.25)], CUT, tb)
    look(body, 'Tab5 shell, light', (214, 214, 222))

    # Keep-outs: what the case must leave open. 10 out from each face.
    keep_out(c, 'screen', 'z', 0, 10, [scr])
    keep_out(c, 'camera', 'z', 0, 10, [('circle', 123.55, 40, 5)])
    keep_out(c, 'microphones', 'z', 0, 10, [('circle', 23.5, 77, 1.5), ('circle', 57.2, 77, 1.5)])
    for name, y0, y1, z0, z1 in left:
        keep_out(c, name, 'x', 0, -10, [('rect', y0, max(z0, -12), y1, z1)])
    keep_out(c, 'antenna ports (MMCX)', 'y', 80, 90,
             [('rect', 13.5, -9.25, 18.5, -5.25), ('rect', 62.5, -9.25, 67.5, -5.25)])
    # The battery slides out through the top edge, along its rails, once the release button is pressed.
    keep_out(c, 'battery slides out the top', 'y', 80, 151, [('rect', 81.08, -26.5, 119.48, -6.0)])
    keep_out(c, 'battery release button', 'z', -11.5, -26.5, [('rect', 121.7, 46.7, 125.7, 53.3)])


# ---- the NP-F550 --------------------------------------------------------------------------------------------------

def battery():
    c = component('NP-F550')
    # 70.4 x 38.4 x 20.5 (FB-NP-F550-B specification, its mechanical drawing, ±0.2), in the pocket: centred on the
    # mesh's battery piece, its end at the top edge (mesh: 0.1 short of it), its rail side on the pocket's floor.
    # Its contacts are at the bottom end (y = 9.49): it slides down onto them and out through the top edge. The latch
    # notch, 32.75 from that end, then lies over the Tab5's release button, as it must.
    # Sizes the drawing does not dimension are read off it by its pixels (6.7 to the millimetre), to about 0.3.
    X0, X1, Y0, Y1, F, B = 81.08, 119.48, 9.49, 79.89, -6.0, -26.5   # sides, ends, rail side, back
    P = F - 6.8                                                       # where the rail side's plinth meets the body
    xm = (X0 + X1) / 2
    # The end profile: the body, its back corners R7; the plinth on the rail side, 0.9 in from each long side.
    b = prism(c, 'NP-F550', 'y', Y0, Y1, [('rect', X0, B, X1, P)])[0]
    prism(c, 'Rail side plinth', 'y', Y0, Y1, [('rect', X0 + 0.9, P, X1 - 0.9, F)], JOIN, [b])
    edges = adsk.core.ObjectCollection.create()
    for e in b.edges:
        g = e.geometry
        if isinstance(g, adsk.core.Line3D):
            s, t = g.startPoint, g.endPoint
            if abs(s.x - t.x) < 1e-6 and abs(s.z - t.z) < 1e-6 and abs(s.z * 10 - B) < 1e-3 \
                    and min(abs(s.x * 10 - X0), abs(s.x * 10 - X1)) < 1e-3:
                edges.add(e)
    fl = c.features.filletFeatures
    fi = fl.createInput()
    fi.edgeSetInputs.addConstantRadiusEdgeSet(edges, VI.createByReal(0.7), True)
    fl.add(fi).name = 'Back corners R7'
    # The groove along the back, 3 wide and 2.5 deep (end view); it stops short of the ends (about 6, from the
    # spec's photo).
    prism(c, 'Groove along the back', 'y', Y0 + 6, Y1 - 6, [('rect', xm - 1.5, B, xm + 1.5, B + 2.5)], CUT, [b])
    # The rail slots: three along each long edge of the rail side, 2.5 in from the edge (drawing, by pixels; their
    # depth, 2, is by eye from the photos).
    slots = []
    for a, z in ((9.7, 23.0), (32.7, 43.6), (47.6, 60.3)):
        slots += [('rect', X0, Y0 + a, X0 + 2.5, Y0 + z), ('rect', X1 - 2.5, Y0 + a, X1, Y0 + z)]
    prism(c, 'Rail slots', 'z', F + 0.1, F - 2, slots, CUT, [b])
    # The latch notch, 32.75 ±0.1 from the contact end (drawing), 10.85 long and 5.6 wide, centred (by pixels).
    prism(c, 'Latch notch', 'z', F + 0.1, F - 2, [('rect', xm - 2.8, Y0 + 32.75, xm + 2.8, Y0 + 43.6)], CUT, [b])
    # The two contacts, Ø2.5 ±0.1 (drawing), in the contact end, 3 in from each side and 2.4 from the rail side.
    prism(c, 'Contacts', 'y', Y0 - 0.1, Y0 + 2,
          [('circle', X0 + 3, F - 2.4, 2.5), ('circle', X1 - 3, F - 2.4, 2.5)], CUT, [b])
    look(b, 'Battery, light', (222, 192, 150))


# ---- the GNSS module ----------------------------------------------------------------------------------------------

def gnss():
    c = component('GNSS Module')
    # M5Stack's size drawing is a 1:1 vector sheet, so every size here is read off its lines to 0.01. Seen from its
    # pins ("local"), the module's corner is at (X, Y) on the Tab5's back: its holes on the Tab5's module holes and
    # its header in the Tab5's M5-Bus slot (both from the Tab5's mesh). It sits against the battery.
    X, Y = 27.0, 13.0
    P = -12.0          # the pin side's plate, on the Tab5's back
    F = P - 1.0        # the body's face on the pin side
    L = F - 6.6        # the lid
    loc = lambda x, y: (X + x, Y + y)
    # The body, 54 x 54, R5; the plate on its pin side, 1 thick, x 10.83..43.17 and y 1.8..52.2 (its outline is
    # simplified: the drawing shows steps in it that face the Tab5 and nothing else).
    body = prism(c, 'GNSS Module', 'z', L, F, [('rect', X, Y, X + 54, Y + 54, 5)])[0]
    prism(c, 'Pin-side plate', 'z', F, P, [('rect', X + 10.83, Y + 1.8, X + 43.17, Y + 52.2)], JOIN, [body])
    # The M3 holes, Ø3.1, 44 apart; the M2 holes of its case, Ø1.6, 36 apart.
    prism(c, 'M3 holes', 'z', P + 1, L - 1, [('circle',) + loc(x, y) + (3.1,) for x in (5, 49) for y in (5, 49)],
          CUT, [body])
    prism(c, 'M2 holes', 'z', P + 1, L - 1, [('circle',) + loc(x, y) + (1.6,) for x in (9, 45) for y in (5, 49)],
          CUT, [body])
    # The 2 x 15 header: its housing 5 x 37.5, 2.0 to 3.5 off the body's face, and its pins, 0.63 square, 2.5 apart in
    # two rows 2.5 apart, 5.9 off the face. Into the Tab5's M5-Bus slot.
    header = prism(c, 'Header (2 x 15)', 'z', F + 2.0, F + 3.5,
                   [('rect', X + 43.55, Y + 8.25, X + 48.55, Y + 45.75)])[0]
    pins = [('rect', X + x0, Y + 9.185 + 2.5 * k, X + x0 + 0.63, Y + 9.815 + 2.5 * k)
            for x0 in (44.48, 46.98) for k in range(15)]
    prism(c, 'Header pins', 'z', F, F + 5.9, pins, JOIN, [header])
    look(header, 'Pins', (210, 180, 90))
    # The SMA on the top edge: a bracket 16 x 1.8, from the pin-side face 4.7 towards the lid, its outer corners
    # chamfered 1; its two screws Ø2.6, 12 apart; the stub Ø5.3, its axis 2.85 from that face, out to 63.6 over the
    # module with a 0.5 chamfer.
    ax = F - 2.85
    xs = X + 34.0
    prism(c, 'SMA bracket', 'y', Y + 54, Y + 55.8,
          [('poly', [(X + 26, F), (X + 42, F), (X + 42, F - 3.7), (X + 41, F - 4.7), (X + 27, F - 4.7),
                     (X + 26, F - 3.7)])], JOIN, [body])
    prism(c, 'SMA bracket screws', 'y', Y + 56, Y + 54.8, [('circle', X + 28, ax, 2.6), ('circle', X + 40, ax, 2.6)],
          CUT, [body])
    prism(c, 'SMA', 'y', Y + 55.8, Y + 63.1, [('circle', xs, ax, 5.3)], JOIN, [body])
    prism(c, 'SMA tip', 'y', Y + 63.1, Y + 63.6, [('circle', xs, ax, 4.3)], JOIN, [body])
    # Its left side: a U-notch 4.5 wide and 1.8 deep, open to the pin side, its round end 2.85 + 2.25 in; and two
    # holes Ø1.6 12 apart either side of it.
    prism(c, 'Side notch', 'x', X - 1, X + 1.8,
          [('rect', Y + 34.91, ax, Y + 39.41, F + 1), ('circle', Y + 37.16, ax, 4.5)], CUT, [body])
    prism(c, 'Side holes', 'x', X - 1, X + 1, [('circle', Y + 31.16, ax, 1.6), ('circle', Y + 43.16, ax, 1.6)],
          CUT, [body])
    look(body, 'GNSS, light', (150, 202, 206))
    # Keep-out: the antenna's plug and cable, Ø10, out past the Tab5's top edge. Its size is an allowance for an
    # SMA plug, not a measurement.
    keep_out(c, 'antenna plug and cable', 'y', Y + 63.6, 100, [('circle', xs, ax, 10)])


# ---- the keyboard -------------------------------------------------------------------------------------------------

KEYBOARD_LEDS = (17.25, 25.75)   # the two LEDs' centres across (x), under the bottom row's 2nd and 3rd keys


def keyboard():
    c = component('Tab5 Keyboard')
    # M5Stack's size drawing is a 1:1 vector sheet (A2), so every size here is read off its lines to 0.01. The
    # keyboard hangs under the Tab5: its top edge (its 52) on the Tab5's bottom edge (y = 0), its front, where the
    # keys stand, at z = 0 as the Tab5's.
    T = -52.0                       # its bottom edge
    k = lambda yl: T + yl           # its own heights, from its bottom edge, in the Tab5's frame
    # The body: 128 wide, R5 at the bottom corners, 9.8 thick; 12 for the band next to the Tab5, from 36.25 up, with
    # a 45° chamfer below it; two feet near the bottom edge, 2.2 proud. (The bottom edge's R1 rounds are left out.)
    body = prism(c, 'Tab5 Keyboard', 'z', -9.8, 0, [('rect', 0, T, 128, k(10), 5)])[0]
    prism(c, 'Body', 'z', -9.8, 0, [('rect', 0, k(5), 128, 0)], JOIN, [body])
    prism(c, 'Band next to the Tab5', 'x', 0, 128,
          [('poly', [(k(34.05), -9.8), (k(36.25), -12.0), (0, -12.0), (0, -9.8)])], JOIN, [body])
    prism(c, 'Feet', 'z', -9.8, -12.0, [('rect', 7.2, k(3.04), 24.8, k(6.96), 1), ('rect', 103.2, k(3.04), 120.8,
                                                                                        k(6.96), 1)], JOIN, [body])
    # The latch arms, 3 wide and 5.9 tall, up each side into the Tab5's grooves, 7.4 above the edge (59.4 overall).
    prism(c, 'Latch arms', 'z', -8.95, -3.05, [('rect', 0, -8.2, 3, 7.4), ('rect', 125, -8.2, 128, 7.4)], JOIN, [body])
    # The two pegs, Ø1.6 and 1 long, 6.0 from the front, into the Tab5's Ø2 holes.
    prism(c, 'Pegs', 'y', 0, 1.0, [('circle', 7.0, -6.0, 1.6), ('circle', 121.0, -6.0, 1.6)], JOIN, [body])
    # The speaker's way out: the Tab5's speaker faces this edge. Five openings between ribs at the edge, one set
    # 1.0 to 4.8 from the front and one 7.65 to 11 (where the second set ends is judged), each leading to a slot
    # 0.51 wide along the edge on its face.
    gaps = [(91.0 + 4 * i, 94.2 + 4 * i) for i in range(5)]
    prism(c, 'Speaker openings', 'y', 0.1, -1.32,
          [('rect', a, -4.8, b, -1.0) for a, b in gaps] + [('rect', a, -11.0, b, -7.65) for a, b in gaps], CUT, [body])
    prism(c, 'Speaker slots', 'y', -0.81, -1.32, [('rect', 90.19, -1.0, 111.01, 0.1), ('rect', 90.19, -12.1, 111.01,
                                                                                         -11.0)], CUT, [body])
    # Screw holes on the back. The two M3 holes the product page offers, Ø3.0 in a Ø4.5 recess, 96 apart, 8 below
    # the edge; their depth is not given, marked 2. The M2 screws of its own case: Ø1.6, two near the bottom
    # corners and two in Ø4 counterbores near the top; marked 1.
    prism(c, 'M3 holes (depth not given)', 'z', -12.1, -10, [('circle', 16, -8, 3), ('circle', 112, -8, 3)],
          CUT, [body])
    prism(c, 'M3 recesses', 'z', -12.1, -11.5, [('circle', 16, -8, 4.5), ('circle', 112, -8, 4.5)], CUT, [body])
    prism(c, 'M2 screws of its case', 'z', -12.1, -11, [('circle', 4, k(4), 1.6), ('circle', 124, k(4), 1.6),
                                                       ('circle', 5.5, k(49), 4.0), ('circle', 122.5, k(49), 4.0)],
          CUT, [body])
    look(body, 'Keyboard, light', (184, 206, 184))
    # The 2 x 5 header into Ext.Port1: pins 0.64 square, 2.54 apart, x 20.60 to 31.40, 5.45 above the edge. One row
    # at 6.73..7.37 from the front (drawing); the second row 2.54 behind it.
    pins = [('rect', 20.60 + 2.54 * i, z0, 21.24 + 2.54 * i, z0 - 0.64) for i in range(5) for z0 in (-6.73, -9.27)]
    for b in prism(c, 'Header pins (2 x 5) into Ext.Port1', 'y', 0, 5.45, pins):
        look(b, 'Pins', (210, 180, 90))
    # 70 keys, 5 rows of 14: 6.46 x 4.26, R0.98, 8.5 apart across from 5.52 and 9.0 apart up from 5.87; 1.2 proud.
    keys = [('rect', 5.52 + 8.5 * i, k(5.87 + 9 * j), 11.98 + 8.5 * i, k(10.13 + 9 * j), 0.98)
            for j in range(5) for i in range(14)]
    for b in prism(c, 'Keys', 'z', 0, 1.2, keys):
        look(b, 'Keys, light', (248, 248, 244))
    keep_out(c, 'keys', 'z', 1.2, 10, [('rect', 4.5, k(4.87), 123.5, k(47.13))])
    # Two RGB LEDs under the bottom row's 2nd and 3rd keys, 3.0 above the bottom edge: their light 4.0 x 2.0 (M5Stack's
    # square-on top picture, A164 picture 7, 7.0 px/mm; its keys land on the drawing's to 0.1). Not on the drawing.
    leds = [('rect', x - 2.0, k(2.0), x + 2.0, k(4.0)) for x in KEYBOARD_LEDS]
    prism(c, 'LED windows', 'z', -0.2, 0, leds, CUT, [body])
    for b in prism(c, 'LEDs', 'z', -0.2, 0, leds):
        look(b, 'LEDs', (255, 120, 120))
    keep_out(c, 'LEDs', 'z', 0, 10, leds)
    keep_out(c, 'speaker slot', 'z', 0, 10, [('rect', 90.19, -1.32, 111.01, -0.81)])


BUILDERS = {'Tab5': tab5, 'NP-F550': battery, 'GNSS Module': gnss, 'Tab5 Keyboard': keyboard}


def run(_context: str):
    for p in PARTS:
        BUILDERS[p]()
        print('built', p)

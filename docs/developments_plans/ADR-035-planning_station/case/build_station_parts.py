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

    shapes: ('rect', a0, b0, a1, b1[, corner radius]) or ('circle', a, b, diameter), in model millimetres.
    Returns the new bodies (NEW) or the feature.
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

def tab5():
    c = component('Tab5')
    # Outline: 128 x 80 x 12, R4 corners (drawing). Front edge R0.5 (drawing); the back edge is left square, since
    # the ports' openings run into it.
    body = prism(c, 'Tab5', 'z', -12, 0, [('rect', 0, 0, 128, 80, 4)])[0]
    fillet_face_edges(c, body, 0, 0.5).name = 'Front edge R0.5'
    tb = [body]

    # Front. The screen's active area, read off the drawing's pixels (to about 0.3 mm): 110.7 x 62.3 (a 5" 16:9
    # panel), 5.9 from the left edge, centred in height. The camera, Ø5, 4.45 from the right edge at mid height; the
    # two microphones, Ø1, 3 below the top edge at x 23.5 and 57.2 (drawing).
    scr = ('rect', 5.9, 8.85, 116.6, 71.15)
    prism(c, 'Screen recess', 'z', 0, -0.2, [scr], CUT, tb)
    look(prism(c, 'Screen (active area)', 'z', -0.2, 0, [scr])[0], 'Screen', (12, 12, 14))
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
    # The module's four M3 holes, 44 x 44 (drawing: 56 and 100 across, 18 and 62 down, seen from the back).
    prism(c, 'Module holes (M3)', 'z', -12, -9,
          [('circle', x, y, 3) for x in (28, 72) for y in (18, 62)], CUT, tb)
    # The M5-Bus socket, 2 x 15, where the GNSS module's pins land (from the module's drawing, placed by its holes).
    prism(c, 'M5-Bus socket (2 x 15)', 'z', -12, -10, [('rect', 66.3, 20.5, 71.7, 58.6)], CUT, tb)

    # Left edge (x = 0), from the mesh; names from M5Stack's pin map and drawing. Openings that reach the back are
    # notches open to it, as in the mesh.
    left = [('Port A (HY2.0-4P)', 8.75, 19.25, -12.5, -6.75),
            ('3.5 mm jack', 24.25, 29.75, -12.5, -6.5),
            ('USB-C', 35.75, 44.25, -9.75, -7.25),
            ('USB-A', 48.25, 61.75, -12.5, -5.25),
            ('Power button', 64.0, 72.0, -10.0, -3.25)]
    for name, y0, y1, z0, z1 in left:
        prism(c, name, 'x', -1, 3, [('rect', y0, z0, y1, z1)], CUT, tb)
    # The keyboard's latch: a groove 3 deep up each side, as far as the slit its hook catches (6 to 7.5 up).
    prism(c, 'Keyboard latch groove, left', 'x', -1, 3.1, [('rect', -1, -9.05, 7.5, -2.95)], CUT, tb)
    prism(c, 'Keyboard latch groove, right', 'x', 129, 124.9, [('rect', -1, -9.05, 7.5, -2.95)], CUT, tb)
    # Right edge (x = 128): a slot beside the battery's release button; what it is for is not known.
    prism(c, 'Slot (purpose not known)', 'x', 129, 125, [('rect', 40, -12.5, 60, -10)], CUT, tb)

    # Bottom edge (y = 0), behind the keyboard.
    prism(c, 'Ext.Port1 (2 x 5, the keyboard)', 'y', -1, 7, [('rect', 19.25, -12.5, 32.75, -6.75)], CUT, tb)
    prism(c, 'Holes beside Ext.Port1', 'y', -1, 2, [('circle', 16.5, -8, 1.5), ('circle', 35.5, -8, 1.5)], CUT, tb)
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
    look(body, 'Tab5 shell', (232, 232, 228))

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
    look(b, 'Battery', (95, 98, 106))


# ---- the GNSS module ----------------------------------------------------------------------------------------------

def gnss():
    c = component('GNSS Module')
    # 54 x 54, R5 corners (drawing), on the M5-Bus: centred on the Tab5's module holes (50, 40), its pins to the
    # Tab5 (the M5-Bus socket by the battery, as M5Stack's photo shows it). Its pin face carries a plate 1 thick, inset
    # 1.6 (drawing, by pixels), which rests on the Tab5's back; the body is 6.6 behind it: 7.6 in all.
    body = prism(c, 'GNSS Module', 'z', -19.6, -13, [('rect', 23, 13, 77, 67, 5)])[0]
    prism(c, 'Pin-face plate', 'z', -13, -12, [('rect', 24.6, 14.6, 75.4, 65.4, 3.4)], JOIN, [body])
    holes = [('circle', x, y, 3.2) for x in (28, 72) for y in (18, 62)]
    prism(c, 'M3 holes', 'z', -11, -21, holes, CUT, [body])
    # The antenna's SMA on the top edge, 20 from the right edge seen from the pins (drawing), its axis 3.5 from the
    # pin face (by pixels): a bracket 16.2 x 5.8 x 1.8 and the stub, Ø5.3, to 63.6 over the module (9.6 out).
    prism(c, 'SMA bracket', 'y', 67, 68.8, [('rect', 48.7, -18.4, 64.9, -12.6)], JOIN, [body])
    prism(c, 'SMA', 'y', 68.8, 76.6, [('circle', 56.8, -15.5, 5.3)], JOIN, [body])
    look(body, 'GNSS', (72, 74, 80))
    # Keep-out: the antenna's plug and cable, Ø10, out past the Tab5's top edge. Its size is an allowance for an
    # SMA plug, not a measurement.
    keep_out(c, 'antenna plug and cable', 'y', 76.6, 100, [('circle', 56.8, -15.5, 10)])


# ---- the keyboard -------------------------------------------------------------------------------------------------

def keyboard():
    c = component('Tab5 Keyboard')
    # 128 x 52 under the Tab5 (drawing: 52 to the top of its keys' frame), its upper edge on the Tab5's bottom edge.
    # Thickness from M5Stack's mesh of the older keyboard: 12 for the 15.6 next to the Tab5 (as thick as it), 9.8
    # below that. Keys 1.2 proud (drawing: 13.19 over them, 11.99 without).
    body = prism(c, 'Tab5 Keyboard', 'z', -9.8, 0, [('rect', 0, -52, 128, 0, 4)])[0]
    prism(c, 'Band next to the Tab5', 'z', -12, -9.8, [('rect', 2, -15.6, 126, 0)], JOIN, [body])
    # The latch arms, 3 wide, up each side into the Tab5's grooves, 7.4 above the edge (drawing: 59.4 overall).
    prism(c, 'Latch arms', 'z', -8.95, -3.05, [('rect', 0, -8.2, 3, 7.4), ('rect', 125, -8.2, 128, 7.4)], JOIN, [body])
    # Two M3 holes on the back, 96 apart (drawing), 7 below the edge (by pixels). Their depth is not given: marked 2.
    prism(c, 'M3 holes (depth not given)', 'z', -12, -10, [('circle', 16, -7, 3), ('circle', 112, -7, 3)], CUT, [body])
    look(body, 'Keyboard', (44, 44, 48))
    # The 2 x 5 header at 2.54 into Ext.Port1, 5.95 up (drawing: 57.95 against 52).
    look(prism(c, 'Header (2 x 5) into Ext.Port1', 'y', 0, 5.95, [('rect', 19.35, -11.3, 32.58, -6.8)])[0],
         'Header', (200, 170, 60))
    # 70 keys, 5 rows of 14. Columns from the mesh (8.5 apart, 6.6 wide, from 5.6); rows from the drawing's pixels
    # (9.05 apart; the older mesh has 4 rows 9 apart), 4.75 tall.
    rows = (-8.0, -17.05, -26.1, -35.15, -44.2)
    keys = [('rect', 5.6 + 8.5 * k, y - 2.375, 12.2 + 8.5 * k, y + 2.375) for y in rows for k in range(14)]
    for b in prism(c, 'Keys', 'z', 0, 1.2, keys):
        look(b, 'Keys', (128, 128, 136))
    keep_out(c, 'keys', 'z', 1.2, 10, [('rect', 4.6, -47.6, 123.2, -4.6)])


BUILDERS = {'Tab5': tab5, 'NP-F550': battery, 'GNSS Module': gnss, 'Tab5 Keyboard': keyboard}


def run(_context: str):
    for p in PARTS:
        BUILDERS[p]()
        print('built', p)

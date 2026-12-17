"""Builds the station's case around the parts that build_station_parts.py builds (ADR-035 step 7, case/plan.md).

One ASA shell that closes round the whole kit, the battery and the GNSS module inside, its rim 1 mm proud of the
screen; a TPU 95A door over the left edge's ports; a station screen on the Tab5's screen, for the renders. Run it in
the design that holds the parts, after the parts' builder has been run (it uses that file's helpers):

    g = {'__name__': 'station_case'}
    exec(open(CASE_DIR + 'build_station_parts.py').read(), g)
    exec(open(CASE_DIR + 'build_station_case.py').read(), g)
    g['CASE_FILE'] = CASE_DIR + 'build_station_case.py'
    g['build_case']()

The frame is the parts': the screen faces +Z, the front is z = 0, the Tab5's back z = -12; x 0..128 along the long
edge, y -52..80 from the keyboard's bottom edge to the Tab5's top edge. The shell prints on its back (+Z up), the
door on its flange (+X up). Colours are light, never dark: a dark part is hard to tell from its surroundings.
"""
import os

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
RIM = 1.0                    # the rim stands this far in front of the screen, so the station can lie face down

# The screws, from the back: all six of the Tab5's own back screw holes, the keyboard's two M3 holes. Button heads
# (ISO 7380, Ø5.7, 1.65 high) in Ø6.0 counterbores 1.8 deep; bosses Ø8 up to the Tab5's and keyboard's backs, Ø7 at
# (77, 76), which stands 0.6 from the battery.
SCREWS = [(4, 4), (4, 76), (77, 4), (77, 76), (124, 4), (124, 76), (16, -8), (112, -8)]
BOSS_D, CB_D, CB_H, HOLE = 8.0, 6.0, 1.8, 3.4
BOSS_D_AT = {(77, 76): 7.0}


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


def shell():
    c = component('Case shell (ASA)')
    s = prism(c, 'Case shell (ASA)', 'z', BACK, RIM, [rect(SX0, SY0, SX1, SY1, SR)])[0]
    # The kit's room: 0.3 round it, down to 0.5 behind the battery.
    prism(c, 'Room for the kit', 'z', FLOOR_IN, RIM + 0.1, [rect(KX0 - GAP, KY0 - GAP, KX1 + GAP, KY1 + GAP, 4 + GAP)], CUT, [s])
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
    prism(c, 'Ports and power button', 'x', SX0 - 0.1, KX0 - GAP + 0.1, [rect(7.5, -13.6, 72.5, RIM + 0.1)], CUT, [s])
    # The top edge: the first MMCX port; the second with the GNSS antenna's SMA in one opening, its roof at 45°.
    prism(c, 'MMCX port', 'y', KY1 + GAP - 0.1, SY1 + 0.1, [('circle', 16.0, -7.25, 7.0)], CUT, [s])
    prism(c, 'Antenna and MMCX port', 'y', KY1 + GAP - 0.1, SY1 + 0.1,
          [('poly', [(61.0, -21.35), (57.1, -19.74), (55.5, -15.85), (55.5, -11.5), (65.0, -2.0), (68.0, -5.0),
                     (68.0, -13.0), (66.5, -15.85), (64.9, -19.74)])], CUT, [s])
    # Edges: 45° round the back (on the bed), 0.6 round the rim.
    chamfer_face_loops(c, s, BACK, BACK_CHAMFER, True)
    chamfer_face_loops(c, s, RIM, 0.6, False)
    look(s, 'ASA natural', (240, 230, 205))
    return s


def port_door():
    c = component('Port door (TPU 95A)')
    # A flange 1.2 over the notch, a plug 2.0 into it (0.4 short of the Tab5), a pull tab in the flange's plane
    # standing 2 in front of the rim.
    d = prism(c, 'Port door (TPU 95A)', 'x', SX0 - 1.2, SX0,
              [rect(6.0, -15.0, 62.0, RIM, 1.0), rect(30.0, -1.0, 40.0, RIM + 2.0, 1.0)])[0]
    prism(c, 'Plug', 'x', SX0, KX0 - 0.4, [rect(7.65, -13.35, 61.9, RIM, 0.8)], JOIN, [d])
    chamfer_face_loops(c, d, SX0 - 1.2, 0.4, True, 'x')
    look(d, 'TPU 95A orange, light', (240, 140, 80))
    return d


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


def build_case():
    for occ in [o for o in root.occurrences if o.component.name.startswith(('Case ', 'Port door'))]:
        occ.deleteMe()
    shell()
    print('built the shell')
    port_door()
    print('built the port door')
    show_screen()
    print("the screen shows the station's stage")

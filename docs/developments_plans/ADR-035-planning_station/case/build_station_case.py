"""Builds the station's case, as a concept, around the parts that build_station_parts.py builds.

The option of ADR-035 step 7: a rigid frame in ASA, a flat back plate screwed to the Tab5 and the keyboard, and a
sleeve in TPU 95A stretched over the kit and the frame. Run it in the design that holds the parts, after the parts'
builder has been run (it uses that file's helpers):

    g = {'__name__': 'station_case'}
    exec(open(CASE_DIR + 'build_station_parts.py').read(), g)
    exec(open(CASE_DIR + 'build_station_case.py').read(), g)
    g['build_case']()

The frame is the parts': the screen faces +Z, the front is z = 0, the Tab5's back z = -12; x 0..128 along the long
edge, y -52..80 from the keyboard's bottom edge to the Tab5's top edge.
"""

# The plate: on the Tab5's back and the keyboard's band, 3.0 thick; printed on its back (z = PB on the bed).
PF, PB = -12.0, -15.0
# The sleeve: walls 2.5, a lip 3 wide over the front, 1.6 proud of the screen; a lip 5 wide over the plate's back,
# 2.0 thick.
W, FL, FH, BL, BH = 2.5, 3.0, 1.6, 5.0, 2.0
X0, X1, Y0, Y1 = 0.0, 128.0, -52.0, 80.0

# The screws: five of the Tab5's own six M3 (on its back), the keyboard's two M3 holes. The sixth, at (77, 76), is
# between the antenna's way out and the battery's, both open to the top edge, so no plate can reach it. Button heads (ISO 7380, Ø5.7, 1.65
# high) in Ø6.0 counterbores 1.8 deep, 1.2 of plate under them.
TAB5_SCREWS = [(4, 4), (4, 76), (77, 4), (124, 4), (124, 76)]
KEYBOARD_SCREWS = [(16, -8), (112, -8)]
CB_D, CB_H, HOLE = 6.0, 1.8, 3.4


def frame():
    c = component('Case frame (ASA)')
    plate = prism(c, 'Case frame (ASA)', 'z', PB, PF, [('rect', X0, Y0, X1, Y1, 5)])[0]
    # Pads on its front, up to the keyboard's back (9.8 from its front), so the plate bears on the keyboard between
    # its feet and its band.
    prism(c, 'Pads under the keyboard', 'z', PF, -9.8,
          [('rect', 8, y, 120, y + 2, 1) for y in (-42, -32, -22)], JOIN, [plate])
    # Windows: the GNSS module through it; the battery's channel, open to the top edge so it slides out; the SMA's
    # way out, open to the top edge as far as the battery's channel; the battery's release button; the keyboard's
    # speaker slot on its back.
    cut = lambda name, shapes: prism(c, name, 'z', PB - 0.1, PF + 0.1, shapes, CUT, [plate])
    cut('GNSS module window', [('rect', 26.5, 12.5, 81.5, 69.3, 1)])
    cut('Battery channel', [('rect', 80.6, 9.0, 120.0, Y1 + 0.1)])
    cut('SMA way out', [('rect', 55.0, 69.0, 80.7, Y1 + 0.1)])
    cut('Release button', [('rect', 121.2, 46.2, 126.2, 53.8, 1)])
    cut('Keyboard speaker slot', [('rect', 89.7, -2.0, 111.5, -0.3)])
    # The screws: counterbore from the bed, then the stacked bridge layers (a slot 3.4 wide, then a 3.4 square),
    # then the clearance hole.
    screws = TAB5_SCREWS + KEYBOARD_SCREWS
    prism(c, 'Counterbores', 'z', PB - 0.1, PB + CB_H, [('circle', x, y, CB_D) for x, y in screws], CUT, [plate])
    prism(c, 'Bridge layer 1', 'z', PB + CB_H, PB + CB_H + 0.2,
          [('rect', x - 2.5, y - HOLE / 2, x + 2.5, y + HOLE / 2) for x, y in screws], CUT, [plate])
    prism(c, 'Bridge layer 2', 'z', PB + CB_H + 0.2, PB + CB_H + 0.4,
          [('rect', x - HOLE / 2, y - HOLE / 2, x + HOLE / 2, y + HOLE / 2) for x, y in screws], CUT, [plate])
    prism(c, 'Screw holes', 'z', PB + CB_H + 0.4, PF + 0.1, [('circle', x, y, HOLE) for x, y in screws], CUT, [plate])
    look(plate, 'ASA', (70, 90, 110))
    return plate


def sleeve():
    c = component('Case sleeve (TPU 95A)')
    zb, zf = PB - BH, FH
    s = prism(c, 'Case sleeve (TPU 95A)', 'z', zb, zf, [('rect', X0 - W, Y0 - W, X1 + W, Y1 + W, 4)])[0]
    prism(c, 'Inside', 'z', PB, 0, [('rect', X0, Y0, X1, Y1, 4)], CUT, [s])
    prism(c, 'Front opening', 'z', -0.1, zf + 0.1, [('rect', X0 + FL, Y0 + FL, X1 - FL, Y1 - FL, 2)], CUT, [s])
    prism(c, 'Back opening', 'z', zb - 0.1, PB + 0.1, [('rect', X0 + BL, Y0 + BL, X1 - BL, Y1 - BL, 3)], CUT, [s])
    # Left edge: a flap over the ports (Port A, the jack, USB-C, USB-A), cut free on three sides by a 0.6 slit, its
    # hinge along the back; a tab on its free edge. A nub over the power button, pressed through the wall.
    left = lambda name, shapes, op=CUT: prism(c, name, 'x', X0 - W - 0.1, X0 + 0.1, shapes, op, [s])
    left('Port flap slit', [('rect', 7.0, -5.6, 62.5, -5.0), ('rect', 7.0, -13.0, 7.6, -5.0),
                            ('rect', 61.9, -13.0, 62.5, -5.0)])
    prism(c, 'Port flap tab', 'x', X0 - W, X0 - W - 1.2, [('rect', 30.0, -7.0, 40.0, -5.6, 0.5)], JOIN, [s])
    prism(c, 'Power button nub', 'x', X0 - W, X0 - W - 1.0, [('rect', 65.0, -8.5, 71.0, -4.5, 1)], JOIN, [s])
    # Top edge: the two MMCX ports; the battery's way out (the wall and the back lip); the GNSS antenna's cable, a
    # slot open to the back so the cable slides in.
    prism(c, 'MMCX ports', 'y', Y1 - 0.1, Y1 + W + 0.1, [('circle', 16, -7.25, 7), ('circle', 65, -7.25, 7)], CUT, [s])
    prism(c, 'Battery way out', 'z', zb - 0.1, -5.5, [('rect', 80.6, Y1 - BL - 0.1, 120.0, Y1 + W + 0.1)], CUT, [s])
    prism(c, 'Antenna cable slot', 'z', zb - 0.1, -10.5, [('rect', 56.0, Y1 - BL - 0.1, 66.0, Y1 + W + 0.1)], CUT, [s])
    # Right edge: the slot beside the release button (its purpose not known), left open; the release button through
    # the back lip.
    prism(c, 'Right edge slot', 'x', X1 - 0.1, X1 + W + 0.1, [('rect', 40.0, -12.5, 60.0, -10.0)], CUT, [s])
    prism(c, 'Release button', 'z', zb - 0.1, PB + 0.1, [('rect', 121.2, 46.2, 126.2, 53.8, 1)], CUT, [s])
    # Front lip: the camera and the two microphones.
    prism(c, 'Camera and microphones', 'z', -0.1, zf + 0.1,
          [('circle', 123.55, 40.0, 7.0), ('circle', 23.5, 77.0, 2.0), ('circle', 57.2, 77.0, 2.0)], CUT, [s])
    look(s, 'TPU 95A', (35, 35, 38), 0.85)
    return s


def build_case():
    for occ in [o for o in root.occurrences if o.component.name.startswith('Case ')]:
        occ.deleteMe()
    frame()
    print('built the frame')
    sleeve()
    print('built the sleeve')

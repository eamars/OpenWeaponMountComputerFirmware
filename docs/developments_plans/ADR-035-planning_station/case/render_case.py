"""Draws the case's pictures into this folder: the closed case from the front, the left and the back, the exploded view,
and the five steps of the assembly manual (plan.md, How it goes together). Each step shows only the parts it handles,
moved apart as the step moves them; keep-outs are hidden, and every part is put back after.

Run it in Fusion, through the Fusion MCP script call, after build_station_case.py has built the case (CASE_DIR is this
folder, with its slash):

    g = {'__name__': 'station_case'}
    exec(open(CASE_DIR + 'build_station_parts.py').read(), g)
    exec(open(CASE_DIR + 'build_station_case.py').read(), g)
    t = {'CASE_DIR': CASE_DIR}
    exec(open(CASE_DIR + 'render_case.py').read(), t)
    t['render_all']()
"""

import adsk.core, adsk.fusion, math

D = CASE_DIR
C = (6.4, 1.4, -1.4)


def shot(app, name, eye):
    vp = app.activeViewport
    cam = vp.camera
    cam.cameraType = adsk.core.CameraTypes.PerspectiveCameraType
    cam.eye = adsk.core.Point3D.create(*eye)
    cam.target = adsk.core.Point3D.create(*C)
    cam.upVector = adsk.core.Vector3D.create(0, 0, 1)
    vp.camera = cam
    cam = vp.camera
    cam.isFitView = True
    vp.camera = cam
    vp.refresh()
    vp.saveAsImageFile(D + name, 1600, 1100)


def kind(o):
    n = o.component.name
    for pre, k in (('Case front', 'housing'), ('Case back', 'cover'), ('Case USB', 'door'), ('Case power', 'button'),
                   ('Case screws, kit', 'kitscrews'), ('Case inserts, left', 'il'), ('Case inserts, right', 'ir'), ('Case screws, housing left', 'hl'),
                   ('Case screws, housing right', 'hr')):
        if n.startswith(pre):
            return k
    return 'kit'


def render_all():
    app = adsk.core.Application.get()
    des = adsk.fusion.Design.cast(app.activeProduct)
    root = des.rootComponent
    hidden = []
    for o in root.occurrences:
        for b in o.bRepBodies:
            if b.name.startswith('Keep-out') and b.isLightBulbOn:
                b.isLightBulbOn = False
                hidden.append(b)
    occs = list(root.occurrences)
    flip = adsk.core.Matrix3D.create()
    flip.setToRotation(math.pi, adsk.core.Vector3D.create(0, 1, 0), adsk.core.Point3D.create(*C))
    allk = {'housing', 'cover', 'door', 'button', 'kit', 'kitscrews', 'hl', 'hr', 'il', 'ir'}

    def pose(moves, show, flipped=True):
        for o in occs:
            k = kind(o)
            o.isLightBulbOn = k in show
            m = adsk.core.Matrix3D.create()
            m.translation = adsk.core.Vector3D.create(*moves.get(k, (0, 0, 0)))
            if flipped:
                m.transformBy(flip)
            o.transform = m

    pose({}, allk, False)
    shot(app, 'case_front.png', (C[0] - 30, C[1] - 40, C[2] + 50))
    shot(app, 'case_left.png', (C[0] - 55, C[1] - 12, C[2] + 22))
    pose({}, allk)
    shot(app, 'case_back.png', (C[0] + 30, C[1] - 40, C[2] + 50))
    pose({'housing': (0, 0, 6.0), 'cover': (0, 0, -4.0), 'door': (-3.5, 0, 6.0), 'button': (-3.5, 0, 6.0),
          'kit': (0, 0, 1.0), 'kitscrews': (0, 0, -7.0), 'hl': (-2.0, 0, 6.0), 'hr': (2.0, 0, 6.0),
          'il': (-1.2, 0, -4.0), 'ir': (1.2, 0, -4.0)}, allk, False)
    shot(app, 'case_exploded.png', (C[0] - 26, C[1] - 32, C[2] + 22))
    pose({'door': (-1.4, 0, 0), 'button': (2.2, 0, -0.6)}, {'housing', 'door', 'button'})
    shot(app, 'assembly_1_housing.png', (C[0] + 26, C[1] - 30, C[2] + 30))
    # the inserts into the cover's sides: the cover as it lies, block up, each insert 12 mm out of its seat
    pose({'il': (-1.2, 0, 0), 'ir': (1.2, 0, 0)}, {'cover', 'il', 'ir'}, False)
    shot(app, 'assembly_2_inserts.png', (C[0] - 24, C[1] - 30, C[2] + 26))
    pose({'cover': (0, 0, -3.0), 'il': (0, 0, -3.0), 'ir': (0, 0, -3.0), 'kitscrews': (0, 0, -5.0)},
         {'kit', 'cover', 'il', 'ir', 'kitscrews'})
    shot(app, 'assembly_3_cover_on_kit.png', (C[0] + 26, C[1] - 34, C[2] + 32))
    pose({'cover': (0, 0, -4.0), 'il': (0, 0, -4.0), 'ir': (0, 0, -4.0), 'kit': (0, 0, -4.0), 'kitscrews': (0, 0, -4.0)},
         {'kit', 'cover', 'il', 'ir', 'kitscrews', 'housing', 'door', 'button'})
    shot(app, 'assembly_4_into_housing.png', (C[0] + 26, C[1] - 34, C[2] + 30))
    pose({'hl': (-1.5, 0, 0), 'hr': (1.5, 0, 0)}, allk)   # out of their walls, in the model's x
    shot(app, 'assembly_5_closed.png', (C[0] + 46, C[1] - 22, C[2] + 22))
    for o in occs:
        o.transform = adsk.core.Matrix3D.create()
        o.isLightBulbOn = True
    for b in hidden:
        b.isLightBulbOn = True
    print('renders ok')

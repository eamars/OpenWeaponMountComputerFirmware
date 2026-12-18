"""The printed parts' sharp edges: every place two faces meet at a corner (not tangent, not a chamfer's own 45),
convex or concave, along the print's Z (vertical) or not, with its length and midpoint. Today the vertical ones left
are the USB-C opening's four, the power button recess's two inside corners and the back cover's bridge layers (64);
plan.md, Every edge looked at, says why.

Run it in Fusion, through the Fusion MCP script call, after build_station_case.py has built the case (CASE_DIR is this
folder, with its slash):

    t = {'CASE_DIR': CASE_DIR}
    exec(open(CASE_DIR + 'edge_audit.py').read(), t)
    rows = t['audit']()
"""

import adsk.core, adsk.fusion, math, time

PARTS = [('Case front housing (ASA)', (0, 0, -1)), ('Case back cover (ASA)', (0, 0, 1)),
         ('Case USB-C door (TPU 95A)', (1, 0, 0)), ('Case power button (TPU 95A)', (-1, 0, 0))]


def unit(v):
    n = math.sqrt(sum(c * c for c in v))
    return [c / n for c in v] if n else v


def audit(max_list=400):
    """Every edge where two faces meet at a corner (not tangent): convex or concave, its direction against the print's
    up, its length and midpoint (mm). Edges where the faces meet at 135 degrees or more (a chamfer's edges) are left out."""
    t0 = time.time()
    des = adsk.fusion.Design.cast(adsk.core.Application.get().activeProduct)
    root = des.rootComponent
    out = {}
    for name, up in PARTS:
        comp = [o.component for o in root.occurrences if o.component.name == name][0]
        body = comp.bRepBodies.item(0)
        rows = []
        for e in body.edges:
            if e.faces.count != 2:
                continue
            ok, p0, p1 = e.evaluator.getEndPoints()
            ok, ps, pe = e.evaluator.getParameterExtents()
            ok, mid = e.evaluator.getPointAtParameter((ps + pe) / 2)
            ok, tan = e.evaluator.getTangent((ps + pe) / 2)
            ns = []
            for f in e.faces:
                ok, prm = f.evaluator.getParameterAtPoint(mid)
                ok, n = f.evaluator.getNormalAtParameter(prm)
                ns.append([n.x, n.y, n.z])
            dot = sum(a * b for a, b in zip(*ns))
            if dot > math.cos(math.radians(50)):
                continue   # tangent, or a chamfer's own edge (45 degrees)
            # n1 - n2 leaves a convex corner into the air and goes into the solid at a concave one
            bis = unit([a - b for a, b in zip(*ns)])
            q = adsk.core.Point3D.create(mid.x + bis[0] * 0.002, mid.y + bis[1] * 0.002, mid.z + bis[2] * 0.002)
            inside = body.pointContainment(q) == adsk.fusion.PointContainment.PointInsidePointContainment
            t = unit([tan.x, tan.y, tan.z])
            vert = abs(sum(a * b for a, b in zip(t, up))) > 0.95
            length = e.length * 10
            rows.append({'convex': not inside, 'vertical': vert, 'len': round(length, 2),
                         'mid': tuple(round(c * 10, 1) for c in (mid.x, mid.y, mid.z)),
                         'curve': e.geometry.curveType == adsk.core.Curve3DTypes.Line3DCurveType and 'line' or 'curve',
                         'angle': round(math.degrees(math.acos(max(-1, min(1, dot)))))})
        out[name] = rows
    print('audit took %.1f s' % (time.time() - t0))
    return out

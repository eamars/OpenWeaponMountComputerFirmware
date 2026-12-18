"""Every touch with everything home, between a printed part and anything else: the kit, the screws and inserts, the
other printed parts. Today it should list only the inserts' knurls in their seats (2.4 mm3 each) and the USB-C door's
plug in its opening (1.5 mm3); anything else is a clash. Run it before and after a change and compare.

Run it in Fusion, through the Fusion MCP script call, after build_station_case.py has built the case (CASE_DIR is this
folder, with its slash):

    g = {'__name__': 'station_case'}
    exec(open(CASE_DIR + 'build_station_parts.py').read(), g)
    exec(open(CASE_DIR + 'build_station_case.py').read(), g)
    t = {'CASE_DIR': CASE_DIR}
    exec(open(CASE_DIR + 'contact_check.py').read(), t)
    print(t['home_touches'](g))
"""

import adsk.core, adsk.fusion

CASE = ('Case front housing', 'Case back cover', 'Case USB-C door', 'Case power button')


def home_touches(g):
    """Every touch, with everything home, between a printed part and anything else (kit, screws, inserts, other
    printed parts): {(part, other): mm3}."""
    root, des = g['root'], g['des']
    bodies = []
    for o in root.occurrences:
        bodies += g['_occ_bodies'](o)
    printed = [b for b in bodies if b.name.startswith(CASE)]
    out = {}
    coll = adsk.core.ObjectCollection.create()
    for b in bodies:
        coll.add(b)
    res = des.analyzeInterference(des.createInterferenceInput(coll))
    for i in range(res.count):
        ib = res.item(i).interferenceBody
        p = ib.faces.item(0).pointOnFace
        a = g['_holding'](printed, p)
        if a is None:
            continue
        b = g['_holding']([x for x in bodies if x is not a], p)
        k = (g['_label'](a), g['_label'](b) if b else '?')
        out[k] = round(out.get(k, 0) + ib.volume * 1000, 2)
    return out

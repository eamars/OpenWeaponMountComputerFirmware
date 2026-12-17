"""Slices printed parts with Bambu Studio on the owner's own profiles and reports where support would go.

The Fusion checker reads every flat face that points down as a bridge, so it cannot tell a bridge (held at both ends)
from a ledge held at one. The slicer can: slice with supports switched on, from the bed only, at the profile's own
threshold, and every place it lays support is an overhang to design out.

usage:
    python -I slice_check.py OUT_DIR part.stl:FILAMENT [part.stl:FILAMENT ...]

Each STL must already stand in its print orientation (z up, on z = 0). FILAMENT is a filament preset's name, a user
one or a system one ("Bambu ASA @BBL X2D 0.4 nozzle"). Prints, for each part: the time and weight with the owner's
process as it is, then the support and overhang regions in the part's own bed frame (x, y from the part's corner on
the bed, z the height), with supports on.

What the command line needs, found the hard way (Bambu Studio 2.9):
- Presets must be whole: a user preset only names its parent (`inherits`); flatten() follows the chain.
- The printer keeps its `inherits` (the system printer's name) and every other preset lists that name in
  `compatible_printers`, or the slice stops: "not compatible with the process preset".
- `curr_bed_type` goes in the presets (the textured plate here); the --curr-bed-type flag crashes it.
- Each preset needs its `type`; a filament its `filament_id`.
- --export-3mf fails ("Failed exporting 3mf files"); the G-code is written anyway, so it is left out.
- Support interface on a second filament (HIPS on the other nozzle) crashes it, either way round. The check uses the
  part's own filament for support: it is where support goes that matters, not what it is made of.
- --help prints nothing (a GUI program); result.json in the output folder says how a slice ended.
"""
import collections
import json
import os
import subprocess
import sys

EXE = r'C:/Program Files/Bambu Studio/bambu-studio.exe'
SYS = r'C:/Program Files/Bambu Studio/resources/profiles/BBL'
USR_ROOT = os.path.expandvars(r'%APPDATA%/BambuStudio/user')
PRINTER = 'Bambu Lab X2D 0.4 nozzle - No Retraction to AMS'
PROCESS = '0.2mm_slow'
BED = 'Textured PEI Plate'


def user_dirs():
    return [os.path.join(USR_ROOT, d) for d in sorted(os.listdir(USR_ROOT))] if os.path.isdir(USR_ROOT) else []


def find(kind, name):
    for root in [os.path.join(u, kind) for u in user_dirs()] + [os.path.join(u, kind, 'base') for u in user_dirs()]:
        p = os.path.join(root, name + '.json')
        if os.path.exists(p):
            return p
    for dp, _, fs in os.walk(os.path.join(SYS, kind)):
        if name + '.json' in fs:
            return os.path.join(dp, name + '.json')
    raise SystemExit('no %s preset named %r' % (kind, name))


def flatten(kind, name):
    d = json.load(open(find(kind, name), encoding='utf-8'))
    base = flatten(kind, d['inherits']) if d.get('inherits') else {}
    base.update(d)
    return base


def write(path, d):
    json.dump(d, open(path, 'w', encoding='utf-8'), indent=1)
    return path.replace('\\', '/')


def presets(out):
    m = flatten('machine', PRINTER)
    parent = json.load(open(find('machine', PRINTER), encoding='utf-8')).get('inherits', PRINTER)
    m.update({'inherits': parent, 'from': 'User', 'type': 'machine', 'curr_bed_type': BED, 'default_bed_type': BED})
    common = {'compatible_printers': [parent], 'compatible_printers_condition': '', 'curr_bed_type': BED}
    p = flatten('process', PROCESS)
    p.pop('inherits', None)
    p.update(common, type='process', **{'from': 'User'})
    s = dict(p, enable_support='1', support_on_build_plate_only='1', bridge_no_support='1')
    return write(os.path.join(out, 'printer.json'), m), write(os.path.join(out, 'process.json'), p), \
        write(os.path.join(out, 'process_support.json'), s), common


def filament(out, name, common):
    f = flatten('filament', name)
    f.pop('inherits', None)
    f.update(common, type='filament', **{'from': 'User'})
    f.setdefault('filament_id', 'GFB99')
    f.setdefault('version', '2.7.0.7')
    return write(os.path.join(out, 'filament_%d.json' % abs(hash(name))), f)


def slice_(out, stl, printer, process, fil):
    os.makedirs(out, exist_ok=True)
    subprocess.run([EXE, '--slice', '0', '--arrange', '1', '--orient', '0', '--load-settings', printer + ';' + process,
                    '--load-filaments', fil, '--outputdir', out, stl], capture_output=True)
    r = json.load(open(os.path.join(out, 'result.json')))
    if r.get('return_code') != 0:
        raise SystemExit('%s: %s' % (stl, r.get('error_string')))
    return os.path.join(out, 'plate_1.gcode')


def features(gcode):
    feat, z, x, y = None, 0.0, 0.0, 0.0
    pts = collections.defaultdict(list)
    head = {}
    for line in open(gcode, encoding='utf-8', errors='ignore'):
        if line.startswith('; FEATURE:'):
            feat = line[10:].strip()
        elif line.startswith('; Z_HEIGHT:'):
            z = float(line[11:])
        elif line.startswith('; model printing time') or line.startswith('; total filament weight'):
            head[line.split(':')[0][2:].strip()] = line.split(':', 1)[1].strip()
        elif line[:3] in ('G1 ', 'G2 ', 'G3 '):
            w = dict((t[0], float(t[1:])) for t in line.split()[1:] if t[0] in 'XYE' and len(t) > 1)
            nx, ny = w.get('X', x), w.get('Y', y)
            if w.get('E', 0) > 0 and feat:
                pts[feat].append((nx, ny, z))
            x, y = nx, ny
    return head, pts


def regions(P, cell=3.0):
    grid = collections.defaultdict(list)
    for p in P:
        grid[tuple(round(c / cell) for c in p)].append(p)
    seen, out = set(), []
    for k in grid:
        if k in seen:
            continue
        stack, grp = [k], []
        seen.add(k)
        while stack:
            c = stack.pop()
            grp += grid[c]
            for d in [(a, b, e) for a in (-1, 0, 1) for b in (-1, 0, 1) for e in (-1, 0, 1)]:
                n = (c[0] + d[0], c[1] + d[1], c[2] + d[2])
                if n in grid and n not in seen:
                    seen.add(n)
                    stack.append(n)
        out.append(grp)
    return sorted(out, key=len, reverse=True)


def main():
    out = os.path.abspath(sys.argv[1])
    os.makedirs(out, exist_ok=True)
    printer, process, support, common = presets(out)
    for arg in sys.argv[2:]:
        stl, fname = arg.rsplit(':', 1) if ':' in arg[2:] else (arg, 'Bambu ASA @BBL X2D 0.4 nozzle')
        stl = os.path.abspath(stl).replace('\\', '/')
        fil = filament(out, fname, common)
        tag = os.path.splitext(os.path.basename(stl))[0]
        head, _ = features(slice_(os.path.join(out, tag), stl, printer, process, fil))
        _, pts = features(slice_(os.path.join(out, tag + '_support'), stl, printer, support, fil))
        ow = pts['Outer wall']
        x0, y0 = min(p[0] for p in ow), min(p[1] for p in ow)
        print('== %s (%s): %s, %s g' % (tag, fname, head.get('model printing time', '?'),
                                         head.get('total filament weight [g]', '?')))
        for f in ('Support', 'Support interface', 'Overhang wall', 'Bridge'):
            groups = regions(pts.get(f, []))
            print('  %s: %s' % (f, len(groups) or 'none'))
            for g in groups[:12]:
                r = lambda i: (min(p[i] for p in g), max(p[i] for p in g))
                print('    x %6.1f..%6.1f  y %6.1f..%6.1f  z %5.1f..%5.1f' % (
                    r(0)[0] - x0, r(0)[1] - x0, r(1)[0] - y0, r(1)[1] - y0, *r(2)))


if __name__ == '__main__':
    main()

"""The station's compass on a PC, before there is a module: what heading the M5Stack GNSS module's BMM150 and BMI270 can
give on the assembled station, and what an error in it costs a hold (ADR-038).

    venv/Scripts/python.exe docs/developments_plans/ADR-038-station_compass/compass_sim.py

It makes the field the magnetometer would read, runs the calibration (three full turns, as the unit's) and the
tilt-compensated heading over it, and prints the errors. Nothing here has met a real module: the numbers marked
"assumed" are guesses to be replaced when one is commissioned (commissioning.md).

Frame, the station's (st_board_esp.c): x to the right of the screen, y up it, z out of it. It points with its back, -z.
World: x magnetic east, y magnetic north, z up. A heading is clockwise from magnetic north.
"""
import numpy as np

RNG = np.random.default_rng(38)

# The Earth's field, uT and degrees: WMM2025 for 2026-12-29 (BGS, geomag.bgs.ac.uk). Dip > 0 points down
PLACES = {"Auckland": (53.49, -62.81), "Christchurch": (57.18, -68.58), "Invercargill": (59.40, -71.48),
          "Kaitaia": (52.98, -61.56)}
OFFSET = np.array([36.0, 36.0, 18.0])       # hard iron on one Tab5 with its M135, uT (Sudrien's example)
RADII = np.array([53.0, 56.0, 53.0])        # and the same fit's three radii
SKEW = 0.02                                 # soft iron between the axes: assumed, as large as the radii's spread
NOISE = 0.3                                 # BMM150 at its high accuracy preset, 20 a second, uT RMS (datasheet)
LSB = 0.3                                   # its resolution, uT
OFFSET_LEFT = 1.0                           # its zero's drift after a calibration, uT a axis (datasheet: +-2 over -40..85 C)
ACC_ZERO = 0.020                            # BMI270 zero-g offset, g a axis (datasheet, over life)
ACC_NOISE = 0.002                           # g
MISALIGNED = 0.5                            # the two chips on one board against each other, degrees: assumed
K_65 = 1.65 / 4.4704                        # mil a m/s of full-value wind: 6.5 Creedmoor 140 ELD-M at 800 m
K_22 = 2.65 / 4.4704                        # the same, .22 LR standard velocity at 200 m

D = np.degrees
R = np.radians


def rot(axis, deg):
    """Turns a vector by deg about the axis (right-handed)."""
    a = np.asarray(axis, float) / np.linalg.norm(axis)
    c, s = np.cos(R(deg)), np.sin(R(deg))
    k = np.array([[0, -a[2], a[1]], [a[2], 0, -a[0]], [-a[1], a[0], 0]])
    return np.eye(3) + s * k + (1 - c) * k @ k


def world_field(place):
    f, dip = PLACES[place]
    return np.array([0.0, f * np.cos(R(dip)), -f * np.sin(R(dip))])


def upright(heading, inclination=0.0, roll=0.0):
    """The station's axes as columns in the world, its back pointing at the heading, up by the inclination."""
    h, i = R(heading), R(inclination)
    back = np.array([np.sin(h) * np.cos(i), np.cos(h) * np.cos(i), np.sin(i)])
    right = np.cross([0, 0, 1.0], -back)
    right /= np.linalg.norm(right)                      # the screen faces the user: its right is his right
    m = np.column_stack([right, np.cross(-back, right), -back])
    return m @ rot([0, 0, 1], roll)


def soft_iron():
    s = np.diag(RADII / RADII.mean())
    s[0, 1] = s[1, 0] = SKEW
    s[1, 2] = s[2, 1] = -SKEW
    s[0, 2] = s[2, 0] = SKEW
    return s


def measured(attitudes, field, soft, offset, noise, extra=None):
    """What the magnetometer reads: the field in the station's frame, bent by its iron, moved, with noise, in steps."""
    b = np.einsum("nji,j->ni", attitudes, field) if field.ndim == 1 else np.einsum("nji,nj->ni", attitudes, field)
    b = b @ soft.T + offset + (0 if extra is None else extra)
    return np.round((b + RNG.normal(0, noise, b.shape)) / LSB) * LSB if noise else b


def heading(mag, acc):
    """Tilt-compensated: east is the field crossed with up, north is up crossed with east."""
    up = acc / np.linalg.norm(acc, axis=-1, keepdims=True)
    east = np.cross(mag, up)
    north = np.cross(up, east)
    east /= np.linalg.norm(east, axis=-1, keepdims=True)
    north /= np.linalg.norm(north, axis=-1, keepdims=True)
    return D(np.arctan2(-east[..., 2], -north[..., 2]))


def apart(a, b):
    return (np.asarray(a) - b + 180) % 360 - 180


# ---- the calibration ----------------------------------------------------------------------------------------------

def three_turns(share=1.0, hz=20, seconds=20, wobble=5.0):
    """Steering wheel (about z), somersault (about x), revolving door (about y), each share of 330 degrees."""
    out, n = [], int(hz * seconds / 3)
    for axis in ([0, 0, 1], [1, 0, 0], [0, 1, 0]):
        start = upright(RNG.uniform(0, 360))
        w = np.cumsum(RNG.normal(0, 1, (n, 2)), axis=0)
        w = wobble * w / max(1e-9, np.abs(w).max())
        for i in range(n):
            out.append(start @ rot([1, 0, 0], w[i, 0]) @ rot([0, 1, 0], w[i, 1]) @ rot(axis, 330 * share * i / n))
    return np.array(out)


def fit_sphere(m):
    a = np.column_stack([2 * m, np.ones(len(m))])
    x = np.linalg.lstsq(a, (m ** 2).sum(1), rcond=None)[0]
    return x[:3], np.eye(3)


def fit_ellipsoid(m):
    """Offset and a symmetric matrix that makes the ellipsoid a sphere of its mean radius (nine numbers)."""
    c = m.mean(0)
    x, y, z = ((m - c) / 50).T
    a = np.column_stack([x * x, y * y, z * z, 2 * x * y, 2 * x * z, 2 * y * z, 2 * x, 2 * y, 2 * z])
    v = np.linalg.lstsq(a, np.ones(len(m)), rcond=None)[0]
    q = np.array([[v[0], v[3], v[4]], [v[3], v[1], v[5]], [v[4], v[5], v[2]]])
    o = -np.linalg.solve(q, v[6:9])
    q /= 1 + o @ q @ o
    w, e = np.linalg.eigh(q)
    if (w <= 0).any():
        return fit_sphere(m)
    root = e @ np.diag(np.sqrt(w)) @ e.T
    return o * 50 + c, root / np.cbrt(np.linalg.det(root))


def spread(m, cal):
    s = np.linalg.norm((m - cal[0]) @ cal[1].T, axis=1)
    return s.std(), s.mean()


# ---- one station held upright, all round ---------------------------------------------------------------------------

LOOKS = [(h, i, r) for h in range(0, 360, 15) for i in (-10, 0, 10, 25) for r in (-5, 0, 5)]
ATT = np.array([upright(*k) for k in LOOKS])
TRUE = np.array([k[0] for k in LOOKS], float)


def errors(cal, place="Auckland", shift=None, acc_zero=None, noise=0.0, averaged=20, misaligned=None):
    mag = measured(ATT, world_field(place), soft_iron(), OFFSET, 0.0, shift)
    if noise:
        mag = mag + RNG.normal(0, np.hypot(noise, LSB / np.sqrt(12)) / np.sqrt(averaged), mag.shape)
    mag = (mag - cal[0]) @ cal[1].T
    if misaligned is not None:
        mag = mag @ misaligned.T
    acc = np.einsum("nji,j->ni", ATT, np.array([0, 0, 1.0])) + (0 if acc_zero is None else acc_zero)
    return apart(heading(mag, acc), TRUE)


def row(name, e, w=46):
    e = np.abs(np.concatenate([np.ravel(x) for x in e]))
    print(f"  {name:<{w}} {np.sqrt((e ** 2).mean()):6.1f} {np.percentile(e, 95):6.1f} {e.max():6.1f}")
    return np.sqrt((e ** 2).mean()), np.percentile(e, 95)


HEAD = f"  {'':<46} {'RMS':>6} {'95%':>6} {'worst':>6}"
perfect = (OFFSET, np.linalg.inv(soft_iron()))


def limits():
    print("Limiting cases")
    assert np.abs(errors(perfect)).max() < 1e-6
    print("  no error in, no error out: 0.000 degrees, every heading and tilt")
    ideal = (np.zeros(3), np.eye(3))
    for d in (1.0, 5.0, 12.0):
        h = np.arange(0, 360.0, 0.5)
        a = np.array([upright(x) for x in h])
        m = measured(a, world_field("Auckland"), np.eye(3), np.zeros(3), 0) + np.array([d, 0, 0])
        e = np.abs(apart(heading(m - ideal[0], np.tile([0, 1.0, 0], (len(h), 1))), h)).max()
        want = D(np.arcsin(d / np.linalg.norm(world_field("Auckland")[:2])))
        assert abs(e - want) < 0.05
        print(f"  {d:4.0f} uT sideways: worst {e:5.2f}, asin(d / horizontal field) {want:5.2f}")
    for place in ("Auckland", "Christchurch"):
        a = np.array([upright(0)])
        m = measured(a, world_field(place), np.eye(3), np.zeros(3), 0)
        e = abs(heading(m, np.array([[np.sin(R(1.0)), np.cos(R(1.0)), 0]]))[0])
        want = abs(np.tan(R(PLACES[place][1])))
        assert abs(e - want) < 0.05
        print(f"  1 degree of tilt error in {place}: {e:4.2f} degrees of heading, tan(dip) {want:4.2f}")
    m = measured(three_turns(), world_field("Auckland"), soft_iron(), OFFSET, 0)
    o, _ = fit_ellipsoid(m)
    assert np.abs(o - OFFSET).max() < 0.02
    print(f"  the fit on readings with no noise finds the offset: {np.round(o, 2)} uT")


def calibrations(n=60):
    print("\n1. The calibration alone (Auckland; degrees; noise of the high accuracy preset)\n" + HEAD)
    b = world_field("Auckland")
    row("not calibrated (the published offset left in)", [errors((np.zeros(3), np.eye(3)))])
    for name, share, wob in (("three full turns", 1.0, 5), ("three turns stopped at half", 0.5, 5)):
        ms = [measured(three_turns(share, wobble=wob), b, soft_iron(), OFFSET, NOISE) for _ in range(n)]
        for fname, fit in (("offset only", fit_sphere), ("offset and shape", fit_ellipsoid)):
            row(f"{name}, {fname}", [errors(fit(m)) for m in ms])


def budget(n=400):
    print("\n2. A calibrated station, a second's readings averaged (degrees)\n" + HEAD)
    out = {}
    for place in ("Auckland", "Christchurch"):
        parts = {
            "the magnetometer's zero, 1 uT an axis": (1, 0, 0),
            "the accelerometer's zero, 20 mg an axis": (0, 1, 0),
            "the two chips 0.5 degrees apart": (0, 0, 1),
            "all three, noise and the fit": (1, 1, 1),
            "the same, the accelerometer's zero at 4 mg": (1, .2, 1),
        }
        for name, (mz, az, mis) in parts.items():
            es = []
            for _ in range(n):
                whole = mz and mis
                cal = perfect
                if whole:
                    cal = fit_ellipsoid(measured(three_turns(), world_field(place), soft_iron(), OFFSET, NOISE)) \
                        if len(es) % 4 == 0 else kept
                    kept = cal
                es.append(errors(cal, place, RNG.normal(0, OFFSET_LEFT, 3) * mz, RNG.normal(0, ACC_ZERO, 3) * az,
                                 NOISE if whole else 0.0, 20,
                                 rot(RNG.normal(size=3), RNG.normal(0, MISALIGNED)) if mis else None))
            out[place, name] = row(f"{place}: {name}", es, 60)
    return out


def shifts(n=400):
    print("\n3. The station's own field moved since its calibration, by this much in any direction (Auckland, degrees)")
    print(HEAD)
    for d in (1, 2, 5, 10, 20, 80):
        v = RNG.normal(size=(n, 3))
        v = d * v / np.linalg.norm(v, axis=1, keepdims=True)
        row(f"{d} uT", [errors(perfect, shift=x) for x in v])
    wire = 2e-7 * 1.0 / 0.03 * 1e6
    print(f"  for scale: 1 A in one wire 3 cm away is {wire:.1f} uT; with its return beside it, far less")


def gate(n=60):
    print("\n4. The routine done where the field is not even (steel near by): what its spread says of the heading\n"
          f"  {'field changing by (RMS)':<28} {'spread':>8} {'RMS':>8} {'95%':>8}")
    b = world_field("Auckland")
    for amp in (0, 0.5, 1, 2, 4, 8):
        es, sd = [], []
        for _ in range(n):
            at = three_turns()
            w = np.cumsum(RNG.normal(0, 1, (len(at), 3)), axis=0)
            w -= w.mean(0)
            m = measured(at, b + amp * w / w.std(0), soft_iron(), OFFSET, NOISE)
            cal = fit_ellipsoid(m)
            sd.append(spread(m, cal)[0])
            es.append(errors(cal))
        e = np.abs(np.concatenate(es))
        print(f"  {f'{amp} uT an axis':<28} {np.mean(sd):8.1f} {np.sqrt((e ** 2).mean()):8.1f} {np.percentile(e, 95):8.1f}")


def hand(n=1500):
    print("\n5. Held in the hands, swaying (assumed 30 mg at 0.7 to 2 a second, 2 degrees): north from (degrees)\n"
          f"  {'':<46} {'RMS':>6} {'95%':>6}")
    b = world_field("Auckland")
    for name, secs in (("one reading", 0.0), ("half a second", 0.5), ("one second", 1.0), ("two seconds", 2.0)):
        es = []
        for _ in range(n):
            t = np.arange(max(1, int(secs * 20))) / 20
            f, p = RNG.uniform(0.7, 2.0, 3), RNG.uniform(0, 2 * np.pi, (2, 3))
            push = 0.030 * np.sin(2 * np.pi * f * t[:, None] + p[0])
            yaw = 2.0 * np.sin(2 * np.pi * f[0] * t + p[1, 0])
            at = np.array([upright(x) for x in 40 + yaw])
            m = measured(at, b, np.eye(3), np.zeros(3), NOISE)
            acc = np.einsum("nji,j->ni", at, np.array([0, 0, 1.0])) + push
            z = np.radians(apart(heading(m, acc), 0) - yaw)      # the gyroscope takes the turn out: what is left is north
            es.append(apart(D(np.arctan2(np.sin(z).mean(), np.cos(z).mean())), 40))
        e = np.abs(es)
        print(f"  {name:<46} {np.sqrt((e ** 2).mean()):6.1f} {np.percentile(e, 95):6.1f}")


def holds():
    print("\n6. What a heading error costs a hold, mil, when the wind's bearing did not come from the same north")
    print(f"   {K_65:.2f} mil a m/s full value (6.5 Creedmoor, 800 m), {K_22:.2f} (.22 LR, 200 m)")
    print(f"  {'error':<8}" + "".join(f"{f'6.5 {w} m/s':>12}" for w in (2, 4, 6)) + "".join(f"{f'.22 {w} m/s':>12}" for w in (2, 4)))
    th = R(np.arange(0, 360, 1.0))
    for e in (2, 5, 7, 10, 20, 45):
        d = np.abs(np.sin(th + R(e)) - np.sin(th)).max()
        print(f"  {e:<3}deg  " + "".join(f"{K_65 * w * d:12.2f}" for w in (2, 4, 6)) + "".join(f"{K_22 * w * d:12.2f}" for w in (2, 4)))
    print("  aimed targets and an aimed wind in one frame: 0.00 at any error (it turns them all alike)")
    print(f"  0.1 mil, the card's step, in 4 m/s: {D(2 * np.arcsin(0.1 / (K_65 * 4) / 2)):.1f} degrees at 800 m, "
          f"{D(2 * np.arcsin(0.1 / (K_22 * 4) / 2)):.1f} for the .22 at 200 m")


if __name__ == "__main__":
    limits()
    calibrations()
    budget()
    shifts()
    gate()
    hand()
    holds()

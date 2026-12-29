"""What the GNSS module's position, pressure and time are worth to a hold (the numbers of ADR-039).

    venv/Scripts/python.exe docs/developments_plans/ADR-039-gnss_services/service_numbers.py

A flat-fire point mass with the G7 drag table for a 6.5 Creedmoor (140 ELD-M, 2710 ft/s, G7 0.326), first held against a
published card for the same load; the .22 LR's slopes are read off a published chart. The receiver's and the barometer's
errors are their datasheets'.
"""
import numpy as np

# taluscamo.com's card for the load (59 F, sea level, 100 yd zero): yards, up mil, 10 mph wind mil, ft/s
CARD = [(800, 6.2, 1.5, 1677), (850, 6.8, 1.6, 1620), (900, 7.5, 1.7, 1563)]
# longrangescience.com's chart, CCI Standard 40 gr: yards, drop mil
RIM = [(100, 2.12), (125, 3.41), (200, 7.81), (225, 9.43)]

G7 = np.array([[0, .1198], [.5, .1194], [.7, .1202], [.8, .1242], [.85, .1306], [.9, .1464], [.925, .1660], [.95, .2054],
               [.975, .2993], [1, .3803], [1.025, .4015], [1.05, .4043], [1.1, .4014], [1.2, .3884], [1.3, .3732],
               [1.4, .3580], [1.5, .3440], [1.6, .3315], [1.7, .3209], [1.8, .3117], [1.9, .3042], [2, .2980],
               [2.2, .2864], [2.4, .2752], [2.6, .2643], [2.8, .2538], [3, .2437]])
CEP = 2.0                       # NEO-M9N-00B datasheet, metres, half of the fixes inside it
OMEGA = 7.292e-5                # the Earth's turn, radians a second


def fly(range_m, temp_c=15.0, hpa=1013.25, wind=0.0, step=2e-4):
    """Up (mil, 100 yd zero, sight 38 mm), wind (mil), speed (ft/s), time of flight (s)."""
    rho = hpa * 100 / (287.05 * (temp_c + 273.15))
    sound = 331.3 * np.sqrt(1 + temp_c / 273.15)
    k = rho * np.pi / 8 / (0.326 * 703.07)              # 703.07 kg/m2 = 1 lb/in2, the ballistic coefficient's unit
    pos, vel, t = np.zeros(3), np.array([826.0, 0.0, 0.0]), 0.0
    w, marks, out = np.array([0, 0, wind]), [91.44, range_m], []
    while len(out) < 2:
        def acc(v):
            r = v - w
            s = np.linalg.norm(r)
            return -k * np.interp(s / sound, G7[:, 0], G7[:, 1]) * s * r - np.array([0, 9.80665, 0])
        mid = vel + acc(vel) * step / 2
        new = pos + mid * step
        if new[0] >= marks[len(out)]:
            f = (marks[len(out)] - pos[0]) / (new[0] - pos[0])
            out.append((pos + f * (new - pos), t + f * step))
        vel, pos, t = vel + acc(mid) * step, new, t + step
    (z, _), (p, tof) = out
    up = 1000 * ((0.0381 - z[1]) / z[0] - (0.0381 - p[1]) / p[0])
    return -up, 1000 * abs(p[2]) / p[0], np.linalg.norm(vel) / 0.3048, tof


print("Against the published card: range, up, wind of 10 mph, ft/s (the card's)")
for yd, up, wd, fps in CARD:
    u, w, v, _ = fly(yd * 0.9144, wind=4.4704)
    assert abs(u - up) < 0.15 and abs(w - wd) < 0.15 and abs(v - fps) < 0.03 * fps
    print(f"  {yd} yd: {u:.2f} ({up}), {w:.2f} ({wd}), {v:.0f} ({fps})")

base, _, _, tof = fly(800)
print(f"\n6.5 Creedmoor at 800 m, mil (time of flight {tof:.2f} s)")
print(f"  pressure off by 1 hPa            {abs(fly(800, hpa=1012.25)[0] - base):.3f}")
print(f"  pressure off by 3 hPa            {abs(fly(800, hpa=1010.25)[0] - base):.3f}")
print(f"  sea level's for 300 m up, 35 hPa {abs(fly(800, hpa=978.25)[0] - base):.3f}")
print(f"  temperature off by 5 C           {abs(fly(800, temp_c=20)[0] - base):.3f}")
print(f"  temperature off by 10 C          {abs(fly(800, temp_c=25)[0] - base):.3f}")
lat = np.radians(36.85)
print(f"  latitude not given (0 for 36.85) {1000 * OMEGA * np.sin(lat) * tof:.3f} across, firing north")
print(f"  latitude off by 1 degree         {1000 * OMEGA * np.cos(lat) * tof * np.radians(1):.4f}")

s = CEP / np.sqrt(2 * np.log(2))
d = s * np.sqrt(2)
slope65 = (fly(805)[0] - fly(795)[0]) / 10
near, far = [(b[1] - a[1]) / ((b[0] - a[0]) * 0.9144) for a, b in ((RIM[0], RIM[1]), (RIM[2], RIM[3]))]
print(f"\nTwo places marked apart, each {CEP} m CEP and its own error: distance off by {d:.1f} m (1 sigma), {1.96 * d:.1f} m (95%)")
print(f"  as a range at 800 m, 6.5 Creedmoor: {slope65 * d:.2f} mil, {slope65 * 1.96 * d:.2f} (95%)")
print(f"  as a range at 100 m, .22 LR:        {near * d:.2f} mil, {near * 1.96 * d:.2f} (95%)")
print(f"  as a range at 200 m, .22 LR:        {far * d:.2f} mil, {far * 1.96 * d:.2f} (95%)")
for r in (50, 100, 200, 400, 800):
    print(f"  bearing between them at {r:>3} m: off by {np.degrees(d / r):.1f} degrees (1 sigma), {np.degrees(1.96 * d / r):.1f} (95%)")
print(f"\nWalking at 1.4 m/s, course from a speed good to 0.05 m/s (the datasheet's, at 30 m/s): "
      f"{np.degrees(0.05 / 1.4):.0f} degrees a reading")
print(f"The receiver's memory on 0.22 F from 2.8 V to 1.65 V at 45 uA: {0.22 * (2.8 - 1.65) / 45e-6 / 3600:.1f} hours")
print(f"The receiver tracking, 36 mA at 3.3 V: {0.036 * 3.3:.2f} W; finding, 50 mA: {0.050 * 3.3:.2f} W")

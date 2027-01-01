#!/usr/bin/env python3
"""W63: predict every station's loss of BSS 1 and of BSS 2 in WLAN-11e_study from geometry alone,
once with flat metres (ours) and once with the reference's placement of the metre subnet on the
earth (finding K84: latitude = corner - y/R, longitude = corner + x/(R cos(own latitude)), the
distance the chord between geocentric points on a sphere of 6378137 m). `WLAN Network`'s position
and spans, in degrees, are read from WLAN-11e_study.nt.m. A beacon under -95 dBm (free space, 0.003
W, c = 3e8, the channel's centre) is missed; four in a row take the reliability under 0.5
(wlan_support.ex.c:1099-1172), and the -1 is written at the end of the fourth."""
import math
R = 6378137.0
LON, LAT, XSPAN, YSPAN = -53.21227373068434, 24.87070640176599, 0.679249448123602, 0.4961147902869619
LON0, LAT0 = LON - XSPAN / 2, LAT + YSPAN / 2
def geo(x, y):
    lat = math.radians(LAT0) - y / R
    lon = math.radians(LON0) + x / (R * math.cos(lat))
    return (R * math.cos(lat) * math.cos(lon), R * math.cos(lat) * math.sin(lon), R * math.sin(lat))
def dth(f): return 3e8 / f / (4 * math.pi) * math.sqrt(0.003 / (10 ** (-9.5) * 1e-3))
ST = {"Voice-1": (29722.000000000004, 20606.0), "Voice-2": (29920.0, 20701.0), "Video-1": (29908.0, 20346.0),
      "Video-2": (29672.000000000004, 20775.0), "Background-1": (30055.0, 20369.0), "Best Effort-1": (30151.0, 20527.0),
      "Best Effort-2": (30094.0, 20915.0), "Background-2": (29845.999999999996, 20482.0)}
V = 1600 / 120
LEGS = [("BSS 1", (30000.0, 21000.0), 2.437e9, 180.0, 0.0, 0.00065118), ("BSS 2", (31600.0, 21000.0), 2.462e9, 420.0, 1600.0, 0.00081115)]
for bss, ap, f, t0, x_off, off in LEGS:
    d0 = dth(f)
    for n, (x0, y0) in ST.items():
        pos = lambda t: (x0 + x_off + V * (t - t0), y0)
        def loss(dist):
            k = int((t0 + 20) / 0.02)
            while dist(pos(k * 0.02)) <= d0: k += 1
            return (k + 3) * 0.02 + off
        g = loss(lambda p: math.dist(geo(*p), geo(*ap)))
        fl = loss(lambda p: math.hypot(p[0] - ap[0], p[1] - ap[1]))
        print(f"{bss} {n:14s} earth {g:.5f}  flat {fl:.5f}  flat-earth {fl - g:+.3f}")

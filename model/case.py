"""Build the one-piece JC3248W535 desk case, back flat on the print bed.

All dimensions are in mm. Viewed from the front, the midpoint of the four
mounting posts is (0, 0). +X is right, +Y is up and +Z points at the viewer.
The board is tilted about X. The rear wall stays vertical in desk space.
"""

import argparse
import math
from pathlib import Path

import numpy as np
from manifold3d import CrossSection, Error, JoinType, Manifold

OUTPUT = Path(__file__).with_name("jc3248w535-case.stl")

# Enclosure and stand. TILT is in degrees from vertical.
SHELL_W, SHELL_H, SHELL_R = 95.0, 63.0, 3.1
WALL = 2.0
BED_CHAMFER = 0.4
TILT = 18.0
TOP_DEPTH = 9.5
LIFT = 8.5
FRONT_FOOT = 6.0

# Board mounting points. The screw passes through a recessed M2 seat.
BOSS_DX, BOSS_DY = 84.5, 52.5
BOSS_SOCKET_D, BOSS_SOCKET_H = 5.8, 5.0
BOSS_OUTER_D = 8.0
SCREW_HOLE_D, SCREW_WALL_T, SCREW_CSK_D = 2.3, 2.6, 5.2

# Board coordinates measured against the JC3248W535 cover.
USBC_X, USBC_Y = -34.55, 5.50
USBC_W, USBC_H, USBC_R = 8.0, 14.5, 2.2
USBC_CHAMFER, USBC_WALL, USBC_CLEAR = 0.4, 1.2, 7.0
TF_X0, TF_X1, TF_NOTCH_D = -0.7, 17.7, 2.5
KEY_X, KEY_Y = 34.55, -17.90  # Shared BOOT / RST slot
KEY_W, KEY_H, KEY_R = 6.5, 3.0, 0.75
SPEAK_X, SPEAK_Y = -21.8, -23.9  # Lead exit in the inner cover

# Oval speaker. The cable exits at the bottom. Clearance is per side.
SPK_L, SPK_W, SPK_T = 15.0, 10.0, 3.5
SPK_CLEAR = 0.2
SPK_X = -14.0
SPK_RECESS = 0.8
SPK_RING_H, SPK_RING_T = 3.2, 1.5
SPK_HOLE_D, SPK_HOLE_PITCH = 1.3, 2.2

# Three oval pads on the bottom of the stand.
PAD_W, PAD_L = 9.8, 23.8
PAD_CLEAR, PAD_DEPTH = 0.2, 1.0
PAD_XS = (-30.0, 0.0, 30.0)


def rounded_rect(w, h, r, seg=48):
    r = min(r, w / 2 - 0.01, h / 2 - 0.01)
    pts = []
    for cx, cy, a0, a1 in (
        (w / 2 - r, h / 2 - r, 0, math.pi / 2),
        (-w / 2 + r, h / 2 - r, math.pi / 2, math.pi),
        (-w / 2 + r, -h / 2 + r, math.pi, 3 * math.pi / 2),
        (w / 2 - r, -h / 2 + r, 3 * math.pi / 2, 2 * math.pi),
    ):
        for i in range(seg // 4 + 1):
            a = a0 + (a1 - a0) * i / (seg // 4)
            pts.append([cx + r * math.cos(a), cy + r * math.sin(a)])
    return CrossSection([pts])


def slab(cs, z0, z1):
    return Manifold.extrude(cs, z1 - z0).translate([0, 0, z0])


def box(cx, cy, cz, w, h, d):
    return Manifold.cube([w, h, d], center=True).translate([cx, cy, cz])


def cyl(cx, cy, z0, z1, d, seg=48):
    return Manifold.cylinder(z1 - z0, d / 2, d / 2, seg).translate([cx, cy, z0])


def cone(cx, cy, z0, z1, d0, d1, seg=48):
    return Manifold.cylinder(z1 - z0, d0 / 2, d1 / 2, seg).translate([cx, cy, z0])


def boss_xy():
    for sx in (-1, 1):
        for sy in (-1, 1):
            yield sx * BOSS_DX / 2, sy * BOSS_DY / 2


def to_desk(y, z):
    """Rotate a board point into desk space."""
    t = math.radians(TILT)
    return y * math.cos(t) + z * math.sin(t), -y * math.sin(t) + z * math.cos(t)


def local_z_back(y):
    """Depth of the rear wall along the board normal at y."""
    return -TOP_DEPTH + (y - SHELL_H / 2) * math.tan(math.radians(TILT))


def rear_chamfer(outer, back_z):
    """Loft an inset first layer to the outer profile above the bed."""
    if not BED_CHAMFER:
        return outer
    z = back_z + BED_CHAMFER
    upper = outer.trim_by_plane([0, 0, 1], z)
    rim = outer.slice(z).simplify(1e-6)
    foot = rim.offset(-BED_CHAMFER, JoinType.Miter)
    points = [
        [x, y, height] for cs, height in ((rim, z), (foot, back_z)) for x, y in cs.to_polygons()[0]
    ]
    return upper + Manifold.hull_points(points)


def usb_cut(back_z):
    """Loft the expanded USB-C opening into the inclined channel."""
    section = rounded_rect(USBC_W, USBC_H, USBC_R).translate([USBC_X, USBC_Y])
    tunnel = slab(section, -45.0, -1.0).rotate([-TILT, 0, 0])
    if not USBC_CHAMFER:
        return tunnel

    # Account for the lateral drift of the cut to keep the overhang at most 45 degrees.
    slope = abs(math.tan(math.radians(TILT)))
    if slope >= 1 or not 0 < USBC_CHAMFER < WALL * (1 - slope):
        raise ValueError("USB-C chamfer cannot fit within the rear wall at this tilt")
    end_z = back_z + USBC_CHAMFER / (1 - slope)
    rim = tunnel.slice(back_z).simplify(1e-6).offset(USBC_CHAMFER, JoinType.Miter)
    throat = tunnel.slice(end_z).simplify(1e-6)
    points = [
        [x, y, z] for z, cs in ((back_z, rim), (end_z, throat)) for x, y in cs.to_polygons()[0]
    ]
    return tunnel + Manifold.hull_points(points)


def cavity_profile():
    """Mirror one round boss and filled outer corner across both axes."""
    in_w, in_h = SHELL_W - 2 * WALL, SHELL_H - 2 * WALL
    cav = rounded_rect(in_w, in_h, 1.5)

    bx, by = BOSS_DX / 2, BOSS_DY / 2
    r = BOSS_OUTER_D / 2
    xw = in_w / 2 + 1.0
    yw = in_h / 2 + 1.0

    c_tr = CrossSection.circle(r, 64).translate([bx, by])
    corner_tr = CrossSection([[[bx, by], [xw, by], [xw, yw], [bx, yw]]])
    boss_tr = c_tr + corner_tr

    for sx in (1, -1):
        for sy in (1, -1):
            b = boss_tr
            if sx < 0:
                b = b.mirror([1, 0])
            if sy < 0:
                b = b.mirror([0, 1])
            cav -= b
    return cav


def build_case():
    """Return the case in desk space and the height of the board origin."""
    y_scr_bot, z_scr_bot = to_desk(-SHELL_H / 2, 0.0)
    y_scr_top, z_scr_top = to_desk(SHELL_H / 2, 0.0)
    _, back_z = to_desk(SHELL_H / 2, -TOP_DEPTH)
    floor_y = y_scr_bot - LIFT
    z_front_foot = z_scr_bot + FRONT_FOOT

    # Intersect the side wedge with the rounded footprint and screen outline.
    profile_pts = [
        [back_z, floor_y],
        [z_front_foot, floor_y],
        [z_front_foot, floor_y + 2.5],
        [z_scr_bot, y_scr_bot],
        [z_scr_top, y_scr_top],
        [back_z, y_scr_top],
    ]
    wedge_raw = (
        Manifold.extrude(CrossSection([profile_pts]), SHELL_W)
        .translate([0, 0, -SHELL_W / 2])
        .rotate([0, -90, 0])
    )
    # Place the 45-degree tangency just above the bevel to avoid a thin lip.
    arc_start = back_z + BED_CHAMFER - SHELL_R * (1 - math.sqrt(0.5)) if BED_CHAMFER else back_z
    horiz_env = (
        slab(rounded_rect(SHELL_W, z_front_foot - arc_start, SHELL_R), -200, 200)
        .rotate([90, 0, 0])
        .translate([0, 0, (z_front_foot + arc_start) / 2])
    )
    scr_env = slab(
        rounded_rect(SHELL_W, SHELL_H + 40.0, SHELL_R).translate([0, -20.0]), -80, 30
    ).rotate([-TILT, 0, 0])
    outer_env = rear_chamfer(wedge_raw ^ horiz_env ^ scr_env, back_z)

    # Clip the inclined cavity at the inside of the flat rear wall.
    cav_2d = cavity_profile()
    cav_local = slab(cav_2d, -60.0, 2.0).rotate([-TILT, 0, 0])

    in_back_z = back_z + WALL
    in_bot_y = floor_y + 4.0
    cav_clip = box(
        0,
        (in_bot_y + y_scr_top + 10.0) / 2,
        in_back_z + 50.0,
        SHELL_W + 4.0,
        (y_scr_top + 10.0) - in_bot_y,
        100.0,
    )
    body = outer_env - (cav_local ^ cav_clip)

    # Cut the sockets, M2 through holes and screwdriver recesses.
    z_seat = -BOSS_SOCKET_H
    z_csk_top = z_seat - SCREW_WALL_T
    csk_h = (SCREW_CSK_D - SCREW_HOLE_D) / 2
    z_csk_bot = z_csk_top - csk_h
    boss_cuts = Manifold()
    for x, y in boss_xy():
        boss_cuts += (
            cyl(x, y, z_seat, 2.0, BOSS_SOCKET_D, 48)
            + cyl(x, y, z_csk_top - 0.5, z_seat + 0.5, SCREW_HOLE_D, 36)
            + cone(x, y, z_csk_bot - 0.01, z_csk_top + 0.01, SCREW_CSK_D, SCREW_HOLE_D, 40)
            + cyl(x, y, -45.0, z_csk_bot + 0.01, SCREW_CSK_D, 40)
        )
    body -= boss_cuts.rotate([-TILT, 0, 0])

    # Join the USB-C guide to the back before cutting the tunnel.
    usb_outer_2d = rounded_rect(
        USBC_W + 2 * USBC_WALL, USBC_H + 2 * USBC_WALL, USBC_R + USBC_WALL
    ).translate([USBC_X, USBC_Y])
    usb_duct = slab(usb_outer_2d, -45.0, -USBC_CLEAR).rotate([-TILT, 0, 0]) ^ outer_env
    body += usb_duct
    body -= usb_cut(back_z)

    # Leave space for the microSD card at the top.
    tf_cut = box(
        (TF_X0 + TF_X1) / 2,
        SHELL_H / 2 - WALL / 2,
        -TF_NOTCH_D / 2 + 0.5,
        TF_X1 - TF_X0,
        WALL + 2.5,
        TF_NOTCH_D + 1.0,
    )
    body -= tf_cut.rotate([-TILT, 0, 0])

    # Cut the shared button slot normal to the board.
    key_slot = rounded_rect(KEY_W, KEY_H, KEY_R, seg=52).translate([KEY_X, KEY_Y])
    body -= slab(key_slot, local_z_back(KEY_Y) - 3.0, 0.0).rotate([-TILT, 0, 0])

    # Align the lower end of the speaker with the cable exit.
    spk_cy = to_desk(SPEAK_Y, -2.0)[0] + SPK_L / 2
    z_in = back_z + WALL
    pw, pl = SPK_W + 2 * SPK_CLEAR, SPK_L + 2 * SPK_CLEAR
    pocket = rounded_rect(pw, pl, pw / 2).translate([SPK_X, spk_cy])
    ring_out = rounded_rect(
        pw + 2 * SPK_RING_T, pl + 2 * SPK_RING_T, pw / 2 + SPK_RING_T
    ).translate([SPK_X, spk_cy])
    body += slab(ring_out, z_in - 0.01, z_in + SPK_RING_H) - slab(
        pocket, z_in - 0.1, z_in + SPK_RING_H + 1.0
    )
    body -= slab(pocket, z_in - SPK_RECESS, z_in + 0.01)
    zone = rounded_rect(pw - 2.0, pl - 2.0, (pw - 2.0) / 2).offset(-SPK_HOLE_D / 2, JoinType.Round)
    n = int(pl / SPK_HOLE_PITCH) + 2
    for i in range(-n, n + 1):
        for j in range(-n, n + 1):
            hx = j * SPK_HOLE_PITCH + (SPK_HOLE_PITCH / 2 if i % 2 else 0.0)
            hy = i * SPK_HOLE_PITCH * 0.866
            if not (zone ^ CrossSection.circle(0.02, 6).translate([hx, hy])).is_empty():
                body -= cyl(SPK_X + hx, spk_cy + hy, back_z - 1.0, z_in + 0.5, SPK_HOLE_D, 24)

    # Recess the rubber feet into the bottom face.
    zc_pad = (back_z + z_front_foot) / 2
    pad_cs = rounded_rect(PAD_W + 2 * PAD_CLEAR, PAD_L + 2 * PAD_CLEAR, (PAD_W + 2 * PAD_CLEAR) / 2)
    for px in PAD_XS:
        pad = (
            Manifold.extrude(pad_cs, PAD_DEPTH + 1.0)
            .rotate([90, 0, 0])
            .translate([px, floor_y + PAD_DEPTH, zc_pad])
        )
        body -= pad

    body = body.translate([0, -floor_y, 0])
    return body, -floor_y


def on_bed(m):
    """Center the part in XY and place the back at Z=0."""
    b = m.bounding_box()
    return m.translate([-(b[0] + b[3]) / 2, -(b[1] + b[4]) / 2, -b[2]])


def verify_geometry(m, y_shift, bed_m):
    """Check the closed solid and fit against simplified hardware envelopes."""
    if m.status() != Error.NoError or m.is_empty() or len(m.decompose()) != 1:
        raise ValueError("Expected a single connected, nonempty manifold")
    b = m.bounding_box()
    size = [round(hi - lo, 2) for lo, hi in zip(b[:3], b[3:])]
    print(f"Case {size} mm, volume {m.volume() / 1000:.2f} cm³")
    # Keep the hardware in board coordinates when checking clearances.
    local = m.translate([0, -y_shift, 0]).rotate([TILT, 0, 0])
    mod = slab(rounded_rect(94.5, 62.0, 3.1), 0.0, 9.3)
    for x, y in boss_xy():
        mod += cyl(x, y, -4.8, 0.1, 5.5, 24)
    plate = box(0, 0, -1.0, 79.6, 54.8, 2.0)
    for x, y in boss_xy():
        plate -= cyl(x, y, -3.0, 1.0, BOSS_OUTER_D + 0.4, 32)
    if (local ^ mod).volume() >= 0.01 or (local ^ plate).volume() >= 0.01:
        raise ValueError("The board or inner cover intersects the case")
    for x, y in boss_xy():
        if not (cyl(x, y, -45, 0, 2.0) ^ local).is_empty():
            raise ValueError(f"M2 clearance blocked at {(x, y)}")

    # The slot must accommodate a 2 mm probe at both button locations.
    for x in (KEY_X - 1.75, KEY_X + 1.75):
        if not (cyl(x, KEY_Y, -45, 0, 2.0) ^ local).is_empty():
            raise ValueError(f"BOOT / RST access blocked at X={x}")
    angle = math.radians(TILT)
    usb = rounded_rect(USBC_W, USBC_H, USBC_R).translate([USBC_X, USBC_Y])
    if not (slab(usb.offset(-0.001), -45, 0) ^ local).is_empty():
        raise ValueError("USB-C tunnel is obstructed")
    # Project the angled channel into slices of the vertical rear wall.
    depth = USBC_CHAMFER / (1 - abs(math.tan(angle)))
    for dz, extra in (
        (0, USBC_CHAMFER),
        (depth / 2, USBC_CHAMFER / 2),
        (depth, 0),
        ((WALL + depth) / 2, 0),
    ):
        z = b[2] + dz
        expected = usb.scale([1, 1 / math.cos(angle)]).translate([0, y_shift + z * math.tan(angle)])
        expected = expected.offset(extra, JoinType.Miter)
        opening = expected.offset(0.8) - m.slice(z)
        if (opening - expected).area() + (expected - opening).area() >= 1e-4:
            raise ValueError(f"Unexpected USB-C profile at depth {dz:g} mm")

    # Allow 0.3 mm of extra speaker thickness.
    lead_y, lead_z = to_desk(SPEAK_Y, -2.0)
    seat_z = b[2] + WALL - SPK_RECESS
    driver = rounded_rect(SPK_W, SPK_L, SPK_W / 2).translate([SPK_X, lead_y + SPK_L / 2 + y_shift])
    if not (slab(driver, seat_z + 0.001, seat_z + SPK_T + 0.3) ^ m).is_empty():
        raise ValueError("Speaker pocket is obstructed")
    span = math.hypot(SPK_X - SPEAK_X, seat_z + SPK_T - lead_z)
    print(f"Straight-line speaker lead distance {span:.1f} mm")
    foot = bed_m.slice(0)
    rim = bed_m.slice(BED_CHAMFER)
    delta = np.subtract(rim.bounds(), foot.bounds())
    if not np.allclose(delta, np.array([-1, -1, 1, 1]) * BED_CHAMFER, atol=1e-5):
        raise ValueError("Unexpected first-layer chamfer")
    print(f"Bed contact {foot.area():.0f} mm², rear openings {foot.num_contour() - 1}")


def write_stl(m, path):
    mesh = m.to_mesh()
    v = np.asarray(mesh.vert_properties)[:, :3]
    f = np.asarray(mesh.tri_verts)
    with open(path, "wb") as fp:
        fp.write(b"JC3248W535 desk case | millimeters".ljust(80, b" "))
        fp.write(len(f).to_bytes(4, "little"))
        tri = v[f]
        n = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
        n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-12
        rec = np.zeros(len(f), dtype=[("n", "<f4", 3), ("v", "<f4", (3, 3)), ("a", "<u2")])
        rec["n"] = n
        rec["v"] = tri
        rec.tofile(fp)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--output", "-o", type=Path, default=OUTPUT, help="STL output path")
    mode.add_argument("--check", action="store_true", help="check geometry without writing an STL")
    args = parser.parse_args()
    if not args.check and args.output.suffix.lower() != ".stl":
        parser.error("choose a .stl output file")
    if not 0 < SPK_RECESS < WALL or SPK_HOLE_D >= SPK_HOLE_PITCH:
        parser.error("speaker recess or hole spacing leaves no wall")
    body, shift = build_case()
    bed = on_bed(body)
    verify_geometry(body, shift, bed)
    if not args.check:
        write_stl(bed, args.output)
        print(f"Wrote {args.output}")


if __name__ == "__main__":
    main()

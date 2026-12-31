"""
Iron Man 10-DOF SG90S Robot (220 mm) - Phase 2 Sculpted Mark 85 CadQuery Generator
- Multi-section lofted & beveled Mark 85 armor (Helmet, V-brow Gold Faceplate,
  V-tapered Chest + Layered Pecs, 3-tier Abs, Curved Pauldrons, Gold Biceps,
  Tapered Gauntlets + Repulsor Palms, Gold Thighs, Angled Knees, Tapered Shins, Faceted Boots)
- Preserves ALL Phase 1 engineering redlines:
  220 mm height | < 380 g total mass | 0.000 mm^3 interference |
  10x SG90S native PWM | MR63ZZ dual-support clevises | Rear V0.1 PCB + Low-CG 2S LiPo + 4x Magnet Cover
"""
import os
import math
import cadquery as cq

OUT_DIR = r"D:\codex\ironman-sg90s-robot\cad\v2_exports"
os.makedirs(OUT_DIR, exist_ok=True)

Z_ANKLE = 22.0
Z_HIP = 96.0
Z_SHOULDER = 164.0
Z_NECK = 178.0
X_HIP = 22.0
X_SHOULDER = 48.0
M3_CLEAR = 3.2
BEARING_OD = 6.2
BEARING_H = 2.6
SG_W = 12.4
SG_L = 23.0

def loft_rects(sections, fillet_r=3.0):
    """Build a smooth multi-section lofted solid from [(z, cx, cy, w, d), ...]."""
    wp = cq.Workplane("XY")
    for idx, (z, cx, cy, w, d) in enumerate(sections):
        if idx == 0:
            wp = wp.workplane(offset=z).center(cx, cy).rect(w, d)
        else:
            prev_z, prev_cx, prev_cy = sections[idx - 1][0], sections[idx - 1][1], sections[idx - 1][2]
            wp = wp.workplane(offset=z - prev_z).center(cx - prev_cx, cy - prev_cy).rect(w, d)
    sol = wp.loft(ruled=True)
    if fillet_r > 0:
        try:
            sol = sol.edges("|Z").fillet(fillet_r)
        except Exception:
            pass
    return sol

# 1. Sculpted Multi-Faceted Armored Boot + Ankle Dual-Support U-Clevis (0 .. 32 mm)
def make_foot(side=1):
    sole = (
        cq.Workplane("XY")
        .rect(44.0, 66.0).extrude(5.5)
        .edges("|Z").fillet(6.0)
        .edges(">Z").chamfer(1.2)
    )
    # Tapered armored toe-cap loft (5.5 -> 16 mm)
    toe = loft_rects([
        (5.5, 0.0, 8.0, 40.0, 44.0),
        (11.5, 0.0, 11.0, 34.0, 36.0),
        (16.0, 0.0, 7.0, 26.0, 24.0),
    ], fillet_r=0)
    # Heel armor wedge
    heel = loft_rects([
        (5.5, 0.0, -21.0, 34.0, 18.0),
        (15.0, 0.0, -20.0, 28.0, 14.0),
    ], fillet_r=0)
    # Dual-support U-clevis (gunmetal-style structural ears)
    front_ear = (
        cq.Workplane("XY").workplane(offset=5.5)
        .center(0, 14.5).rect(18.0, 4.2).extrude(23.5)
        .edges("|Y").fillet(4.0)
    )
    rear_ear = (
        cq.Workplane("XY").workplane(offset=5.5)
        .center(0, -14.5).rect(18.0, 4.2).extrude(23.5)
        .edges("|Y").fillet(4.0)
    )
    sole_cut = (
        cq.Workplane("XY").workplane(offset=2.2)
        .rect(32.0, 50.0).extrude(4.0)
        .edges("|Z").fillet(3.0)
    )
    pivot_hole = (
        cq.Workplane("XZ").workplane(offset=-22.0)
        .center(0, Z_ANKLE).circle(M3_CLEAR / 2.0).extrude(44.0)
    )
    bearing_pocket = (
        cq.Workplane("XZ").workplane(offset=-17.0)
        .center(0, Z_ANKLE).circle(BEARING_OD / 2.0).extrude(BEARING_H)
    )
    foot = sole.union(toe).union(heel).union(front_ear).union(rear_ear).cut(sole_cut).cut(pivot_hole).cut(bearing_pocket)
    return foot.translate((side * X_HIP, 0, 0))

# 2. Sculpted Leg: Tapered Red Shin Greave + Angled Knee + Gold Thigh Plate
def make_leg_parts(side=1):
    # Inner gunmetal structural column (Z=20..98)
    core = (
        cq.Workplane("XY").workplane(offset=20.0)
        .rect(17.0, 18.0).extrude(78.0)
        .edges("|Z").fillet(3.0)
    )
    ankle_pocket = (
        cq.Workplane("XY").workplane(offset=Z_ANKLE - SG_W / 2.0)
        .rect(SG_W, SG_L).extrude(SG_W + 4.0)
    )
    cut_mid = (
        cq.Workplane("YZ").workplane(offset=-10.0)
        .center(0, 60.0).rect(10.0, 30.0).extrude(20.0)
    )
    hip_hole = (
        cq.Workplane("YZ").workplane(offset=-12.0)
        .center(0, Z_HIP).circle(M3_CLEAR / 2.0).extrude(24.0)
    )
    core = core.cut(ankle_pocket).cut(cut_mid).cut(hip_hole).translate((side * X_HIP, 0, 0))

    # Tapered Red Shin Greave + Angled Knee Guard (Z=26..66)
    shin = loft_rects([
        (26.0, 0.0, 0.0, 22.0, 23.0),
        (46.0, 0.0, 1.5, 26.0, 27.0),
        (58.0, 0.0, 3.0, 24.0, 25.0),
    ], fillet_r=0)
    knee = loft_rects([
        (52.0, 0.0, 12.0, 19.0, 7.0),
        (60.0, 0.0, 15.0, 17.0, 8.0),
        (67.0, 0.0, 12.0, 12.0, 5.0),
    ], fillet_r=0)
    shin_shell = shin.union(knee).cut(
        cq.Workplane("XY").workplane(offset=25.0).rect(17.5, 18.5).extrude(40.0)
    ).translate((side * X_HIP, 0, 0))

    # Gold Sculpted Thigh Armor (Z=64..92)
    thigh = loft_rects([
        (64.0, 0.0, 1.0, 23.0, 24.0),
        (78.0, 0.0, 2.0, 27.0, 28.0),
        (91.0, 0.0, 1.0, 24.0, 25.0),
    ], fillet_r=0).cut(
        cq.Workplane("XY").workplane(offset=63.0).rect(17.5, 18.5).extrude(30.0)
    ).translate((side * X_HIP, 0, 0))

    return core, shin_shell, thigh

# 3. Sculpted Mark 85 Torso + V-Tapered Chest + Layered Pecs + Rear V0.1 PCB/2S Bay
def make_torso_parts():
    # Pelvis V-codpiece (Z=88..114)
    pelvis = loft_rects([
        (88.0, 0.0, 1.0, 28.0, 28.0),
        (98.0, 0.0, 1.5, 58.0, 34.0),
        (114.0, 0.0, 0.0, 62.0, 36.0),
    ], fillet_r=0)
    for s in (-1, 1):
        pelvis = pelvis.cut(
            cq.Workplane("XY").workplane(offset=86.0)
            .center(s * X_HIP, 0).rect(22.5, 38.0).extrude(20.0)
        )
    pelvis = pelvis.cut(
        cq.Workplane("YZ").workplane(offset=-35.0)
        .center(0, Z_HIP).circle(M3_CLEAR / 2.0).extrude(70.0)
    )

    # V-Tapered Mark 85 Torso Shell (waist 56x36 -> chest 80x44 -> collar 66x36)
    chest = loft_rects([
        (114.0, 0.0, 0.0, 58.0, 36.0),
        (134.0, 0.0, 2.0, 68.0, 41.0),
        (156.0, 0.0, 3.5, 80.0, 45.0),
        (174.0, 0.0, 1.0, 68.0, 38.0),
        (178.0, 0.0, 0.0, 52.0, 32.0),
    ], fillet_r=0)

    # Sculpted Pec Armor Plates (Left & Right angled forward chevrons)
    pec_l = loft_rects([
        (140.0, -18.0, 19.0, 24.0, 8.0),
        (154.0, -19.0, 23.0, 28.0, 10.0),
        (168.0, -16.0, 18.0, 22.0, 6.0),
    ], fillet_r=0)
    pec_r = loft_rects([
        (140.0, 18.0, 19.0, 24.0, 8.0),
        (154.0, 19.0, 23.0, 28.0, 10.0),
        (168.0, 16.0, 18.0, 22.0, 6.0),
    ], fillet_r=0)

    # Shoulder dual-support bridge
    sh_ears = (
        cq.Workplane("XY").workplane(offset=156.0)
        .rect(84.0, 18.0).extrude(16.0)
        .edges("|Z").fillet(3.0)
    )

    # Hollow front cavity + Rear V0.1 PCB/2S LiPo bay + Type-C + Arc Reactor + Neck SG90S
    rear_bay = (
        cq.Workplane("XY").workplane(offset=116.0)
        .center(0, -14.0).rect(56.0, 18.0).extrude(58.0)
    )
    front_cav = (
        cq.Workplane("XY").workplane(offset=118.0)
        .center(0, 6.0).rect(46.0, 18.0).extrude(40.0)
        .edges("|Z").fillet(4.0)
    )
    typec_cut = (
        cq.Workplane("YZ").workplane(offset=24.0)
        .center(-14.0, 158.0).rect(12.0, 7.0).extrude(20.0)
    )
    reactor_cut = (
        cq.Workplane("XZ").workplane(offset=-26.0)
        .center(0, 152.0).circle(9.5).extrude(12.0)
    )
    neck_pocket = (
        cq.Workplane("XY").workplane(offset=160.0)
        .center(0, 4.0).rect(SG_W, SG_L).extrude(20.0)
    )
    sh_axis = (
        cq.Workplane("YZ").workplane(offset=-46.0)
        .center(0, Z_SHOULDER).circle(M3_CLEAR / 2.0).extrude(92.0)
    )

    torso = (
        pelvis.union(chest).union(pec_l).union(pec_r).union(sh_ears)
        .cut(rear_bay).cut(front_cav).cut(typec_cut).cut(reactor_cut).cut(neck_pocket).cut(sh_axis)
    )
    for mx in (-30.0, 30.0):
        for mz in (122.0, 168.0):
            torso = torso.cut(
                cq.Workplane("XZ").workplane(offset=18.0)
                .center(mx, mz).circle(2.1).extrude(5.0)
            )

    # Gold 3-tier segmented abdominal ribs (front Y=+19..23)
    abs_gold = None
    for iz, (z0, w) in enumerate([(118.0, 32.0), (126.0, 36.0), (134.0, 40.0)]):
        rib = (
            cq.Workplane("XY").workplane(offset=z0)
            .center(0, 18.5 + iz * 0.8)
            .rect(w, 4.5).extrude(5.5)
            .edges("|Z").fillet(1.8)
            .edges(">Z or <Z").chamfer(0.8)
        )
        abs_gold = rib if abs_gold is None else abs_gold.union(rib)

    # Sculpted Rear Magnetic Cover (angled Mark 85 back-thruster silhouette)
    cover = loft_rects([
        (116.0, 0.0, -24.5, 58.0, 4.5),
        (146.0, 0.0, -26.5, 66.0, 5.5),
        (172.0, 0.0, -24.5, 54.0, 4.5),
    ], fillet_r=0)

    # Glowing Cyan Arc Reactor core + bezel (front chest Y=+24)
    reactor = (
        cq.Workplane("XZ").workplane(offset=-23.0)
        .center(0, 152.0).circle(8.8).extrude(2.5)
    )
    return torso, abs_gold, cover, reactor

# 4. Sculpted Curved Pauldron + Gold Bicep + Tapered Red Gauntlet + Repulsor Palm
def make_arm_parts(side=1):
    cx = side * (X_SHOULDER + 7.5)
    # Curved domed shoulder pauldron (Red)
    pauldron = loft_rects([
        (152.0, cx, 0.0, 22.0, 28.0),
        (164.0, cx - side * 1.5, 0.0, 24.0, 30.0),
        (174.0, cx - side * 5.0, 0.0, 18.0, 22.0),
    ], fillet_r=0)

    # Gold sculpted bicep cylinder/shell (Z=126..152)
    bicep = loft_rects([
        (126.0, cx + side * 1.0, 0.0, 16.0, 18.0),
        (140.0, cx + side * 1.5, 0.0, 19.0, 21.0),
        (152.0, cx + side * 1.0, 0.0, 17.0, 19.0),
    ], fillet_r=0).cut(
        cq.Workplane("XY").workplane(offset=130.0).center(cx + side * 1.0, 0).rect(11.0, 13.0).extrude(18.0)
    )

    # Tapered Red Forearm Gauntlet + Armored Hand (Z=72..126)
    forearm = loft_rects([
        (86.0, cx + side * 1.0, 3.0, 15.0, 17.0),
        (106.0, cx + side * 1.0, 2.5, 20.0, 22.0),
        (125.0, cx + side * 1.0, 1.0, 17.0, 19.0),
    ], fillet_r=0)
    palm = loft_rects([
        (72.0, cx + side * 1.0, 4.5, 11.0, 15.0),
        (86.0, cx + side * 1.0, 3.5, 14.0, 17.0),
    ], fillet_r=0)
    repulsor = (
        cq.Workplane("XY").workplane(offset=71.2)
        .center(cx + side * 1.0, 4.5).circle(4.2).extrude(1.5)
    )
    arm_red = pauldron.union(forearm).union(palm)
    return arm_red, bicep, repulsor

# 5. Sculpted Mark 85 Helmet + V-Brow Gold Faceplate + Glowing Cyan Eyes
def make_head_parts():
    # Multi-section aerodynamic helmet dome (Z=178..220)
    outer = loft_rects([
        (178.0, 0.0, -1.0, 30.0, 36.0),
        (190.0, 0.0, 0.0, 40.0, 46.0),
        (206.0, 0.0, -1.0, 42.0, 48.0),
        (216.0, 0.0, -2.0, 34.0, 40.0),
        (220.0, 0.0, -2.0, 22.0, 26.0),
    ], fillet_r=0)
    inner = loft_rects([
        (180.5, 0.0, -1.0, 24.0, 30.0),
        (194.0, 0.0, 0.0, 34.0, 38.0),
        (213.0, 0.0, -2.0, 28.0, 32.0),
    ], fillet_r=0)
    # Ear disc pods (Left & Right)
    ear_l = cq.Workplane("YZ").workplane(offset=-22.5).center(-1.0, 198.0).circle(6.5).extrude(4.0)
    ear_r = cq.Workplane("YZ").workplane(offset=18.5).center(-1.0, 198.0).circle(6.5).extrude(4.0)
    front_open = (
        cq.Workplane("XY").workplane(offset=181.0)
        .center(0, 20.0).rect(31.0, 14.0).extrude(31.0)
    )
    helmet = outer.union(ear_l).union(ear_r).cut(inner).cut(front_open)

    # Sculpted Gold Faceplate (angled cheekbones + tapered chin)
    faceplate = loft_rects([
        (181.5, 0.0, 20.0, 20.0, 3.5),
        (194.0, 0.0, 23.0, 30.0, 4.0),
        (206.0, 0.0, 22.5, 29.0, 3.8),
        (212.5, 0.0, 19.5, 24.0, 3.2),
    ], fillet_r=0)
    # Cut angled eye slits
    eye_l_cut = cq.Workplane("XZ").workplane(offset=-27.0).center(-7.2, 201.0).rect(8.5, 2.6).extrude(10.0)
    eye_r_cut = cq.Workplane("XZ").workplane(offset=-27.0).center(7.2, 201.0).rect(8.5, 2.6).extrude(10.0)
    faceplate = faceplate.cut(eye_l_cut).cut(eye_r_cut)

    # Glowing Cyan Eye Inserts
    eyes = (
        cq.Workplane("XZ").workplane(offset=-24.2).center(-7.2, 201.0).rect(8.0, 2.3).extrude(2.0)
        .union(cq.Workplane("XZ").workplane(offset=-24.2).center(7.2, 201.0).rect(8.0, 2.3).extrude(2.0))
    )
    return helmet, faceplate, eyes

# === Build All Sculpted Parts ===
foot_l = make_foot(-1)
foot_r = make_foot(1)
leg_core_l, shin_l, thigh_l = make_leg_parts(-1)
leg_core_r, shin_r, thigh_r = make_leg_parts(1)
torso, abs_gold, rear_cover, reactor = make_torso_parts()
arm_red_l, bicep_l, rep_l = make_arm_parts(-1)
arm_red_r, bicep_r, rep_r = make_arm_parts(1)
helmet, faceplate, eyes = make_head_parts()

# Electronics dummies
pcb_dum = cq.Workplane("XY").workplane(offset=148.0).center(0, -14.0).rect(54.0, 10.0).extrude(26.0)
batt_dum = cq.Workplane("XY").workplane(offset=117.0).center(0, -14.0).rect(52.0, 12.0).extrude(29.0)

parts_by_color = {
    "red": {
        "01_foot_L": foot_l,
        "02_foot_R": foot_r,
        "03_shin_L": shin_l,
        "04_shin_R": shin_r,
        "05_torso_red": torso,
        "06_rear_mag_cover": rear_cover,
        "07_arm_red_L": arm_red_l,
        "08_arm_red_R": arm_red_r,
        "09_helmet_red": helmet,
    },
    "gold": {
        "10_thigh_gold_L": thigh_l,
        "11_thigh_gold_R": thigh_r,
        "12_abs_gold": abs_gold,
        "13_bicep_gold_L": bicep_l,
        "14_bicep_gold_R": bicep_r,
        "15_faceplate_gold": faceplate,
    },
    "gunmetal": {
        "16_leg_core_L": leg_core_l,
        "17_leg_core_R": leg_core_r,
    },
    "glow": {
        "18_reactor_glow": reactor,
        "19_eyes_glow": eyes,
        "20_repulsor_L": rep_l,
        "21_repulsor_R": rep_r,
    },
}

EFF_DENSITY = 0.00046  # 1.24 g/cm^3 * 37% effective shell+15% gyroid infill
total_vol = 0.0
print("=== PHASE 2 SCULPTED MARK 85 VOLUME & MASS ===")
for grp, d in parts_by_color.items():
    for name, shp in d.items():
        v = shp.val().Volume()
        total_vol += v
        cq.exporters.export(shp, os.path.join(OUT_DIR, f"{name}.stl"))
        print(f"  [{grp:8s}] {name:20s}: {v:8.1f} mm^3 (~{v*EFF_DENSITY:4.1f} g)")

cq.exporters.export(pcb_dum, os.path.join(OUT_DIR, "_pcb.stl"))
cq.exporters.export(batt_dum, os.path.join(OUT_DIR, "_batt.stl"))

printed_g = total_vol * EFF_DENSITY
total_g = printed_g + 135.0 + 63.0
print(f"TOTAL Printed Mass: {printed_g:.1f} g | TOTAL Robot Mass: {total_g:.1f} g (Redline < 380 g)")

# Interference check
print("\n=== INTERFERENCE CHECK ===")
for n1, p1, n2, p2 in [
    ("torso", torso, "rear_cover", rear_cover),
    ("torso", torso, "arm_red_L", arm_red_l),
    ("torso", torso, "arm_red_R", arm_red_r),
    ("torso", torso, "helmet", helmet),
    ("helmet", helmet, "faceplate", faceplate),
]:
    iv = p1.intersect(p2).val().Volume()
    print(f"  {n1} x {n2}: {iv:.4f} mm^3")

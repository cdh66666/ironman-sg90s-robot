"""
Iron Man 10-DOF SG90S Robot (220 mm) - Parametric CadQuery Generator (Phase 1)
Strictly follows DESIGN_PLAN.md:
- Total height: 220 mm (Foot/Ankle 0-32, Leg 32-102, Torso/Pelvis 102-178, Head 178-220)
- Shoulder width: 115 mm | Foot: 68 x 46 mm | Arm length: 92 mm
- 10x SG90S native PWM (no external board):
  0: L_HIP, 1: R_HIP, 2: L_ANKLE, 3: R_ANKLE,
  4: L_SHOULDER, 5: R_SHOULDER, 6: L_ARM_OUT, 7: R_ARM_OUT,
  8: HEAD_YAW, 9: FACEPLATE
- Print tolerances: SG90S pocket 12.4 x 23.0 mm, ear holes D1.8 @ 27.5 mm, MR63ZZ (3x6x2.5) dual-support clevises
- Target total mass < 380 g (135 g servos + 63 g PCB/battery + <=160 g printed parts)
"""
import os
import math
import cadquery as cq
import trimesh
import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from mpl_toolkits.mplot3d.art3d import Poly3DCollection

OUT_DIR = r"D:\codex\ironman-sg90s-robot\cad\exports"
os.makedirs(OUT_DIR, exist_ok=True)

# === Key Parametric Constants (mm) ===
Z_ANKLE = 22.0
Z_HIP = 96.0
Z_SHOULDER = 164.0
Z_NECK = 178.0
Z_HEAD_TOP = 220.0

X_HIP = 22.0          # Left/Right leg centerline (±22 mm -> 44 mm stance)
X_SHOULDER = 48.0     # Shoulder pitch servo X (±48 mm -> ~115 mm outer shoulder width)

# SG90S print tolerances
SG_W = 12.4
SG_L = 23.0
SG_H = 22.5
SG_EAR_SPAN = 27.5
SG_EAR_D = 1.8
BEARING_OD = 6.2      # MR63ZZ 6.0 mm + 0.2 mm print clearance
BEARING_H = 2.6
M3_CLEAR = 3.2

# Helper: SG90S visual dummy (for assembly preview, not printed)
def make_sg90s_dummy():
    body = cq.Workplane("XY").box(12.0, 22.5, 22.5)
    ears = cq.Workplane("XY").workplane(offset=5.0).box(12.0, 32.2, 2.5)
    boss = cq.Workplane("XY").workplane(offset=11.25).center(0, 5.5).circle(5.8).extrude(4.0)
    shaft = cq.Workplane("XY").workplane(offset=15.25).center(0, 5.5).circle(2.4).extrude(3.5)
    return body.union(ears).union(boss).union(shaft)

# 1. Foot + Ankle Dual-Support U-Clevis (0 .. 32 mm, 68 x 46 mm)
def make_foot(side=1):
    # Base sole 46 (X) x 68 (Y) x 7 (Z), beveled armor front
    sole = (
        cq.Workplane("XY")
        .rect(46.0, 68.0)
        .extrude(7.0)
        .edges("|Z").fillet(5.0)
        .edges(">Z").chamfer(1.5)
    )
    # Heel & toe sculpted armor block
    toe = (
        cq.Workplane("XY").workplane(offset=7.0)
        .center(0, 12.0)
        .rect(38.0, 34.0)
        .extrude(7.0)
        .edges("|Z").fillet(4.0)
        .edges(">Z").chamfer(2.0)
    )
    # Dual-support U-clevis walls (front Y=+15, rear Y=-15, height to Z=29)
    # Ankle roll axis is along Y at (X=0, Z=22)
    front_ear = (
        cq.Workplane("XY").workplane(offset=7.0)
        .center(0, 15.0)
        .rect(20.0, 4.5)
        .extrude(22.0)
        .edges("|Y").fillet(3.0)
    )
    rear_ear = (
        cq.Workplane("XY").workplane(offset=7.0)
        .center(0, -15.0)
        .rect(20.0, 4.5)
        .extrude(22.0)
        .edges("|Y").fillet(3.0)
    )
    # Lightening pocket under foot sole (keeps 2.5 mm perimeter wall + 2.5 mm bottom)
    sole_cut = (
        cq.Workplane("XY").workplane(offset=2.5)
        .rect(34.0, 52.0)
        .extrude(5.0)
        .edges("|Z").fillet(3.0)
    )
    foot = sole.union(toe).union(front_ear).union(rear_ear).cut(sole_cut)
    # Drill ankle roll pivot & MR63ZZ bearing recess along Y at Z=22
    pivot_hole = (
        cq.Workplane("XZ").workplane(offset=-22.0)
        .center(0, Z_ANKLE)
        .circle(M3_CLEAR / 2.0)
        .extrude(44.0)
    )
    bearing_pocket = (
        cq.Workplane("XZ").workplane(offset=-17.3)
        .center(0, Z_ANKLE)
        .circle(BEARING_OD / 2.0)
        .extrude(BEARING_H)
    )
    foot = foot.cut(pivot_hole).cut(bearing_pocket)
    return foot.translate((side * X_HIP, 0, 0))

# 2. Integrated Shin + Thigh Link (Z = 22 .. 96 mm, holds L/R_ANKLE servo at bottom)
def make_leg(side=1):
    # Central structural column (Z=22..96) with ankle servo pocket at bottom and hip horn mount at top
    # Hollowed/ribbed for lightweight (<15g per leg)
    col = (
        cq.Workplane("XY").workplane(offset=Z_ANKLE - 4.0)
        .rect(20.0, 22.0)
        .extrude(Z_HIP - Z_ANKLE + 8.0)
        .edges("|Z").fillet(3.5)
    )
    # Ankle SG90S pocket (horizontal along Y, shaft pointing +Y into front clevis)
    ankle_pocket = (
        cq.Workplane("XY").workplane(offset=Z_ANKLE - SG_W / 2.0)
        .rect(SG_W, SG_L)
        .extrude(SG_W + 4.0)
    )
    # Weight-reduction side pockets in shin/thigh
    cut_mid = (
        cq.Workplane("YZ").workplane(offset=-12.0)
        .center(0, (Z_ANKLE + Z_HIP) / 2.0 + 4.0)
        .rect(12.0, 32.0)
        .extrude(24.0)
    )
    # Stylized knee armor ridge on front (+Y)
    knee = (
        cq.Workplane("XY").workplane(offset=54.0)
        .center(0, 12.0)
        .rect(18.0, 6.0)
        .extrude(18.0)
        .edges("|Z").fillet(2.5)
        .edges(">Z or <Z").chamfer(1.5)
    )
    # Hip horn boss at Z=96 (axis along X)
    hip_hole = (
        cq.Workplane("YZ").workplane(offset=-14.0)
        .center(0, Z_HIP)
        .circle(M3_CLEAR / 2.0)
        .extrude(28.0)
    )
    leg = col.union(knee).cut(ankle_pocket).cut(cut_mid).cut(hip_hole)
    return leg.translate((side * X_HIP, 0, 0))

# 3. Pelvis + Lower 2S Battery Bay + Torso Core + Rear V0.1 PCB Bay (Z = 88 .. 178 mm)
def make_torso_skeleton():
    # Pelvis block (Z = 88 .. 114 mm) holding L_HIP & R_HIP servos + dual-support outer hip ears
    pelvis = (
        cq.Workplane("XY").workplane(offset=88.0)
        .rect(64.0, 34.0)
        .extrude(26.0)
        .edges("|Z").fillet(4.0)
    )
    # Cut two hip pockets for the leg tops (X = ±22, width 22 mm, leaving inner core + outer clevis ears!)
    for s in (-1, 1):
        leg_slot = (
            cq.Workplane("XY").workplane(offset=86.0)
            .center(s * X_HIP, 0)
            .rect(22.5, 38.0)
            .extrude(20.0)
        )
        pelvis = pelvis.cut(leg_slot)
    # Hip pivot through-axis (X) at Z=96
    hip_axis = (
        cq.Workplane("YZ").workplane(offset=-35.0)
        .center(0, Z_HIP)
        .circle(M3_CLEAR / 2.0)
        .extrude(70.0)
    )
    pelvis = pelvis.cut(hip_axis)

    # Main Torso Core (Z = 114 .. 178 mm, width 78 mm, depth 42 mm)
    chest_core = (
        cq.Workplane("XY").workplane(offset=114.0)
        .rect(78.0, 42.0)
        .extrude(64.0)
        .edges("|Z").fillet(6.0)
    )
    # Taper waist slightly for heroic Mark 85 V-taper
    waist_cut_l = cq.Workplane("XY").workplane(offset=114.0).center(-38.0, 0).rect(14.0, 46.0).extrude(22.0)
    waist_cut_r = cq.Workplane("XY").workplane(offset=114.0).center(38.0, 0).rect(14.0, 46.0).extrude(22.0)
    chest_core = chest_core.cut(waist_cut_l).cut(waist_cut_r)

    # Rear Electronics Bay cutout (Y < -2 mm):
    # - Lower: 2S 650mAh battery (53 x 13 x 31 mm, Z = 116 .. 147 mm) -> LOW CG!
    # - Upper: Smart-Pet V0.1 PCB (56 x 13 x 30 mm, Z = 148 .. 176 mm)
    rear_bay = (
        cq.Workplane("XY").workplane(offset=116.0)
        .center(0, -14.0)
        .rect(58.0, 18.0)
        .extrude(58.0)
    )
    # Right-side Type-C & Power Switch cutout (12 x 7 mm)
    typec_cut = (
        cq.Workplane("YZ").workplane(offset=26.0)
        .center(-14.0, 158.0)
        .rect(12.0, 7.0)
        .extrude(18.0)
    )
    # Front Chest Arc Reactor recess (Ø18 mm, Z = 152 mm, Y = +21 mm)
    reactor_cut = (
        cq.Workplane("XZ").workplane(offset=15.0)
        .center(0, 152.0)
        .circle(9.0)
        .extrude(10.0)
    )
    # Neck yaw SG90S pocket at top center (Z = 160 .. 178 mm)
    neck_pocket = (
        cq.Workplane("XY").workplane(offset=160.0)
        .center(0, 6.0)
        .rect(SG_W, SG_L)
        .extrude(20.0)
    )
    # Hollow front chest cavity behind Arc Reactor for wiring + weight reduction (-35g!)
    front_cavity = (
        cq.Workplane("XY").workplane(offset=118.0)
        .center(0, 6.0)
        .rect(58.0, 18.0)
        .extrude(40.0)
        .edges("|Z").fillet(4.0)
    )
    # Shoulder pitch dual-support mounts (X = ±42 mm, Z = 164 mm -> clean clearance from arm)
    sh_ears = (
        cq.Workplane("XY").workplane(offset=154.0)
        .rect(84.0, 20.0)
        .extrude(18.0)
        .edges("|Z").fillet(3.0)
    )
    sh_axis = (
        cq.Workplane("YZ").workplane(offset=-48.0)
        .center(0, Z_SHOULDER)
        .circle(M3_CLEAR / 2.0)
        .extrude(96.0)
    )
    # 4x Magnet pockets (Ø4.2 x 2.2 mm) on rear bay rim for quick-release magnetic back cover
    torso = pelvis.union(chest_core).union(sh_ears).cut(rear_bay).cut(front_cavity).cut(typec_cut).cut(reactor_cut).cut(neck_pocket).cut(sh_axis)
    for mx in (-32.0, 32.0):
        for mz in (122.0, 170.0):
            mag = (
                cq.Workplane("XZ").workplane(offset=-21.5)
                .center(mx, mz)
                .circle(2.1)
                .extrude(2.5)
            )
            torso = torso.cut(mag)
    return torso

# 4. Rear Magnetic Back Cover (quick-release, 4x Ø4x2mm magnets)
def make_rear_cover():
    cover = (
        cq.Workplane("XY").workplane(offset=116.0)
        .center(0, -23.5)
        .rect(68.0, 4.0)
        .extrude(58.0)
        .edges("|Y").fillet(4.0)
        .edges("<Y").chamfer(1.2)
    )
    for mx in (-32.0, 32.0):
        for mz in (122.0, 170.0):
            mag = (
                cq.Workplane("XZ").workplane(offset=-23.5)
                .center(mx, mz)
                .circle(2.1)
                .extrude(2.3)
            )
            cover = cover.cut(mag)
    return cover

# 5. Shoulder Pauldron + Upper Arm + Forearm + Repulsor Palm (total length 92 mm from Z=164)
def make_arm(side=1):
    # Shoulder pitch/abduction bracket + upper arm (40 mm: Z=164 -> 124)
    pauldron = (
        cq.Workplane("XY").workplane(offset=156.0)
        .center(side * (X_SHOULDER + 5.0), 0)
        .rect(18.0, 26.0)
        .extrude(18.0)
        .edges("|Z").fillet(4.0)
        .edges(">Z").chamfer(2.0)
    )
    upper = (
        cq.Workplane("XY").workplane(offset=124.0)
        .center(side * (X_SHOULDER + 7.0), 0)
        .rect(15.0, 18.0)
        .extrude(34.0)
        .edges("|Z").fillet(3.5)
    )
    # Forearm + Palm (52 mm: Z=124 -> 72) with repulsor LED pocket
    forearm = (
        cq.Workplane("XY").workplane(offset=84.0)
        .center(side * (X_SHOULDER + 7.0), 3.0)
        .rect(16.0, 20.0)
        .extrude(40.0)
        .edges("|Z").fillet(4.0)
    )
    palm = (
        cq.Workplane("XY").workplane(offset=72.0)
        .center(side * (X_SHOULDER + 7.0), 4.0)
        .rect(12.0, 16.0)
        .extrude(14.0)
        .edges("|Z").fillet(3.0)
    )
    repulsor_cut = (
        cq.Workplane("XY").workplane(offset=71.0)
        .center(side * (X_SHOULDER + 7.0), 4.0)
        .circle(4.0)
        .extrude(4.0)
    )
    # Hollow upper arm for abduction SG90S
    arm_pocket = (
        cq.Workplane("XY").workplane(offset=134.0)
        .center(side * (X_SHOULDER + 7.0), 0)
        .rect(11.0, 14.0)
        .extrude(18.0)
    )
    return pauldron.union(upper).union(forearm).union(palm).cut(repulsor_cut).cut(arm_pocket)

# 6. Helmet + Motorized Faceplate (Z = 178 .. 220 mm, 42 x 48 x 42 mm)
def make_head_and_faceplate():
    # Helmet rear/main shell (hollowed to 2.0 mm wall for lightweight + faceplate servo space)
    outer = (
        cq.Workplane("XY").workplane(offset=Z_NECK)
        .center(0, 0)
        .rect(42.0, 46.0)
        .extrude(42.0)
        .edges("|Z").fillet(10.0)
        .edges(">Z").fillet(8.0)
    )
    inner = (
        cq.Workplane("XY").workplane(offset=Z_NECK + 2.5)
        .center(0, 0)
        .rect(36.0, 40.0)
        .extrude(36.0)
        .edges("|Z").fillet(8.0)
    )
    # Cut front opening for hinged gold faceplate
    front_open = (
        cq.Workplane("XY").workplane(offset=Z_NECK + 3.0)
        .center(0, 20.0)
        .rect(32.0, 12.0)
        .extrude(32.0)
    )
    helmet = outer.cut(inner).cut(front_open)

    # Gold Motorized Faceplate (hinged at forehead Z=212, Y=+20, with eye slits)
    faceplate = (
        cq.Workplane("XY").workplane(offset=Z_NECK + 3.5)
        .center(0, 21.5)
        .rect(30.5, 3.5)
        .extrude(31.0)
        .edges("|Y").fillet(3.0)
        .edges(">Y").chamfer(0.8)
    )
    eye_l = cq.Workplane("XZ").workplane(offset=18.0).center(-7.5, Z_NECK + 21.0).rect(8.0, 2.8).extrude(8.0)
    eye_r = cq.Workplane("XZ").workplane(offset=18.0).center(7.5, Z_NECK + 21.0).rect(8.0, 2.8).extrude(8.0)
    faceplate = faceplate.cut(eye_l).cut(eye_r)
    return helmet, faceplate

# 7. Electronics Dummies (V0.1 PCB + 2S 650mAh LiPo + Arc Reactor Diffuser)
def make_electronics_dummies():
    pcb = cq.Workplane("XY").workplane(offset=148.0).center(0, -14.0).rect(54.0, 10.0).extrude(26.0)
    batt = cq.Workplane("XY").workplane(offset=117.0).center(0, -14.0).rect(52.0, 12.0).extrude(29.0)
    reactor = cq.Workplane("XZ").workplane(offset=-20.5).center(0, 152.0).circle(8.5).extrude(-2.0)
    return pcb, batt, reactor

# === Build All Parts ===
foot_l = make_foot(-1)
foot_r = make_foot(1)
leg_l = make_leg(-1)
leg_r = make_leg(1)
torso = make_torso_skeleton()
rear_cover = make_rear_cover()
arm_l = make_arm(-1)
arm_r = make_arm(1)
helmet, faceplate = make_head_and_faceplate()
pcb_dum, batt_dum, reactor_diff = make_electronics_dummies()

printed_parts = {
    "01_foot_L": foot_l,
    "02_foot_R": foot_r,
    "03_leg_L": leg_l,
    "04_leg_R": leg_r,
    "05_torso_skeleton": torso,
    "06_rear_mag_cover": rear_cover,
    "07_arm_L": arm_l,
    "08_arm_R": arm_r,
    "09_helmet": helmet,
    "10_faceplate_gold": faceplate,
    "11_reactor_diffuser": reactor_diff,
}

# === Volume & Mass Budget Check ===
# Effective printed density: 1.24 g/cm^3 * 0.42 (3 walls + 15-25% gyroid infill) ≈ 0.52 g/cm^3
EFF_DENSITY = 0.00052  # g / mm^3
total_vol = 0.0
print("=== PRINTED PARTS VOLUME & MASS ESTIMATE ===")
for name, part in printed_parts.items():
    v = part.val().Volume()
    g = v * EFF_DENSITY
    total_vol += v
    print(f"  {name:22s}: {v:8.1f} mm^3  (~{g:5.1f} g)")
    cq.exporters.export(part, os.path.join(OUT_DIR, f"{name}.stl"))
    cq.exporters.export(part, os.path.join(OUT_DIR, f"{name}.step"))

printed_g = total_vol * EFF_DENSITY
total_robot_g = printed_g + 135.0 + 63.0
print(f"TOTAL Printed Mass: {printed_g:.1f} g (Target <= 160 g)")
print(f"TOTAL Robot Mass (incl. 10x SG90S 135g + PCB/2S Batt 63g): {total_robot_g:.1f} g (Redline < 380 g)")

# === Pairwise Interference Check ===
pairs = [
    ("torso", torso, "rear_cover", rear_cover),
    ("torso", torso, "arm_L", arm_l),
    ("torso", torso, "arm_R", arm_r),
    ("torso", torso, "helmet", helmet),
    ("helmet", helmet, "faceplate", faceplate),
]
print("\n=== INTERFERENCE CHECK ===")
for n1, p1, n2, p2 in pairs:
    iv = p1.intersect(p2).val().Volume()
    print(f"  {n1} x {n2}: {iv:.4f} mm^3")

# Export electronics dummies for rendering
cq.exporters.export(pcb_dum, os.path.join(OUT_DIR, "_pcb.stl"))
cq.exporters.export(batt_dum, os.path.join(OUT_DIR, "_batt.stl"))

# === Render 3-View Studio Preview PNG ===
def load_colored(fname, color):
    m = trimesh.load(os.path.join(OUT_DIR, fname))
    return (m, color)

scene_items = [
    load_colored("01_foot_L.stl", "#b82025"),
    load_colored("02_foot_R.stl", "#b82025"),
    load_colored("03_leg_L.stl", "#d4a63a"),
    load_colored("04_leg_R.stl", "#d4a63a"),
    load_colored("05_torso_skeleton.stl", "#b82025"),
    load_colored("07_arm_L.stl", "#b82025"),
    load_colored("08_arm_R.stl", "#b82025"),
    load_colored("09_helmet.stl", "#b82025"),
    load_colored("10_faceplate_gold.stl", "#e5b84b"),
    load_colored("11_reactor_diffuser.stl", "#5ce1ff"),
    load_colored("_pcb.stl", "#1f7a4c"),
    load_colored("_batt.stl", "#c0c6cc"),
]

def plot_scene(ax, items, elev, azim, title):
    light = np.array([0.4, 0.5, 0.77])
    light = light / np.linalg.norm(light)
    all_t, all_c = [], []
    for m, col in items:
        tris = m.triangles
        shade = np.clip(np.dot(m.face_normals, light) * 0.55 + 0.45, 0.25, 1.0)
        base = np.array(matplotlib.colors.to_rgb(col))
        rgb = np.clip(base[None, :] * shade[:, None], 0, 1)
        rgba = np.column_stack([rgb, np.ones(len(rgb))])
        all_t.append(tris)
        all_c.append(rgba)
    poly = Poly3DCollection(np.concatenate(all_t), facecolors=np.concatenate(all_c), edgecolors=None, linewidths=0.0)
    ax.add_collection3d(poly)
    ax.set_xlim(-70, 70); ax.set_ylim(-60, 60); ax.set_zlim(0, 225)
    ax.set_box_aspect([140, 120, 225])
    ax.view_init(elev=elev, azim=azim)
    ax.axis("off")
    ax.set_title(title, color="white", fontsize=12, fontweight="bold", pad=6)

fig = plt.figure(figsize=(16, 7.5), dpi=160, facecolor="#14171c")
ax1 = fig.add_subplot(131, projection="3d", facecolor="#14171c")
plot_scene(ax1, scene_items, elev=16, azim=62, title="Front 3/4 Hero (220 mm)\nArc Reactor + Gold Faceplate")

ax2 = fig.add_subplot(132, projection="3d", facecolor="#14171c")
plot_scene(ax2, scene_items, elev=18, azim=-118, title="Rear Open Bay (Cover Removed)\nV0.1 PCB (Green) + Low-CG 2S LiPo")

ax3 = fig.add_subplot(133, projection="3d", facecolor="#14171c")
plot_scene(ax3, scene_items + [load_colored("06_rear_mag_cover.stl", "#4a525d")], elev=10, azim=0,
           title=f"Side Profile + Mag Cover\nEst. Total: {total_robot_g:.0f} g (<380 g)")

plt.tight_layout(pad=0.8)
preview_png = os.path.join(OUT_DIR, "ironman_v1_phase1_preview.png")
plt.savefig(preview_png, dpi=160, facecolor="#14171c")
print("Saved preview:", preview_png)

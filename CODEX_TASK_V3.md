# Codex Task: Upgrade Iron Man 10-DOF SG90S Robot CAD to True Mark 85 Studio Quality (V3)

You are executing the high-precision 3D mechanical & industrial armor modeling for `cdh66666/ironman-sg90s-robot` in `D:\codex\ironman-sg90s-robot`.

## Why V2 was rejected
The previous `cad/build_ironman_v2.py` used crude rectangular lofts (`loft_rects`) that looked boxy and amateurish. Look at `concepts/ironman_hero_concept.jpg` and `concepts/ironman_rear_electronics.jpg` as your visual gold standard!

## Mandatory Engineering Redlines (`DESIGN_PLAN.md`)
1. **Total height**: `220 mm` (Foot/Ankle 0–32, Ankle pivot Z=22, Hip pivot Z=96, Shoulder pivot Z=164, Neck Z=178, Head top Z=220; Shoulder width ~115 mm; Foot 68×46 mm; Arm length 92 mm).
2. **Total robot mass**: **< 380 g** (10× SG90S = 135 g, V0.1 PCB + 2S 650mAh LiPo = 63 g, printed parts target **≤ 165 g**).
3. **10× SG90S native PWM** (`12.4 × 23.0 mm` pockets, `Ø1.8 mm` ear holes @ `27.5 mm`, `MR63ZZ 3×6×2.5 mm` dual-support clevises at ankles/hips/shoulders).
4. **Rear Electronics Bay**: Upper V0.1 PCB (`56×30×12 mm`, right-side `12×7 mm` Type-C/switch cutout) + lower 2S 650mAh LiPo (`53×31×13 mm`, low CG) + 4× `Ø4×2 mm` magnet quick-release sculpted rear cover.
5. **Zero interference** (`0.0000 mm³` between adjacent printable parts) and **watertight manifold** meshes.

## What to Deliver (Museum-Grade Mark 85 Aesthetic)
Write `cad/build_ironman_v3.py` (using CadQuery or Blender/trimesh/scipy — whichever produces the cleanest, truly organic curved Mark 85 armor surfaces with smooth fillets, panel-line grooves, sculpted helmet dome + V-brow + angled cheekbones + recessed glowing eyes, curved heroic V-tapered chest + beveled pectoral plates + recessed circular Arc Reactor bezel, curved 3-tier segmented abs, domed layered shoulder pauldrons, cylindrical sculpted biceps + tapered gauntlets + articulated-look open repulsor palm, sculpted gold thigh armor + angled knee shields + tapered calves/greaves + multi-piece armored boots).

1. Export all color-separated, watertight STLs into `viewer_v2/models/` (keeping the exact same filenames used by `viewer_v2/index.html`, or updating `viewer_v2/index.html` manifest to match).
2. Print a verification report: part-by-part volume & estimated PLA mass (`< 380 g` total), watertight check (`trimesh.is_watertight`), and bounding-box / interference check.
3. Render a clean 2-view verification PNG `cad/v3_preview.png` so Charlotte can visually inspect it before pushing the updated Raft Artifact to `@星猫`.

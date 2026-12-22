---
name: mame-reference
description: Run MAME as the hardware reference for getbassur (snapshot runs with scripted inputs, CPU traces, unique PCs) and compare with our board. Use when a behaviour, a device or a 2D picture must be checked against MAME.
---
# MAME as the reference (TECHNICAL 7)

MAME runs getbassur at ~30-55% speed here: start runs **in the
background** and look at one contact sheet. `ref/roms/getbassur.zip` ->
`../../roms/bass.zip`; `ref/roms/segabill.zip` a zero-filled stand-in for
the billboard ROM.

1. Snapshots (env `SHOT_EVERY`, `SHOT_FROM`, `SHOTS`, `PRESS`; several
   presses of one input are OR-ed; `PORT:FIELD=N` holds an analog field):
   ```
   cd ref && SHOT_EVERY=240 PRESS="..." mame getbassur -rompath roms -video none -sound none \
     -nothrottle -seconds_to_run 60 -snapshot_directory mame-snap -snapname 'NAME/f%i' \
     -cfg_directory mame-cfg -nvram_directory mame-nv \
     -autoboot_script ../tools/mame/shots.lua -noplugins > ../out/mame_NAME.log 2>&1
   ```
   Snapshots are 496x384, numbered by shot, not frame. The Upright starts
   with cast (IN2 bit 0).
2. CPU trace: `-debug -debugger none -autoboot_script ../tools/mame/trace.lua`
   (env `TRACE_FILE`; 2.6 M lines a second: diff in a subagent, keep only
   the first divergence). Unique PCs: `tools/mame/pcs.lua` (`PCS_FROM`,
   `PCS_TO`, `PCS_FILE`); ours: `M3_PC_FILE=FILE` with `--pc-hist 0` (the PC
   and cycle count at each slice's end, not every PC).
3. MAME's Real3D has no translucency for the water and runs from the
   host's clock (runs do not repeat): compare the look with Supermodel.

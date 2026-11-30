-- Saves MAME snapshots every SHOT_EVERY frames from SHOT_FROM (environment), for comparison.
local every = tonumber(os.getenv("SHOT_EVERY") or "300")
local from = tonumber(os.getenv("SHOT_FROM") or "0")
local frame = 0
emu.register_frame_done(function()
    frame = frame + 1
    if frame >= from and (frame - from) % every == 0 then
        manager.machine.video:snapshot()
    end
end)

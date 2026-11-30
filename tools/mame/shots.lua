-- MAME snapshots for comparison with bass_headless.
--   SHOT_EVERY=N SHOT_FROM=F     a snapshot every N frames from F
--   SHOTS=a,b,c                  snapshots at these frames
--   PRESS="2000-2005:IN0:Coin 1,2100-2105:IN0:1 Player Start"
--                                hold an input field over a frame range
local every = tonumber(os.getenv("SHOT_EVERY") or "0")
local from = tonumber(os.getenv("SHOT_FROM") or "0")
local shots = {}
for f in string.gmatch(os.getenv("SHOTS") or "", "%d+") do shots[tonumber(f)] = true end
local presses = {}
for item in string.gmatch(os.getenv("PRESS") or "", "[^,]+") do
    local a, b, port, field = string.match(item, "^(%d+)-(%d+):([^:]+):(.+)$")
    if a then table.insert(presses, {tonumber(a), tonumber(b), port, field}) end
end
local frame = 0
emu.register_frame_done(function()
    frame = frame + 1
    for _, p in ipairs(presses) do
        local port = manager.machine.ioport.ports[":" .. p[3]]
        local field = port and port.fields[p[4]]
        if field then field:set_value((frame >= p[1] and frame <= p[2]) and 1 or 0) end
    end
    if shots[frame] or (every > 0 and frame >= from and (frame - from) % every == 0) then
        manager.machine.video:snapshot()
    end
end)

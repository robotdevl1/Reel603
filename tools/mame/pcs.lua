-- Unique main-CPU PCs over a frame range (needs -debug -debugger none), with presses like shots.lua.
--   PCS_FROM, PCS_TO, PCS_FILE; PRESS="2100-2105:IN0:1 Player Start"
local from = tonumber(os.getenv("PCS_FROM") or "0")
local to = tonumber(os.getenv("PCS_TO") or "0")
local file = os.getenv("PCS_FILE") or "pcs.tr"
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
    local dbg = manager.machine.debugger
    if frame == from then dbg:command('trace ' .. file .. ',maincpu') end
    if frame == to then dbg:command('trace off,maincpu'); manager.machine:exit() end
end)
emu.register_periodic(function()
    if frame == 0 then manager.machine.debugger:command('go') end
end)

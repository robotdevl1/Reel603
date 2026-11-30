-- Dump the main board's work RAM (8 MB, big-endian as the CPU sees it) at
-- frame DUMP_AT to DUMP_FILE; presses as shots.lua (PRESS=...). Exits after.
local at = tonumber(os.getenv("DUMP_AT") or "0")
local file = os.getenv("DUMP_FILE") or "ram.bin"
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
    if frame == at then
        local space = manager.machine.devices[":maincpu"].spaces["program"]
        local f = io.open(file, "wb")
        for a = 0, 0x7ffffc, 4 do
            local v = space:read_u32(a)
            f:write(string.char((v >> 24) & 255, (v >> 16) & 255, (v >> 8) & 255, v & 255))
        end
        f:close()
        manager.machine:exit()
    end
end)

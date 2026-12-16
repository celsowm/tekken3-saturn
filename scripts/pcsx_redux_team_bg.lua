-- Team Battle result without its message, with VRAM and RAM dumps (T3_DUMP_DIR) for the background.
-- Walk the USA title, main menu and character select with pad 1 and pause at
-- fixed points so scripts/capture_ps1_menus.py can save the original screens.
-- No guest writes or savestates. Game state 3 title, 4 main menu, 9 select.
PCSX.settings.pads[1].Connected = true
PCSX.settings.pads[2].Connected = false
local pad = PCSX.SIO0.slots[1].pads[1]
local ptr = PCSX.getMemPtr()
local function u32(a)
    local p = a - 0x80000000
    return tonumber(ptr[p]) + 256 * tonumber(ptr[p+1]) + 65536 * tonumber(ptr[p+2]) + 16777216 * tonumber(ptr[p+3])
end
local START, RIGHT, DOWN, SQUARE, LEFT, CIRCLE = 3, 5, 6, 15, 7, 13
-- {state, age, action}: 'pause:<name>', 'press:<button>' (held 6 vsyncs)
local plan = {
    {3, 400, 'press:' .. START},
    {4, 60, 'press:' .. DOWN}, {4, 120, 'press:' .. SQUARE},
    {10, 200, 'press:' .. LEFT}, {10, 215, 'press:' .. LEFT}, {10, 230, 'press:' .. LEFT},
    {10, 270, 'press:' .. SQUARE}, {10, 340, 'press:' .. CIRCLE}, {10, 410, 'press:' .. SQUARE},
    {12, 100, 'press:' .. CIRCLE},   -- a face button hides the message
    {12, 400, 'pause:bg-a'}, {12, 440, 'pause:bg-b'},
}
local DUMP = os.getenv('T3_DUMP_DIR')
local function dump(name)
    if not DUMP then return end
    local ffi = require('ffi')
    local vram = PCSX.GPU.getVRAM()
    print('VRAM', type(vram), vram.size)
    local f = io.open(DUMP .. '/' .. name .. '-vram.bin', 'wb')
    f:write(ffi.string(vram.data, vram.size)); f:close()
    f = io.open(DUMP .. '/' .. name .. '-ram.bin', 'wb')
    f:write(ffi.string(ptr, 2 * 1024 * 1024)); f:close()
end
local state, age, step, release_at = -1, 0, 1, nil
local frames = 0
T3_MENU_CAPTURE = PCSX.Events.createEventListener('GPU::Vsync', function()
    frames = frames + 1
    local now = u32(0x800AE204)
    if now ~= state then
        print(string.format('MENU_STATE vsync=%d state=%d', frames, now))
        state, age = now, 0
    end
    age = age + 1
    if state ~= 4 and state ~= 10 and state ~= 12 and state > 10 and state ~= 16 and state ~= 17 and age > 600 then
        local b = 0x800AAF7C + 0x3F4 - 0x80000000
        ptr[b], ptr[b+1], ptr[b+2], ptr[b+3] = 0, 0, 0, 0
    end
    if release_at and age >= release_at[2] and state == release_at[1] then
        pad.clearOverride(release_at[3]); release_at = nil
    end
    local item = plan[step]
    if item and item[1] == state and age >= item[2] then
        local kind, arg = item[3]:match('(%a+):(.+)')
        step = step + 1
        if kind == 'press' then
            pad.setOverride(tonumber(arg)); release_at = {state, age + 6, tonumber(arg)}
        else
            print('MENU_PAUSE ' .. arg)
            print('DUMP ', pcall(dump, arg))
            PCSX.pauseEmulator()
        end
    end
end)
print('menu capture armed')

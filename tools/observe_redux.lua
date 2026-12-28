-- Read the US disc through PCSX-Redux with two digital controllers.
-- Only the pad overrides change. No guest memory edits or save states.
local ffi = require('ffi')
local bit = require('bit')
local r = ffi.cast('uint8_t*', PCSX.getMemPtr())
local wanted = assert(dofile('trial.lua'))
local result = assert(io.open('reference.bin', 'wb'))
local shots = wanted.shots and assert(io.open('reference-shots.bin', 'wb'))
local score = wanted.score and assert(io.open('reference-score.bin', 'wb'))
local t, live = 0, nil
local pads = {}
for side = 1, 2 do
    PCSX.settings.pads[side].Connected = true
    pads[side] = PCSX.SIO0.slots[side].pads[1]
    pads[side].map()
end

local function set(side, button, down)
    local key = assert(PCSX.CONSTS.PAD.BUTTON[button])
    local pad = pads[side]
    if down then pad.setOverride(key) else pad.clearOverride(key) end
    assert(pad.getButton(key) == down, 'pad override failed')
end

local function press(side, button, frame)
    if t == frame then set(side, button, true) end
    if t == frame + 6 then set(side, button, false) end
end

-- OpenBIOS, US title, then Player 2 joins during character selection.
local function menus()
    for f = 450, 1350, 60 do press(1, 'START', f) end
    press(1, 'CROSS', 1391)
    press(1, 'START', 1749)
    press(1, 'START', 1902)
    press(1, 'CROSS', 2046)
    press(2, 'START', 2161)
    press(2, 'START', 2289)
    for side = 1, 2 do
        local count = wanted.steps[side]
        local button = count < 0 and 'LEFT' or 'RIGHT'
        for k = 1, math.abs(count) do press(side, button, 2364+(k-1)*18) end
        press(side, 'CROSS', 2495)
    end
    press(1, 'CROSS', 2583)
    press(1, 'CROSS', 2647)
end

-- Match the little-endian records written by observe_versus.c.
local half = ffi.cast('int16_t*', r)
local words = ffi.cast('int32_t*', r)
local function sh(a) return half[a/2] end
local function word(a) return words[a/4] end

local function record(player)
    local a = 0x11e9c0 + player*0x3e14
    local b = 0xfbfb8 + player*0x198
    local c = 0xf8900 + player*0x1d60
    local v = ffi.new('int32_t[652]')
    v[0], v[1] = sh(b+32), sh(b+34)-1
    v[5], v[6] = bit.band(sh(c+4),4095), r[c+2]+1
    v[12], v[13], v[14] = bit.band(sh(a+0x294c),4095), sh(a+0x11e), sh(a+0xe14)
    v[86], v[87], v[88], v[89] = sh(c+14), sh(c+16), sh(c+18), sh(a+0xe16)
    v[90] = bit.band(word(a+0xe08),0x2000)/0x2000
    v[91] = bit.band(word(a+0xe08),2)/2
    for n = 0, 2 do
        v[2+n], v[9+n] = word(b+4*n), word(a+0x268+4*n)
    end
    for n = 0, 1 do
        v[7+n], v[15+n] = word(a+8+n*8), word(a+0x3e08+n*8)-v[2+2*n]
    end
    for n = 0, 17 do v[17+n] = word(b-0x78+math.floor(n/3)*16+n%3*4) end
    for n = 0, 50 do v[35+n] = sh(b-0x110+math.floor(n/3)*8+n%3*2) end
    -- Map the original model's draw IDs to the solved world matrices.
    for n = 1, 69 do
        local slot = word(a+0xec4+n*4)+0x80000000-a-0x15cc
        assert(slot >= 0 and slot < 78*32 and slot%32 == 0, 'unmapped US joint')
        local joint = ffi.cast('int16_t*', v+92+n*8)
        ffi.copy(joint, r+a+0x274+slot, 32)
        joint[9] = 1
    end
    return ffi.string(v, 2608)
end

-- The only single-caster launch on these routes is Yoko's cord.
-- Record the visible tip, including the empty frames either side of
-- flight. A slot may keep its last coordinates after the cord returns.
local function tips()
    local v = ffi.new('int32_t[25]')
    for i = 0, 5 do
        local a = 0x163fa8 + i*0xd74
        local flags = word(a)
        if (flags == 0x860212 or flags == 0x840212) and
           bit.band(word(a+8), 12) ~= 0 and word(a+12) == 0 then
            for k = 0, 2 do v[1+v[0]*3+k] = word(a+0xad8+4*k) end
            v[0] = v[0]+1
        end
    end
    return ffi.string(v, ffi.sizeof(v))
end

-- Keep the clock and score separate from the release pose records.
-- US EZ00.EXE keeps its decision byte when it starts the next round.
local function scoreboard()
    local phase = r[0xf6c88]
    local v = ffi.new('uint32_t[6]')
    v[0], v[1], v[2] = word(0xf6c94), word(0xf6c20), word(0xf6c6c)
    v[3] = phase == 4 and r[0xf6ca0] or 0
    v[4], v[5] = phase == 2 and 1 or 0, phase == 6 and 1 or 0
    return ffi.string(v, ffi.sizeof(v))
end

local function frame()
    t = t + 1
    if t <= 2700 then menus() end
    if not live then
        assert(t < 4300, 'did not reach the US two-player fight')
        if t < 2900 or r[0xf6c88] ~= 3 then return end
        assert(word(0xf448c) == 26, 'expected the Dome')
        -- The first gameplay pose spans two vertical blanks. The latter
        -- sample lines up with tick one in the native quick-start driver.
        live = t + 2
        print('First gameplay sample at VSync ' .. live)
    end
    local tick = t - live + 1
    if tick < 0 then return end
    if tick > 0 then
        assert(result:write(record(0), record(1)))
        if shots then assert(shots:write(tips())) end
        if score then assert(score:write(scoreboard())) end
    end
    for _, edge in ipairs(wanted.edges[tick] or {}) do set(unpack(edge)) end
    if tick == wanted.ticks then
        assert(result:close())
        if shots then assert(shots:close()) end
        if score then assert(score:close()) end
        PCSX.quit(0)
    end
end

-- Keep the callback alive until the output file has closed.
listener = PCSX.Events.createEventListener('GPU::Vsync', function()
    local ok, reason = pcall(frame)
    if not ok then
        print('US disc replay failed at VSync ' .. t .. ': ' .. tostring(reason))
        PCSX.quit(1)
    end
end)

-- Run on a Macintosh SE in MAME 0.242 with the US keyboard.
-- Only the keyboard, mouse and floppy drive supply input. The reads below
-- let us wait for the form and check the typed text without logging it.
local machine = manager.machine
local memory = machine.devices[":maincpu"].spaces["program"]
local ports = machine.ioport.ports
local function word(addr) return memory:read_u16(addr) end
local function pointer(addr)
    return ((word(addr) & 255) << 16) | word(addr + 2)
end

local mouseX = ports[":macadb:MOUSE1"].fields["Mouse X"]
local mouseY = ports[":macadb:MOUSE2"].fields["Mouse Y"]
local button = ports[":macadb:MOUSE0"].fields["Mouse Button"]
local dialX, dialY = 0, 0
local frame = 0

-- Allow Finder time to boot, mount the disk and draw each window.
-- Open the floppy, open the program and move to the OK button.
local moves = {
    {after=3880, x=471, y=107, open=true},
    -- The minimal and full System installations place the floppy
    -- window ten pixels apart horizontally and twenty vertically.
    -- This point is inside the wagon icon in both layouts.
    {after=4810, x=136, y=151, open=true},
    {after=5600, x=203, y=251}
}
local function step(distance)
    if distance > 14 then return 6 end
    if distance < -14 then return -6 end
    if distance > 1 then return 1 end
    if distance < -1 then return -1 end
    return 0
end
local function mouse()
    local move = moves[1]
    if not move or frame < move.after then return end
    -- The Mouse low-memory global is a Point (vertical, horizontal).
    local dx, dy = move.x - word(0x832), move.y - word(0x830)
    if move.arrived then
        local elapsed = frame - move.arrived
        if elapsed == 10 or elapsed == 21 then button:set_value(1) end
        if elapsed == 15 or elapsed == 26 then button:set_value(0) end
        if elapsed > 27 then table.remove(moves, 1) end
    elseif math.abs(dx) + math.abs(dy) <= 3 then
        if move.open then move.arrived = frame else table.remove(moves, 1) end
    elseif frame % 3 == 0 then
        dialX, dialY = (dialX + step(dx)) % 256, (dialY + step(dy)) % 256
        mouseX:set_value(dialX)
        mouseY:set_value(dialY)
    end
end

-- Check for the registration dialog, its item list and its picture
-- in the same resource map. A different window must never receive input.
local function formResources(includeRegistration)
    local handle = pointer(0xa50)  -- TopMapHndl
    for depth = 1, 8 do
        if handle == 0 or handle >= 0x400000 then return false end
        local map = pointer(handle)
        if map == 0 or map >= 0x400000 then return false end
        local types = map + word(map + 24)
        local wanted = {DLOG=2001, DITL=2001, PICT=256}
        if includeRegistration then wanted.MECC = 4 end
        if word(types) < 256 then
            for i = 0, word(types) do
                local entry = types + 2 + 8 * i
                local tag = string.pack(">I2I2", word(entry), word(entry+2))
                if wanted[tag] then
                    local refs = types + word(entry + 6)
                    for j = 0, word(entry + 4) do
                        local ref = refs + 12 * j
                        if word(ref) == wanted[tag] and pointer(ref + 8) ~= 0 then
                            wanted[tag] = nil
                            break
                        end
                    end
                end
            end
            if not next(wanted) then return true end
        end
        handle = pointer(map + 16)
    end
    return false
end

local keys = {}
local shift = ports[":macadb:KEY3"].fields["Shift"]
local backspace = ports[":macadb:KEY3"].fields["Backspace"]
for tag, port in pairs(ports) do
    if tag:find("macadb:KEY") then
        for label, key in pairs(port.fields) do
            if label == "Space" then
                keys[" "] = {key, false}
            elseif #label == 4 and label:sub(2,3) == "  " then
                keys[label:sub(1,1)] = {key, false}
                keys[label:sub(4,4)] = {key, true}
            end
        end
    end
end

local function down(key)
    -- KeyMap has the low-numbered key in the low bit of each byte.
    local port = tonumber(key.port.tag:match("KEY(%d)"))
    local addr = 0x174 + 2 * port
    local bits = memory:read_u8(addr) | (memory:read_u8(addr+1) << 8)
    return (bits & key.mask) ~= 0
end
local function fieldText()
    -- WindowList points to the front DialogRecord. Follow textH to
    -- TERec, then use teLength and hText to read just the editable text.
    local dialog = pointer(0x9d6)
    local te = pointer(pointer(dialog + 160))
    local count, text = word(te + 60), pointer(pointer(te + 62))
    assert(count <= 31 and text + count < 0x400000, "Unexpected text field")
    local value = ""
    for i = 0, count-1 do value = value .. string.char(memory:read_u8(text+i)) end
    return value
end

local owner, active, accepted, registration
local phase, wake = "ready", 5900
local function keyboard()
    if accepted then
        local elapsed = frame - accepted
        if elapsed == 4 then button:set_value(1) end
        -- Hold OK for 28 frames. The SE FDHD missed the shorter click.
        if elapsed == 32 then button:set_value(0) end
        -- The dialog resources stay loaded when the window closes.
        -- AddKeyResource loads MECC 4 and releases it after updating
        -- the fork. System 6 may still have writes pending at that point.
        -- Allow time for the disk cache. The launcher checks the floppy.
        if elapsed % 10 == 0 and formResources() then
            if formResources(true) then
                registration = "loaded"
            elseif registration == "loaded" then
                registration = "released"
            end
        end
        if elapsed >= 1800 and registration == "released" then
            print("Registration resource loaded and released")
            machine:exit()
        end
        return
    end
    if frame < wake or moves[1] then return end
    if not owner then
        if not formResources() or formResources(true) then return end
        -- MECCStartUp checks the application heap just after Personalize.
        -- ApplZone points to a zone whose first field is its upper limit.
        local zone = pointer(0x2aa)
        local heap = pointer(zone) - zone
        print(string.format("Mac RAM %d KiB, application heap %d bytes",
                            pointer(0x108) // 1024, heap))
        if heap < 300 * 1024 then
            print("The game needs a 300 KiB application heap. Check the SE memory settings.")
            machine:exit()
            return
        end
        local input = assert(io.open("/keys", "rb"))
        owner = input:read("*l")
        input:close()
    end
    local visible = fieldText()
    if visible == owner then
        active:set_value(0)
        shift:set_value(0)
        assert(math.abs(word(0x832)-203) <= 3 and math.abs(word(0x830)-251) <= 3)
        accepted = frame
    elseif phase == "press" then
        if down(active) or frame - wake > 11 then
            active:set_value(0)
            phase, wake = "release", frame + 5
        end
    elseif phase == "release" then
        if not down(active) then
            phase, wake = "ready", frame + 4
        elseif (frame - wake) % 9 == 0 then
            active:set_value(1)
            phase, wake = "press", frame + 3
        end
    else
        local key = keys[owner:sub(#visible+1, #visible+1)]
        if owner:sub(1, #visible) ~= visible then key = {backspace, false} end
        assert(key, "Unsupported keyboard character")
        if down(shift) ~= key[2] then
            shift:set_value(key[2] and 1 or 0)
            wake = frame + 5
        else
            active = key[1]
            active:set_value(1)
            phase, wake = "press", frame + 3
        end
    end
end

emu.register_frame_done(function()
    frame = frame + 1
    if frame == 2950 then
        for _, drive in pairs(machine.images) do
            if drive.instance_name == "floppydisk2" then drive:load("Floppy.img") end
        end
    end
    mouse()
    keyboard()
end)

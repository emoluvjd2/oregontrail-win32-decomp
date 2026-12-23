-- Drive Finder 7 and MPW Shell on a 512 by 342 SE desktop. The build
-- supplies a local "edition" before this script. Only mouse and keyboard
-- events enter the guest. Never read the game, its memory or the file cache.
local machine = manager.machine
local memory = machine.devices[":maincpu"].spaces["program"]
local ports = machine.ioport.ports
local mouseX = ports[":macadb:MOUSE1"].fields["Mouse X"]
local mouseY = ports[":macadb:MOUSE2"].fields["Mouse Y"]
local button = ports[":macadb:MOUSE0"].fields["Mouse Button"]
local frame, dialX, dialY = 0, 0, 0

-- Wait for Finder to open each window before moving to the next icon.
-- The pauses are measured on the emulated Mac, independent of host speed.
-- In 1.0, Rez builds Oregon Color before we switch to Finder.
local waitForColor = edition == "mac10" and 2510 or 0
local moves = {
    {after=3650, x=475, y=55, action="open"},   -- startup volume
    {after=4450, x=103, y=94, action="open"},   -- MPW folder
    {after=5300, x=34, y=92, action="open"},    -- MPW Shell
}
-- The CD builds directly from Startup. The diskette projects and demo
-- wait for the Build command in the worksheet.
if edition ~= "mac" then
    moves[#moves+1] = {after=6970+waitForColor, x=29, y=160}
    moves[#moves+1] = {after=7890+waitForColor, x=474, y=54}
    moves[#moves+1] = {after=9140+waitForColor, x=433, y=270}
end

local function step(distance)
    if distance > 14 then return 6 end
    if distance < -14 then return -6 end
    if distance > 1 then return 1 end
    if distance < -1 then return -1 end
    return 0
end

local function moveMouse()
    local move = moves[1]
    if not move or frame < move.after then return end
    -- Mouse, a Point in low memory, holds the current screen coordinates.
    local dx, dy = move.x - memory:read_u16(0x832), move.y - memory:read_u16(0x830)
    if not move.arrived then
        if math.abs(dx) + math.abs(dy) <= 3 then
            move.arrived = frame
        elseif frame % 3 == 0 then
            dialX, dialY = (dialX + step(dx)) % 256, (dialY + step(dy)) % 256
            mouseX:set_value(dialX)
            mouseY:set_value(dialY)
        end
        return
    end

    local elapsed = frame - move.arrived
    if move.action == "hold" then
        if elapsed == 5 then button:set_value(1) end
        if elapsed > 10 then table.remove(moves, 1) end
    elseif move.action == "release" then
        if elapsed == 18 then button:set_value(0) end
        if elapsed > 24 then table.remove(moves, 1) end
    else
        local double = move.action == "open"
        if elapsed == 10 or (double and elapsed == 21) then button:set_value(1) end
        if elapsed == 15 or (double and elapsed == 26) then button:set_value(0) end
        if elapsed > 27 then table.remove(moves, 1) end
    end
end

local keys = {}
for name, port in pairs(ports) do
    if name:find("macadb:KEY") then
        for label, field in pairs(port.fields) do keys[label] = field end
    end
end
local function command(at, letter)
    local elapsed = frame - at
    if elapsed == 0 then keys["Command / Open Apple"]:set_value(1) end
    if elapsed == 6 then keys[letter]:set_value(1) end
    if elapsed == 11 then keys[letter]:set_value(0) end
    if elapsed == 18 then keys["Command / Open Apple"]:set_value(0) end
end

-- CurApName is a Pascal string. Wait for MPW to quit before using
-- Finder's Special menu to shut down and flush all outstanding writes.
local function frontApplication()
    local size = memory:read_u8(0x910)
    if size > 31 then return "" end
    local name = ""
    for i = 1, size do name = name .. string.char(memory:read_u8(0x910 + i)) end
    return name
end

local started, shutdown
local inFinder = 0
emu.register_frame_done(function()
    frame = frame + 1
    moveMouse()
    -- On the diskettes, select the folder contents before inspecting
    -- the volume. MECC's original desktop sequence is unknown.
    if edition ~= "mac" then
        if edition ~= "mac13" then command(7660+waitForColor, "a  A") end
        command(8240+waitForColor, "i  I")  -- Get Info
        command(9890+waitForColor, "y  Y")  -- Build Trail
    end

    if frame > 2800 and frame % 30 == 0 then
        local app = frontApplication()
        if app == "MPW Shell" then started = true end
        if app == "Finder" and started then inFinder = inFinder + 30 else inFinder = 0 end
        if frame > 11600+waitForColor and inFinder >= 450 and not shutdown then
            moves = {
                {after=frame+630, x=232, y=11, action="hold"},
                {after=frame+1160, x=241, y=140, action="release"}
            }
            shutdown = frame + 2800
        end
    end
    if shutdown and frame >= shutdown then
        print("MPW returned to Finder")
        machine:exit()
    end
end)

-- Drive Finder, MPW Shell and PSoundApp on the IIci's 640 by 480 desktop.
-- The Mac sees only keyboard and mouse input. Read the pointer position
-- and the current application's name to follow the session.
local machine = manager.machine
local memory = machine.devices[":maincpu"].spaces["program"]
local ports = machine.ioport.ports
local mouseX = ports[":macadb:MOUSE1"].fields["Mouse X"]
local mouseY = ports[":macadb:MOUSE2"].fields["Mouse Y"]
local button = ports[":macadb:MOUSE0"].fields["Mouse Button"]
local frame, dialX, dialY = 0, 0, 0

-- All times are emulated frames. Launch the editor first so it has its
-- memory partition before MPW opens the project documents.
local moves = {
    {after=2650, x=596, y=51, action="open"},   -- startup volume
    {after=3330, x=168, y=90},                  -- select PSoundApp
    {after=4300, x=190, y=319, action="open"},  -- select the preferred size
    {after=5440, x=21, y=36},                   -- close Get Info
    {after=5910, x=168, y=90, action="open"},   -- PSoundApp
    {after=6720, x=320, y=220},                 -- dismiss the startup dialog
    {after=7520, x=232, y=90, action="open"},   -- MPW folder
    {after=8150, x=36, y=89, action="open"},    -- MPW Shell
    {after=12350, x=614, y=10, action="move"},  -- application menu
    {after=13720, x=574, y=128, action="move"}, -- return to PSoundApp
    {after=14920, x=129, y=87, action="open"},  -- Applications in Open dialog
    {after=15420, x=129, y=87, action="open"},  -- Oregon Trail CD
}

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
    -- The IIci uses virtual addresses for the low-memory Mouse point.
    local dx, dy = move.x - memory:readv_u16(0x832), move.y - memory:readv_u16(0x830)
    if not move.arrived then
        if math.abs(dx) + math.abs(dy) <= 3 then
            if move.action == "move" then
                table.remove(moves, 1)
            else
                move.arrived = frame
            end
        elseif frame % 3 == 0 then
            dialX, dialY = (dialX + step(dx)) % 256, (dialY + step(dy)) % 256
            mouseX:set_value(dialX)
            mouseY:set_value(dialY)
        end
        return
    end

    local elapsed = frame - move.arrived
    local double = move.action == "open"
    if elapsed == 10 or (double and elapsed == 21) then button:set_value(1) end
    if elapsed == 15 or (double and elapsed == 26) then button:set_value(0) end
    if elapsed > 27 then table.remove(moves, 1) end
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

-- CurApName names the application currently scheduled by System 7.
-- It is a Pascal string with a maximum of 31 characters.
local function currentApplication()
    local size = memory:readv_u8(0x910)
    if size > 31 then return "" end
    local name = ""
    for i = 1, size do name = name .. string.char(memory:readv_u8(0x910 + i)) end
    return name
end

-- PSoundApp selects the next sound after each deletion. Give it time
-- to save the changed document before choosing Edit > Clear again.
local function clearSound(at)
    local elapsed = frame - at
    if elapsed == 0 then moves[#moves+1] = {after=frame, x=90, y=9, action="move"} end
    if elapsed == 210 then button:set_value(1) end
    if elapsed == 255 then moves[#moves+1] = {after=frame, x=103, y=107, action="move"} end
    if elapsed == 420 then button:set_value(0) end
end

local quit = 23500
local returned
emu.register_frame_done(function()
    frame = frame + 1
    moveMouse()
    command(3700, "i  I")    -- Get Info
    command(11850, "y  Y")   -- open the last project document from MPW
    if frame == 13600 then button:set_value(1) end
    if frame == 13980 then button:set_value(0) end
    command(14300, "o  O")   -- open the application in PSoundApp
    for i = 0, 5 do clearSound(16150 + i * 1260) end

    -- Quit only the editor. Let the guest finish closing the file and
    -- return to the Shell before the host retrieves the two forks.
    if frame == quit and currentApplication() ~= "PSoundApp" then
        machine:exit()
        return
    end
    command(quit, "q  Q")
    if frame > quit then
        -- Finder runs in the background even after MPW has returned.
        -- Require two observations of MPW with no intervening editor.
        local current = currentApplication()
        if current == "MPW Shell" then
            returned = returned or frame
            if frame > returned + 500 then
                print("Closed PSoundApp")
                machine:exit()
                return
            end
        elseif current == "PSoundApp" then
            returned = nil
        end
    end
    if frame >= 25750 then machine:exit() end
end)

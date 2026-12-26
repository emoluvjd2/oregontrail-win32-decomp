-- Optional. Set the order of three empty memory slots before the 1.0 game
-- loads its first resources. See memory.sh. This follows register.lua.
--
-- The Mac keeps empty handle slots in a linked list and hands out the first
-- one. After Finder launches the game, the next three slots are at $2922C,
-- $29228 and $29224. The diskette was saved with the first slot used last.
-- Only the links between empty slots change here. The Mac still loads the
-- game, assigns the slots and writes the file by itself.
local zone, last = 0x29114, 0x29230
local usual = {0x2922c, 0x29228, 0x29224, 0x29220}
local wanted = {0x29228, 0x29224, 0x2922c, 0x29220}
local reordered = false

local function link(slot, following)
    memory:write_u16(slot, following >> 16)
    memory:write_u16(slot + 2, following & 0xffff)
end

-- hFstFree, the head of the list, is at offset 8 in the heap zone. Watch
-- for the moment the game's resource map takes the slot before these.
local head = zone + 8
slotWatch = memory:install_write_tap(head, head + 3, "slots", function(offset, data, mask)
    if reordered or frame < 5000 or offset ~= head + 2 then return end
    if pointer(0x2aa) ~= zone or pointer(head) ~= last then return end
    if data ~= usual[1] & 0xffff then return end
    for i = 1, 3 do
        if pointer(usual[i]) ~= usual[i + 1] then return end
    end
    for i = 1, 3 do link(wanted[i], wanted[i + 1]) end
    reordered = true
    print("Reordered three empty memory slots")
    return wanted[1] & 0xffff
end)

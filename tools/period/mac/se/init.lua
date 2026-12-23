-- The SE input ports are available once the emulated machine starts.
local function start()
    emu.register_start(function()
        dofile("/plugins/registration/register.lua")
    end)
end

return {startplugin=start}

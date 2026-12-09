-- Hyprland settings for HDMI Capture on Omarchy.
-- Copy these lines to ~/.config/hypr/bindings.lua. Then run `hyprctl reload`.

-- The window floats, so you can put it on top of other windows at any size.
o.window("^hdmi-capture$", { float = true, center = true })

-- Super+Esc opens the Omarchy System menu. Hyprland catches it before the app does.
-- This function replaces the binding:
-- If HDMI Capture is the focused window and is full screen, it leaves full screen.
-- In all other cases, it opens the System menu as before.
local function hdmi_or_system_menu()
  local window = hl.get_active_window()
  if window and window.class == "hdmi-capture" and (window.fullscreen or 0) ~= 0 then
    hl.dispatch(hl.dsp.window.fullscreen({ mode = "fullscreen", action = "unset" }))
  else
    hl.dispatch(hl.dsp.global("omarchy:menu.system"))
  end
end
-- The keybindings menu uses this command to show and run the binding.
o.bind_commands[hdmi_or_system_menu] = "omarchy-menu toggle system"
o.rebind("SUPER + ESCAPE", "System menu (leaves HDMI Capture full screen)", hdmi_or_system_menu)

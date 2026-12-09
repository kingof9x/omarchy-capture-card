# HDMI

Shows what a USB HDMI capture card receives, in a floating window that scales the picture to fit, or full screen. A collapsible side bar, **Stats for nerds**, shows the incoming signal: capture format, measured frame rate and frame timing, frame size, decoded pixel format, color space, the size the picture is shown at, the USB link, and whether the card's audio input is present.

The card is found by name (anything called HDMI, Capture, Cam Link or Elgato) and picked up when it is plugged in. It captures at the card's largest size in MJPEG, since cheap cards list raw formats they can't deliver at full size.

## Shortcuts

| Key | Action |
|---|---|
| F, Space, double-click | Full screen on or off |
| Esc, Super+Esc | Leave full screen |
| S | Show or hide the stats for nerds |
| ? | Show the shortcuts |
| Q | Quit |

The icon follows the theme: `hdmi icon` recolors the installed icon from the current theme's colors, the running app does the same when the theme changes, and a theme-set hook (`~/.config/omarchy/hooks/theme-set.d/60-hdmi-icon`) runs it on every switch. Reinstalling puts the drawn colors back until the next start or switch.

Super+Esc is Omarchy's System menu, so Hyprland handles it before the app sees it: a binding in `~/.config/hypr/bindings.lua` leaves full screen when HDMI is the focused full-screen window, and opens the System menu otherwise. A rule in `~/.config/hypr/looknfeel.lua` makes the window float.

## Build

```
bin/test
cmake --install build --prefix ~/.local
```

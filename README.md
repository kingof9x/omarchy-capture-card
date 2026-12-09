# HDMI Capture

HDMI Capture shows the picture from a USB HDMI capture card in a window. It is made for [Omarchy](https://omarchy.org).

- The window floats. You can change its size, and the picture scales to fit.
- A button makes the picture full screen. Esc or Super+Esc leaves full screen.
- The **Stats for nerds** sidebar shows data about the incoming signal. You can open and close it.
- The sidebar can record the input to a file. You select the file format, the video encoding and the folder.
- The app finds the card when you connect it. It shows a message when there is no card or no picture.
- The window and the icon use the colors of the current Omarchy theme. The text uses the Omarchy language.

## Requirements

- A USB capture card that uses the standard UVC driver. Most cards do (see [Capture cards](#capture-cards)).
- Qt 6.8 or later: `qt6-base`, `qt6-declarative`, `qt6-multimedia`, `qt6-svg` and `qt6-wayland`.
- To build: `cmake`, `base-devel` and `ffmpeg`.

## Build and install

```bash
bin/test                                  # build, then run the tests
cmake --install build --prefix ~/.local   # install for this user
```

The app then shows in the app launcher (Super+Space) as **HDMI Capture**. The command is `hdmi-capture`.

To remove it: `xargs rm < build/install_manifest.txt`.

### Omarchy settings

Two settings need files in your Omarchy configuration. Copies are in `extras/`.

1. **Floating window and Super+Esc.** Copy `extras/hyprland.lua` to the end of `~/.config/hypr/bindings.lua`. Then run `hyprctl reload`.
   Super+Esc is the Omarchy System menu, and Hyprland catches it before the app does. The new binding leaves full screen when HDMI Capture is the focused full-screen window. In all other cases it opens the System menu.
2. **Icon that follows the theme.** Run this command:
   ```bash
   omarchy hook install theme-set extras/60-hdmi-capture-icon
   ```
   On each theme change the hook runs `hdmi-capture icon`. This command writes the icon again in the theme colors. The app also does this when it starts and when the theme changes while it runs.

## Shortcuts

| Key | Action |
|---|---|
| F, Space, double-click | Full screen on or off |
| Esc, Super+Esc | Leave full screen |
| S | Show or hide Stats for nerds |
| R | Start or stop a recording |
| ? | Show the shortcuts |
| Q | Quit |

## Recording

The **Record** section is at the top of the Stats for nerds sidebar.

| Setting | Meaning |
|---|---|
| File format | Matroska (default), MPEG-4, QuickTime, WebM, AVI or Ogg. The list shows only the formats that this Qt can write. |
| Video encoding | The codecs that the file format can hold, for example H.264, H.265, VP9 or AV1. |
| Record audio | Records the audio input of the card. The audio codec follows the file format: AAC, or Opus for WebM and Ogg. |
| Save to | The folder. The default is `~/Videos`. **Choose…** opens the desktop folder chooser. |

- Files are named `HDMI Capture <date> <time>.<extension>`. The app never writes over a file.
- Matroska is the default because a Matroska file stays readable if the app stops during a recording.
- A red **REC** mark and the time show on the picture during a recording, also in full screen.
- If you quit during a recording, the app completes the file first.
- If a recording fails before it has content, the app deletes the empty file and shows the error.
- The app records at the size and frame rate of the input. The quality is "High".
- The settings are kept in `~/.config/hdmi-capture/hdmi-capture.conf`.

**Encoding.** The app uses software encoders (for example libx264) by default. With hardware encoding, Qt tries VAAPI first. On some computers VAAPI cannot take the decoded MJPEG frames, and Qt then writes an empty file. To try hardware encoding, start the app with `QT_FFMPEG_ENCODING_HW_DEVICE_TYPES=vaapi hdmi-capture`.

## Stats for nerds

| Row | Meaning |
|---|---|
| Signal | Receiving, No frames (the card sends nothing), or No capture card |
| Device, Device node | The name of the card and its V4L2 node, for example `/dev/video2` |
| USB | Vendor and product id, and the USB link speed |
| Capture format | The format the app asks for: encoding, size and maximum frame rate |
| Frame size | The size of the frames that arrive |
| Frame rate | Frames each second, measured over the last second |
| Frame interval | The mean time between frames ± the standard deviation (jitter) |
| Frames received | All frames since the app started |
| Decoded as | The pixel format after decoding |
| Color | Color space and range (limited or full) |
| Shown at | The size of the picture on the screen, in physical pixels, and its scale |
| Audio input | The audio input of the card, if there is one. The app records it, but does not play it. |

## Capture cards

The app uses the first video input that has one of these words in its name: `HDMI`, `Capture`, `Cam Link`, `Elgato`, `UVC Grabber`. A card with a different name shows "No HDMI capture card". To add a card, add a word from its name to `pickDevice` in `src/backend.cpp`.

The app selects the largest resolution. At that size it prefers MJPEG, then the highest frame rate. Many low-cost cards (for example MACROSILICON MS2109 and MS2130) list raw YUYV at full size, but send corrupted frames in it. MJPEG works on these cards.

Cards that need their own driver do not work. Examples are Blackmagic DeckLink and some PCIe cards.

Tested with: MACROSILICON `3188:1000` "HDMI Capture", MJPEG 1920×1080 at 60 fps.

## Code

| File | Contents |
|---|---|
| `src/main.cpp` | Starts the app, or runs the `icon` command |
| `src/backend.{h,cpp}` | Finds the card, selects the format, measures the signal |
| `src/recording.{h,cpp}` | The recording settings: formats, codecs, folder and file names |
| `src/portalfilepicker.{h,cpp}`, `src/filepicker.h` | The folder chooser, through the XDG desktop portal (adapted from Omacut) |
| `src/icon.{h,cpp}` | Writes the icon in the theme colors |
| `src/Main.qml` | The window, the sidebar and the shortcuts |
| `src/FullScreenIcon.qml` | The icon on the full-screen button |
| `src/theme.*`, `src/translator.*` | Shared Omarchy app files: theme colors and language |
| `src/i18n/*.json` | Translations. `en.json` lists all text |
| `tests/hdmi_capture_tests.cpp` | Tests for the backend, the recording settings, the icon, the catalogs and the window |

## Sharing

This is a standalone app, not an Omarchy shell plugin. Thus `omarchy plugin add` cannot install it. To share it, publish this repository with a release. Omarchy apps go into the Omarchy package repository as a recipe in [omacom/omarchy-pkgs](https://github.com/omacom/omarchy-pkgs).

## License

MIT. See `LICENSE`.

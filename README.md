# HDMI Capture

Watch and record the HDMI input of a USB capture card on [Omarchy](https://omarchy.org).

HDMI Capture was made for the HDMI input module of the GPD Pocket 4. It also works with most other USB capture cards. Connect a camera, a game console or another computer, and its picture shows in a window on your desktop.

<!-- SCREENSHOT: the main window showing a picture from the capture card, sidebar closed. -->
![HDMI Capture showing the picture from a capture card](docs/screenshots/main-window.png)

## Features

- **A floating window that you can size.** The picture scales to fit and keeps its aspect ratio.
- **Full screen with one key or click.** Use the button on the picture, F, Space or a double-click. Esc or Super+Esc brings the window back.
- **Stats for nerds.** A sidebar shows live data about the incoming signal: frame rate, frame timing, resolution, formats, color, USB link and more.
- **Recording.** Record the input to a file. Select the file format, the video encoding and the folder. The audio of the card is recorded too.
- **Plug and play.** The app finds the card when you connect it. It tells you when there is no card, or when the card sends no picture.
- **Follows Omarchy.** The window and the app icon use the colors of the current theme, and change when the theme changes. The text follows the Omarchy language.
- **Keyboard first.** Every action has a key. Press ? to see them.

## The window

The picture fills the window. When you move the mouse, a **Full screen** button shows in the corner. In full screen, the button and the pointer hide when the mouse stops.

<!-- SCREENSHOT: full screen, with the "Exit full screen" button showing in the corner. -->
![Full screen with the controls showing](docs/screenshots/full-screen.png)

When there is no card, or the card sends no picture, the window tells you what to check.

<!-- SCREENSHOT: the "No HDMI capture card" message in an empty window. -->
![The message when no capture card is connected](docs/screenshots/no-card.png)

## Stats for nerds

Click the **‹** button on the right edge of the window, or press S, to open the sidebar. It updates two times each second.

<!-- SCREENSHOT: the sidebar open next to the picture, with live statistics. -->
![The Stats for nerds sidebar](docs/screenshots/stats-for-nerds.png)

| Statistic | What it shows |
|---|---|
| Signal | Receiving, No frames, or No capture card |
| Device | The name of the card |
| Device node | The video device, for example `/dev/video2` |
| USB | The USB vendor and product id, and the link speed |
| Capture format | The format the app asks the card for: encoding, size and maximum frame rate |
| Frame size | The size of the frames that arrive |
| Frame rate | Frames each second, measured over the last second |
| Frame interval | The mean time between frames, ± the jitter |
| Frames received | All frames since the app started |
| Decoded as | The pixel format after decoding |
| Color | The color space and range (limited or full) |
| Shown at | The size of the picture on your screen, and its scale |
| Audio input | The audio input of the card, if it has one |

## Recording

The **Record** section is at the top of the Stats for nerds sidebar. Click **Start recording**, or press R. A red **REC** mark and the time show on the picture while the recording runs, also in full screen. Press R again to stop.

<!-- SCREENSHOT: a recording in progress: the REC mark on the picture and the Record section in the sidebar. -->
![Recording, with the REC mark and the Record section](docs/screenshots/recording.png)

| Setting | Choices |
|---|---|
| File format | Matroska (default), MPEG-4, QuickTime, WebM, AVI, Ogg or Windows Media. Only the formats that your Qt can write are listed |
| Video encoding | The codecs that the file format can hold, for example H.264, H.265, VP9 or AV1 |
| Record audio | On or off. The audio codec follows the file format: AAC, or Opus for WebM and Ogg |
| Save to | Any folder. The default is `~/Videos`. **Choose…** opens the desktop folder chooser |

- Recordings are named `HDMI Capture <date> <time>.<extension>`. The app never writes over a file.
- The recording has the same size and frame rate as the input.
- Matroska is the default because the file stays readable if the app stops during a recording.
- If you quit during a recording, the app completes the file before it closes.
- The app remembers your settings.

## Keyboard shortcuts

| Key | Action |
|---|---|
| F, Space or double-click | Full screen on or off |
| Esc or Super+Esc | Leave full screen |
| S | Show or hide Stats for nerds |
| R | Start or stop a recording |
| ? | Show the shortcuts |
| Q | Quit |

## A theme-colored icon

The icon is an HDMI port. It takes the colors of your Omarchy theme, and it changes when you change the theme.

<!-- SCREENSHOT: the icon in three themes, side by side (for example Tokyo Night, Catppuccin Latte and a green theme). -->
![The icon in three Omarchy themes](docs/screenshots/icon-themes.png)

## Install

You need Omarchy (or another Arch-based Wayland desktop) and these packages: `qt6-base`, `qt6-declarative`, `qt6-multimedia`, `qt6-svg`, `qt6-wayland`, `ffmpeg`, `cmake` and `base-devel`.

```bash
git clone https://github.com/kingof9x/omarchy-capture-card.git
cd omarchy-capture-card
bin/test                                  # build, then run the tests
cmake --install build --prefix ~/.local   # install for this user
```

HDMI Capture then shows in the app launcher (Super+Space). The command is `hdmi-capture`.

To remove it: `xargs rm < build/install_manifest.txt`.

### Omarchy settings

Two optional settings make the app feel complete. Copies are in `extras/`.

1. **Floating window and Super+Esc.** Add `extras/hyprland.lua` to the end of `~/.config/hypr/bindings.lua`, then run `hyprctl reload`.
   Super+Esc normally opens the Omarchy System menu, and Hyprland catches it before the app does. With this setting, Super+Esc leaves full screen when HDMI Capture is the focused full-screen window. In all other cases it opens the System menu as before.
2. **Icon that follows the theme when the app is closed.**
   ```bash
   omarchy hook install theme-set extras/60-hdmi-capture-icon
   ```
   The running app updates its icon by itself. This hook also does it when the app is closed.

## Capture cards

HDMI Capture works with USB capture cards that use the standard UVC driver. Most cards do. It was tested with the GPD Pocket 4 HDMI input module (MACROSILICON `3188:1000`), at 1920×1080 and 60 frames per second.

- The app uses the first video input with one of these words in its name: `HDMI`, `Capture`, `Cam Link`, `Elgato` or `UVC Grabber`. If your card has a different name, add a word from its name to `pickDevice` in `src/backend.cpp`.
- The app selects the largest resolution. At that size it prefers MJPEG, then the highest frame rate. Many low-cost cards send corrupted frames in their raw formats at full size, but MJPEG works.
- Cards that need their own driver do not work, for example Blackmagic DeckLink and some PCIe cards.
- Only one program can use a card at a time. If the card is open in another program, HDMI Capture shows "no frames are arriving".

## Notes

- **Encoding.** Recordings use software encoders (for example libx264) by default. Qt's hardware encoding (VAAPI) cannot take the frames from some cards, and then writes an empty file. To try hardware encoding, start the app with `QT_FFMPEG_ENCODING_HW_DEVICE_TYPES=vaapi hdmi-capture`.
- **Audio.** The app records the audio of the card, but does not play it.
- **Settings file.** `~/.config/hdmi-capture/hdmi-capture.conf`.
- **Command line.** `hdmi-capture icon` writes the icon again in the current theme colors, without a window.

## For developers

HDMI Capture is a C++ and Qt Quick app, built the same way as the Omarchy apps (Omacut, Monologue, Hype and others).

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
| `tests/hdmi_capture_tests.cpp` | Tests for the backend, the recording settings, the icon, the translations and the window |

`bin/test` builds the app and runs the tests. GitHub Actions runs the same tests on Arch Linux for each push.

This is a standalone app, not an Omarchy shell plugin, so `omarchy plugin add` cannot install it. Omarchy apps are packaged in [omacom/omarchy-pkgs](https://github.com/omacom/omarchy-pkgs).

## License

MIT. See [LICENSE](LICENSE).

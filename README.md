![WallPlayer: the missing link between the source and the projector; a building at night and the control panel with masks](docs/social-preview.jpg)

# <img src="res/icon.png" width="48" align="top" alt=""> WallPlayer

**WallPlayer: the missing link between the source and the projector.** A video player for projectors, for
Windows. It starts full screen, loops, and shows nothing but the picture; **Tab** brings the controls out and hides
them again. It fits the picture to the wall with a corner pin, blacks out what must stay dark with masks, and keeps
a control panel on your own screen while the show runs on the other one.

![The control bar over the picture](docs/screenshots/control-bar.jpg)

*The pictures being played in the screenshots and the building in the header are AI-generated illustrations.*

- **[Download â€” latest release](https://github.com/studiokrause/wallplayer/releases/latest)**: installer or portable ZIP
- **[Documentation â€” user guide](docs/User-Guide.md)**
  - [Starting](docs/User-Guide.md#starting) Â· [A single file](docs/User-Guide.md#a-single-file) Â· [Settings](docs/User-Guide.md#settings)
  - [Playlist](docs/User-Guide.md#playlist) Â· [In and Out points](docs/User-Guide.md#in-and-out-points) Â· [Geometry and keystone](docs/User-Guide.md#geometry-and-keystone) Â· [Masks](docs/User-Guide.md#masks) Â· [Choosing the monitor](docs/User-Guide.md#choosing-the-monitor) Â· [Portrait output](docs/User-Guide.md#portrait-output)
  - **[Keyboard](docs/User-Guide.md#keys)**

[GPL-3.0 License](LICENSE) Â· [Changelog / version history](CHANGELOG.md)

[Source code and building](#building-from-source)

## Contents

- [Features](#features)
- [Masks](#masks)
- [Portrait projection](#portrait-projection)
- [Screenshots](#screenshots)
- [Requirements](#requirements)
- [Installation](#installation)
- [Testing and limitations](#testing-and-limitations)
- [License](#license)
- [Project documents](#project-documents)
- [Building from source](#building-from-source)
- [Authors](#authors)

## Features

- **Playback**: videos and still pictures (mpv/FFmpeg inside), hardware decoding through Direct3D 11, full
  screen, a looping list with the next file prepared in advance.
- **Controls**: every button has a caption and shows its keyboard shortcut; **Tab** shows and hides them.
- **Corner pin (keystone)**: drag anywhere to move the nearest corner, with guide lines running across the
  whole output; arrow keys for single pixels.
- **Picture**: rotation, mirroring, scaling in width and height (linked or apart), shifting, cropping of each side, black and white point,
  gamma, contrast, saturation, choice of scaling filters, 2Ă— supersampling. Every slider has its own reset, orange while it is in use, and moves ten times
  finer with the right mouse button. **Undo** (Ctrl+Z) and named **presets** for colour and for geometry.
- **Masks** (K): rectangles, ellipses, drawn polygons, SVG shapes and PNG or JPG mattes that cover the picture
  or bring it back, with soft edges, layers, groups, snapping and turning; they follow the geometry. [More](#masks).
- **Test card** (T): a grid for the geometry and a colour chart for black, white and colours, both passing
  through the geometry and colour settings. **Blackout** (D) fades the picture to black and back.
- **Screens**: a "Screens" button lists the monitors and moves the picture there; it also ends a duplicated
  desktop. With a second screen the picture goes there and the control panel stays on the first one.
- **Portrait projection**: for a projector or screen standing on its side the control panel changes to a [layout of its own](#portrait-projection).
- **Playlist**: thumbnails, the progress of the file on screen turning red before its end, drag and drop, group operations with checkboxes, `.vwplaylist` files.
- **In and Out points** for every file, set with keys or dragged on the position bar.
- **Everyday player**: open a single file from Explorer and it plays full screen at once; long paths and
  network shares. Registered files get icons with their format (MP4, MOV, JPG...) written on them.
- **Languages**: English, Polish, German, Spanish, Italian and French.

## Masks

Masks black out parts of the output: windows, the sky around a building, the frame of a screen. They open with
**K**, in the same window as colour and geometry:

![The masks tab in the control panel](docs/screenshots/masks.jpg)

- **Shapes**: rectangle, ellipse, a polygon drawn point by point, shapes from an SVG file, or a PNG or JPG image
  (its transparency or one colour channel; white shows the picture, or inverted).
- **Covers or shows**: each shape blacks out or brings the picture back; the top of the list wins. A soft edge in
  pixels.
- **Editing**: move, scale, turn, drag points, snap to the screen and other shapes; choose several with Ctrl or
  Shift, group, duplicate, rename, hide; everything also under the right mouse button. Undo for 20 steps.
- **For setting up**: the output shows the masks on, off, as coloured outlines or see-through. Masks can reach half
  a screen beyond the edges, follow the corner pin (or stay put), are kept per screen and saved as presets.

Details in the [user guide](docs/User-Guide.md#masks).

## Portrait projection

When the picture goes to a portrait screen (a projector or a monitor turned on its side, 1080 Ă— 1920 for example),
the control panel on the first screen takes a layout made for it:

![Control panel with a portrait output, masks in the floating window](docs/screenshots/portrait-panel.jpg)

- **Preview** almost as high as the window, so a tall picture is not a narrow strip. Corners can be dragged on it.
- **Playlist** at the left; the position bar, In and Out points and the volume under the preview.
- **All buttons in one column** at the right, each with its key, under the time played and the time left.
- **Colour** (C), **Geometry** (G) and **Masks** (K) open in a floating window beside the preview, as with a
  landscape output. Drag it anywhere, the place is remembered; the same key, the X or Esc closes it.

![Geometry in the floating window, with a portrait output](docs/screenshots/portrait-geometry.jpg)

There is nothing to switch on: the program looks at the orientation set in Windows, also when the screen is turned
while it runs, and goes back to the usual panel with a landscape screen. To look at it without such a screen, see
[Portrait output](docs/User-Guide.md#portrait-output) in the guide.

## Screenshots

| Corner pin with guides | Control panel (two screens) |
|---|---|
| ![Corner pin](docs/screenshots/keystone.jpg) | ![Control panel](docs/screenshots/control-panel.jpg) |
| **Playlist** | **Settings** |
| ![Playlist](docs/screenshots/playlist.jpg) | ![Settings](docs/screenshots/settings.jpg) |

## Requirements

Windows 10 or 11, 64-bit, and a graphics card with Direct3D 11. Nothing else: all libraries are in the package.

## Installation

- **Installer**: run `WallPlayer-<version>-setup.exe`. It installs for the current user without
  administrator rights (the first window also offers the whole computer) and adds a Start menu entry.
- **Portable**: unpack `WallPlayer-<version>-win64.zip` anywhere and run `WallPlayer\WallPlayer.exe`.

The files are not code signed, so Windows may show "Windows protected your PC": choose "More info", then
"Run anyway". The SHA-256 sums are in the release notes.

Settings and the playlist are kept in `%APPDATA%\WallPlayer` and stay after uninstalling.

## Testing and limitations

- Developed and tried on Windows 10 with Intel UHD 630 graphics and a television as the second screen.
- Not tried yet on a real projector, or when unplugging a monitor during a show.
- "Extend desktop" has not been tried on a really duplicated desktop.
- With 4K files a frame now and then comes up to 0.1 s late (measured on Intel UHD 630).

## License

GPL-3.0, see [LICENSE](LICENSE).

### Third-party components

mpv and FFmpeg (GPL), Qt 6 (LGPL) and the Microsoft Visual C++ runtime, see
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

## Project documents

- [User Guide](docs/User-Guide.md)
- [Changelog](CHANGELOG.md)
- [To do](docs/TODO.md)
- [Notes for contributors](AGENTS.md)

## Building from source

You need Windows 10 or 11 (64-bit), Visual Studio Build Tools with C++ and CMake, Qt 6.10 for MSVC and 7-Zip.

```powershell
.\scripts\build.ps1 -Test
```

The script downloads the libmpv development package on the first run. The program is `build\WallPlayer.exe`;
the build puts the Qt libraries next to it.

`.\scripts\package.ps1` makes the portable ZIP, then `.\scripts\installer.ps1` the installer (needs
Inno Setup 6). Both land in `dist\`.

## Authors

Studio Krause + Claude.

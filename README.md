![WallPlayer](docs/social-preview.jpg)

# WallPlayer

A video player for projectors on Windows. It starts full screen, loops, and shows nothing but the picture.
**Tab** brings the controls out and hides them again.

## Download

Take `WallPlayer-<version>-win64.zip` from the [latest release](https://github.com/studiokrause/wallplayer/releases/latest),
unpack it anywhere and run `WallPlayer\WallPlayer.exe`. Windows 10 or 11, 64-bit. There is no installer yet.

## Features

- Videos and still pictures (mpv/FFmpeg inside), hardware decoding through Direct3D 11.
- Full screen, looping list, the next file prepared in advance.
- Every button has a caption and shows its keyboard shortcut.
- Corner pin (keystone) with yellow guides running across the whole output, and red ones in the four
  corners of the picture itself.
- Rotation, mirroring, scaling in width and height, cropping of each side, black and white point, gamma, contrast, saturation.
- Choice of scaling filters, 2× supersampling.
- Every slider has its own reset button.
- A "Screens" button lists the monitors and moves the picture there; it also ends a duplicated desktop.
- A second screen is detected: the picture goes there, the control panel stays on the first one.
- Playlist with thumbnails, drag and drop, group operations with checkboxes, `.vwplaylist` files.
- In and Out points for every file.
- Works as a video player for single files: open one from Explorer and it plays full screen at once.
- Long paths and network shares.
- Interface in English, Polish, German, Spanish, Italian and French.

## Screenshots

| Control bar over the video | Playlist |
|---|---|
| ![Control bar](docs/screenshots/control-bar.jpg) | ![Playlist](docs/screenshots/playlist.jpg) |
| **Keystone** | **Control panel (two screens)** |
| ![Keystone](docs/screenshots/keystone.jpg) | ![Control panel](docs/screenshots/control-panel.jpg) |

The pictures being played in the screenshots and in the header are AI-generated illustrations.

## Keys

The full list is in the [User Guide](docs/User-Guide.md).

| Key | Action |
|---|---|
| Tab | show or hide the controls |
| Enter / S | play / stop |
| Space | pause |
| I / O / X | set In, set Out, clear both |
| P, C, G | playlist, colour, geometry |
| Esc | close the open window, then the bar |
| Ctrl+, | settings |
| Alt+F4 / Ctrl+Q | quit |

## Build

You need Windows 10 or 11 (64-bit), Visual Studio Build Tools with C++ and CMake, Qt 6.10 for MSVC and 7-Zip.

```powershell
.\scripts\build.ps1 -Test
```

The script downloads the libmpv development package on the first run. The program is `build\WallPlayer.exe`;
the build puts the Qt libraries next to it.

## Known problems

- With 4K files a frame now and then comes up to 0.1 s late (measured on Intel UHD 630).

## Licence

GPL-3.0, see [LICENSE](LICENSE). Third-party components: [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
Authors: Studio Krause + Claude.

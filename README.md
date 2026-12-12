![WallPlayer](docs/social-preview.jpg)

# WallPlayer

A video player for projectors on Windows. It starts full screen, loops, and shows nothing but the picture.
**Tab** brings the controls out and hides them again.

> **Status:** in development. There is no release yet; build it from source.

## Features

- Videos and still pictures (mpv/FFmpeg inside), hardware decoding through Direct3D 11.
- Full screen, looping list, the next file prepared in advance.
- Every button has a caption and shows its keyboard shortcut.
- Corner pin (keystone) with a yellow crosshair running across the whole output.
- Rotation, mirroring, cropping of each side, black and white point, gamma, contrast, saturation.
- Choice of scaling filters, 2× supersampling.
- A second screen is detected: the picture goes there, the control panel stays on the first one.
- Playlist with thumbnails, drag and drop, group operations with checkboxes, `.m3u8` files.
- In and Out points for every file.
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
| Ctrl+Q | quit |

## Build

You need Windows 10 or 11 (64-bit), Visual Studio Build Tools with C++ and CMake, Qt 6.10 for MSVC and 7-Zip.

```powershell
.\scripts\build.ps1 -Test
```

The script downloads the libmpv development package on the first run. The program is `build\WallPlayer.exe`;
Qt's `bin` folder has to be on `PATH` to start it from there.

## Known problems

- With three or more different 4K files the picture can stop for about 0.1 s shortly after a change of file
  (measured on Intel UHD 630).
- A file with an In point can stutter for about 0.1 s half a second after it starts.

## Licence

GPL-3.0, see [LICENSE](LICENSE). Third-party components: [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
Authors: Studio Krause + Claude.

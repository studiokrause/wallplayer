# WallPlayer: notes for the next contributor or model

The owner writes in Polish and is answered in Polish. Everything in the repository is in English.

## What it is

A full screen video player for projectors on Windows. C++20, Qt 6 Widgets, libmpv rendering through
Direct3D 11 into textures, one HLSL shader for geometry and colour.

## Rules agreed with the owner

- The repository `studiokrause/wallplayer` is **public** since 1.2: nothing private goes into it.
- Commits as `studiokrause <15332134+studiokrause@users.noreply.github.com>`, messages in English without
  Polish characters. No private e-mail address anywhere. Authors: "Studio Krause + Claude".
- Release descriptions start with:
  `> **Always check for the latest version** - we keep fixing bugs and adding new features: [all releases](https://github.com/studiokrause/wallplayer/releases)`
- Versions from 1.0, every next release adds 0.1; tags `vx.y`. `scripts/package.ps1` makes the ZIP and
  `scripts/installer.ps1` the installer, both attached to every release; the version comes from `CMakeLists.txt`. Open work is in `docs/TODO.md`.
- Every visible string goes through `T("…")` with a row in `src/core/Lang.cpp` (EN, PL, DE, ES, IT, FR).
- No splash screen. The look follows ISO Recorder and ISO GrowingPlayer.
- New screens, icons and promo art are shown to the owner before they are used.
- Screenshots use only material that may be published. Image generation costs credits.

## Layout

- `src/media` one mpv instance; `src/core` two-instance engine, state, settings, translations, thumbnails;
  `src/render` render thread and shader; `src/app` windows and widgets.
- `src/app/Shots.cpp`: `WallPlayer --screen 1 --mute --shots <dir> <media folder>` saves pictures of the
  interface without taking the keyboard. `--log <file> --seconds n` measures playback.

## Pitfalls

- The program is a windowed one (`WIN32_EXECUTABLE`): read its output by redirecting it to a file.
- The OpenGL render API of mpv is far too slow on Intel graphics; keep Direct3D 11.
- The HLSL shader is compiled when the program starts: a build succeeds with a broken one. Run it.
- Never set the geometry of a maximized window (the control panel): it stays "maximized" with a gap.
- A file already open in the standby player is rewound, not reopened.
- Setting an Out point at the playing position must not reach mpv's `end` at once.
- A screen other than the primary one switches the interface to two-screen mode.
- Each player has its own Direct3D device and thread (`SourceRenderer`); frames reach the output device as
  shared textures with a keyed mutex. On one shared device a seek or a file change stalled the picture.
- A media file given to the program is not looked up on the GUI thread: an unreachable share would freeze it.
- Keys live in `src/app/Shortcuts.cpp` only: buttons, tab titles and tooltips take them from `Shortcuts::label`.
  Never write a key into a visible text.
- `PanelWindow::arrange()` moves the same widgets between the landscape layout and the portrait one
  (buttons in a column, colour and geometry in the floating window). The owner rejected six three-column layouts.
- File icons come from `scripts/file-icons.py` (`res/filetypes/`, `res/filetypes.rc`); run it again after
  changing the extension lists in `src/core/FileTypes.cpp`, their order gives the resource ids.
- `tests/paths_test.cpp` writes the registration under `HKCU\Software\WallPlayer-selftest` only.

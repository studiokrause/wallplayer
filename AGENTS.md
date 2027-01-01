# WallPlayer: notes for the next contributor or model

The owner writes in Polish and is answered in Polish. Everything in the repository is in English.

## What it is

A full screen video player for projectors on Windows. C++20, Qt 6 Widgets, libmpv rendering through
Direct3D 11 into textures, one HLSL shader for geometry, colour and masks. Slogan: "The missing link between the
source and the projector".

## Rules agreed with the owner

- The repository `studiokrause/wallplayer` is **public** since 1.2: nothing private goes into it.
- Commits as `studiokrause <15332134+studiokrause@users.noreply.github.com>`, messages in English without
  Polish characters. No private e-mail address anywhere. Authors: "Studio Krause + Claude".
- Release descriptions start with:
  `> **Always check for the latest version** - we keep fixing bugs and adding new features: [all releases](https://github.com/studiokrause/wallplayer/releases)`
- Versions from 1.0, every next release adds 0.1 (the masks came out as 2.0 by the owner's choice); tags `vx.y`. `scripts/package.ps1` makes the ZIP and
  `scripts/installer.ps1` the installer, both attached to every release; the version comes from `CMakeLists.txt`. Open work is in `docs/TODO.md`.
- Every visible string goes through `T("…")` with a row in `src/core/Lang.cpp` (EN, PL, DE, ES, IT, FR).
- No splash screen. The look follows ISO Recorder and ISO GrowingPlayer.
- New screens, icons and promo art are shown to the owner before they are used.
- Screenshots use only material that may be published. Image generation costs credits.

## Layout

- `src/media` one mpv instance; `src/core` two-instance engine, state, settings, translations, thumbnails;
  `src/render` render thread and shader; `src/app` windows and widgets.
- Masks: `src/core/Masks.*` holds the shapes (in fractions of the screen, reaching `kReach` = half a screen beyond
  each edge), SVG import, JSON and `compose()`, which draws the set on the CPU into an R8G8 bitmap (R: how much is
  seen, G: outline) that the shader reads. `src/app/MaskEditor.*` is the canvas, the list and the buttons.
  `tests/masks_test.cpp` covers the geometry, SVG, JSON and turning.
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
- `PanelWindow::arrange()` moves the same widgets between the landscape layout and the portrait one (buttons in a
  column). Colour, geometry and masks are always in the floating window with two screens, as the owner wants.
  The owner rejected six three-column layouts.
- Masks are per screen (`Settings::masks`, keyed by the screen name); `Ui::setOutput` asks to copy them to a screen
  without any. Members of a group are kept next to each other in the list (`keepTogether`).
- The mask list is a `QTreeWidget` rebuilt only when names, groups or order change: a rebuild on every selection
  change loses the Shift anchor. List actions from `itemChanged` and double clicks run deferred (`QTimer` 0).
- Turning a shape works in output pixels (`mask::turn` with the screen aspect), otherwise a square turned by 90°
  on 16:9 is no longer square. Images keep their box and get `angle` and `aspect`.
- `--shots` runs offscreen; there `mapToGlobal` of a hidden window is off, so composed pictures take the position
  of each window against `top->mapToGlobal(QPoint(0, 0))`.
- A quote left in the system PATH (`C:\Program Files\GitHub CLI"`) broke `VsDevCmd`; `scripts/build.ps1` strips
  quotes from PATH. moc does not take raw string literals with parentheses in some headers: keep them in `.cpp`.
- File icons come from `scripts/file-icons.py` (`res/filetypes/`, `res/filetypes.rc`); run it again after
  changing the extension lists in `src/core/FileTypes.cpp`, their order gives the resource ids.
- `tests/paths_test.cpp` writes the registration under `HKCU\Software\WallPlayer-selftest` only.

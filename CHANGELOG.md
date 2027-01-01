# Changelog

## 2.0 - 2027-01-01

- Masks (K): shapes that black out parts of the output or bring the picture back, in a third tab beside colour
  and geometry. Rectangles, ellipses, polygons drawn point by point, shapes from SVG files (curves flattened; several
  shapes come in as a group) and PNG or JPG images (transparency or the red, green or blue channel, with "Invert").
- Each shape covers or shows, the top layer wins; a soft edge in pixels of the output; shapes can be hidden,
  reordered, renamed, duplicated (Ctrl+D), grouped (Ctrl+G, Ctrl+Shift+G) and deleted, several at once.
- Editing: move, scale and turn (round handle, Shift for 15°), points dragged, added and removed; snapping to the
  screen, other shapes and their points (Alt places freely); a menu under the right mouse button on the drawing
  and the list. The view reaches half a screen beyond each edge.
- The output shows masks off, on, as outlines (colour and 2, 5 or 10 px) or see-through with a set darkness.
- Masks follow the corner pin, scale, shift, rotation and mirroring, or stay on the output pixels.
- Undo for masks (20 steps) while their tab is open, and presets of whole mask sets. Masks are kept for every
  screen; moving to a screen without masks asks whether to copy them.
- With two screens, colour, geometry and masks always open in a floating window over the preview, also with a
  landscape output; the panel gives the preview the room.
- The program asks before closing again (on at first; the setting went back to on for everyone).
- New slogan: "The missing link between the source and the projector".

## 1.7 - 2026-12-15

- Control panel for a portrait output: the playlist, a preview almost as high as the window, and all buttons in one
  column at the right. Colour and geometry open in a floating window that can be dragged anywhere. The layout comes by
  itself when the output screen is portrait, also when the screen is turned while the program runs.
- Keys after Winamp: Z previous, B next, V stop, R loop, L open files, Shift+L add a folder, Ctrl+P settings.
  Space plays and pauses. Enter plays the file highlighted on the playlist and no longer stops.
- Changed habits: blackout moved from B to D, loop from L to R, S does nothing.
- Every key can be changed in the settings, two for each action. A key that is in use is taken over only when it is
  pressed again, and one button brings the default keys back.
- A key that is held down no longer repeats its action, except for seeking, volume, undo and redo.
- Settings in five tabs: general, playback, screens and guides, file types, shortcuts.
- Separate "Colour" and "Geometry" buttons on the bar in place of "Correction", also on the two-screen panel.
- A good file is no longer shown in red on the playlist when a busy computer is late with its small picture.

## 1.6 - 2026-12-15

- File icons: each registered type shows its format (MP4, MOV, JPG, LIST...) on a sheet with the program's
  picture; orange for videos, green for pictures, yellow for playlists. Drawn by `scripts/file-icons.py`.

## 1.5 - 2026-12-15

- Test card (T): a grid for the geometry, then a colour chart with grey steps, ramps, RGB values and the limits of
  black and white. It takes the place of the picture, goes through its geometry and colour, and stays until it is
  switched off.
- Blackout (B): the picture fades to black and back; playback and sound go on.
- Undo and redo (Ctrl+Z, Ctrl+Y) for colour and geometry, up to 100 steps.
- Presets with names, separately for colour and for geometry, at the top of their tabs.
- Reset buttons are orange while the value differs from the neutral one.
- Sliders dragged with the right mouse button move ten times slower, for exact values.
- "Shift" goes up to 100% of the screen either way, which makes its sliders more exact.
- Playlist: larger rows, the same on one and on two screens, with the progress of the file on screen, the number
  of files and their total length.
- Ins adds files and Shift+Ins a folder while the playlist is open.
- The progress of a file turns red before its end (or its Out point), 10 seconds before unless the settings say
  otherwise.
- Control bar: loop and playlist beside the playback buttons; "Correction" (colour and geometry), test card and
  blackout together; mute beside the volume slider; "Close", then "Settings" at the end. Louder and quieter stay
  on their keys. Full screen moved to the "Screens" list, which has larger buttons.
- New icons for screens, blackout, hide and settings.
- "Add files" and "Add folder" show their keys (Ins, Shift+Ins) on the buttons.
- The playlist and picture settings windows have an X in their header that closes them.

## 1.4 - 2026-12-13

- "Shift" in the geometry panel: the picture moves left or right and up or down, by up to 300% of the
  screen.

## 1.3 - 2026-12-13

- Link buttons (a chain) in the geometry panel: width and height scale together (on at first), and top with
  bottom or left with right cropping can be moved together.
- The settings name the maker next to the version number.

## 1.2 - 2026-12-13

- An installer (`WallPlayer-1.2-setup.exe`) beside the ZIP.
- No console window when the program starts.
- The colours of both kinds of guides (called crosshairs before) can be chosen in the settings.
- One "Screens" button instead of "Monitor 1" to "Monitor 4". It shows where the picture is and opens a
  list above itself, as Win+P does (a second click closes it); Ctrl+1 to Ctrl+4 work as before.
- A duplicated desktop is shown on the button and in the list, with "Extend desktop".
- "Show guides" in the settings, the same switch as "Guides" in the geometry panel.
- The In and Out marks on the position bar can be dragged; the picture stands still and follows the mouse.
  A mark pulled to its end of the bar is removed.
- Two screens: the line between the preview and the colour and geometry controls can be dragged; lower
  controls scroll and leave more room for the preview.
- The settings show which folder the file windows start in; the folder used last is remembered.
- Fixed: after moving the picture to another monitor, or after Esc on the panel, the geometry tab stayed
  open without guides and corners.
- Fixed: after changing monitors the control panel could keep a smaller size with an empty area.

## 1.1 - 2026-12-13

- Red crosshairs in all four corners of the picture itself; the yellow one is still the one that is dragged.
- Crosshair line width in the settings, 2 px by default.
- "Scale horizontal" and "scale vertical" sliders in the geometry panel.
- A settings window (Ctrl+,), opened by a button before "Close": interface language, what to do with a second
  screen, how long a picture stays on screen, folder for the file windows, see-through or solid bar and
  windows, ask before closing, ask at start to be the default player.
- "Set as default player" moved there, with a choice of file types and a line saying which of them Windows
  opens with WallPlayer now.

## 1.0 - 2026-12-13

First release, as a ZIP without an installer.

- Full screen playback of videos and pictures with a looping playlist.
- Control bar (Tab) with captions and keyboard shortcuts; control panel for two screens.
- Corner pin with crosshair, rotation, mirroring, cropping, colour controls, scaling filters.
- Playlist with thumbnails, checkboxes, drag and drop.
- In and Out points per file; the playlist marks trimmed files and shows the length that is played.
- A single file from the command line or Explorer plays full screen at once and becomes the playlist; a
  second start hands its file to the running program.
- Esc closes the open window first, then the bar.
- Registration as a video player in Windows ("Set as default player", `--register`, `--unregister`).
- Long paths and network shares.
- A button for every connected monitor moves the picture there (Ctrl+1 to Ctrl+4).
- Keystone: the nearest corner is dragged from anywhere and the crosshair jumps to it.
- "Open" button (Ctrl+O); file windows offer only supported formats.
- A reset button next to every slider.
- Playlists are saved as `.vwplaylist`; `.m3u8` and `.m3u` can still be loaded.
- X and Y fields for the four corners, each with its own reset.
- Playlist and settings windows are see-through and can be dragged by their header; so is the bar without
  the mouse.
- A "Close" button (Alt+F4) at the end of the bar.
- Bar buttons in groups spread over the whole width of the screen.
- Shortcuts drawn as keys; a clear outline under the mouse and while pressed.
- Each group of bar buttons has its own colour.
- On a narrow (portrait) screen the bar wraps into two or more rows; icons, captions and keys keep their
  size. `--simulate 1080x1920` shows it without turning a monitor.
- Tooltips where a caption does not say it all.
- Play after Stop starts the same file again.
- While a corner is dragged with the mouse, the whole interface over the picture is hidden.
- Six interface languages.

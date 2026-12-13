# WallPlayer User Guide

## Starting

WallPlayer opens the playlist it had last time and plays it full screen without any controls.
With an empty playlist it shows the control bar and the playlist, ready for files.
Several files, a folder or a playlist given on the command line replace the playlist.

## A single file

A single video or picture (from Explorer or the command line) plays full screen at once, without any question
and without the playlist; the saved playlist stays as it was. It goes to the second screen only if you chose
"Always" there. If the program is already running, it switches to that file.

## Default video player

"Set as default player" under the playlist registers WallPlayer for your user account and opens the
Windows "Default apps" page, where you choose it as the video player (Windows lets no program do that itself).
The same registration is done by `WallPlayer.exe --register` and removed by `WallPlayer.exe --unregister`.
Register again after moving the program folder.

## One screen

**Tab** (or a double click on the picture) shows and hides the control bar. **Esc** closes an open panel;
it never leaves full screen.

## Two screens

When an extended desktop is found, the program asks whether to move the picture to the other screen.
The picture then fills that screen and a control panel with the playlist, a preview and all settings
stays on the first one.

## Keys

| Key | Action |
|---|---|
| Enter / S | play / stop |
| Space | pause |
| Left / Right | back / forward 5 seconds |
| Page Up / Page Down | previous / next file |
| L | loop: list, file, off |
| Up / Down | louder / quieter |
| M | mute |
| I | set the In point of the playing file |
| O | set the Out point |
| X | remove In and Out |
| P | playlist |
| C | colour panel |
| G | geometry panel |
| F | full screen |
| Tab | show or hide the controls |
| Ctrl+Q | quit |

## Playlist

- Add files or folders with the buttons or by dragging them onto the list or the picture.
- Tick several files to remove or move them together. Without a tick, "Remove from list" takes the
  highlighted ones. Removing never deletes a file from disk.
- Double click plays a file. Drag rows to change the order.
- The file on screen has a green background. Scissors mark a file with In or Out points; the time next to
  them is the length that is played.
- "Save list" and "Load list" work with `.m3u8` files.

## In and Out points

Press **I** and **O** while a file plays. Only the part between them is played. An Out point set at the
playing position does not interrupt the picture; it counts from the next time the file plays.
The points are kept per file and written into playlists as `#EXTVLCOPT:start-time` and `stop-time` lines.

## Geometry and keystone

Open the geometry panel with **G**. Drag a corner of the picture (on the output, or on the preview of the
control panel). The arrow keys move the chosen corner by 1 pixel, with Shift by 10. A yellow crosshair
marks the pointer on the output; it can be switched off.

Rotation, mirroring, cropping and the scaling filter are in the same panel. Colour settings are in the
colour panel (**C**). Both are remembered separately for every screen.

## Where settings are kept

`%APPDATA%\WallPlayer\settings.json` and `playlist.m3u8`. Set the `WALLPLAYER_PROFILE` environment variable
to use another folder. Thumbnails are cached in `%LOCALAPPDATA%\WallPlayer\thumbs`.

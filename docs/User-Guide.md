# WallPlayer User Guide

## Starting

WallPlayer opens the playlist it had last time and plays it full screen without any controls.
With an empty playlist it shows the control bar and the playlist, ready for files.
Several files, a folder or a playlist given on the command line replace the playlist.

## A single file

A single video or picture (from Explorer or the command line) plays full screen at once, without any
question. It becomes the playlist, so you can set up the geometry and then add more files. This replaces
the previous playlist: keep a list you need with "Save list". It goes to the second screen only if you chose
"Always" there. If the program is already running, it switches to that file.

Started on its own, the program always opens the last playlist, also when it holds one file.

## Scale

"Horizontal" and "Vertical" under "Scale" in the geometry panel make the fitted picture narrower or wider and
shorter or taller around its centre, from 0.5 to 1.5.

"Horizontal" and "Vertical" under "Shift" move the picture, by up to three widths or heights of the screen
either way; below zero is left and up. With pinned corners the picture moves on the plane of the wall.

The chain button between two sliders links them. For the scale it is on at first: width and height change
together and keep their proportion. Under "Cropping" it can tie top to bottom and left to right: both then
take the same value.

## Corners

While a corner is held with the mouse, the bar and the windows over the picture are hidden; they come back
when the button is let go.

## Portrait screens

The bar keeps the size of its icons, captions and keys and takes two or more rows when the screen is narrow.
To see it on a landscape monitor, start `WallPlayer.exe --simulate 1080x1920 <files>`. The simulation has
its own settings and can run beside the player.

## Settings

The "Settings" button before "Close" (**Ctrl+,**) opens one window with what is set once:

- the interface language (changes at once);
- whether the guides are shown (also "Guides" in the geometry panel);
- what to do when a second screen is found: ask, move the picture there, stay;
- how long a picture stays on screen;
- the width of the guide lines, 1 to 10 pixels, and their colours: of the dragged corner (yellow at
  first) and of the picture corners (red at first);
- the default folder for media files (without one, the file windows open in the folder used last, shown there);
- see-through or solid control bar and windows;
- ask before closing;
- check at start whether WallPlayer is the default app for video files, and ask (only when it is started
  without a file);
- the default player, described below.

## Default video player

In the settings window tick the file types, then press "Set as default player". It registers WallPlayer for
your user account and opens the Windows "Default apps" page, where you choose it (Windows lets no program do
that itself). The line above the button says which types Windows opens with WallPlayer now.
`WallPlayer.exe --register` does the same registration with videos and playlists, `--unregister` removes it.
Register again after moving the program folder.

## Opening files

"Open", the first button of the bar (**Ctrl+O**), takes videos, pictures and playlists. The chosen files are
added to the playlist and the first of them plays; a playlist chosen on its own replaces the list.

## One screen

**Tab** (or a double click on the picture) shows and hides the control bar. **Esc** closes an open window and, when only the bar is there, hides the bar;
it never leaves full screen.

The playlist and the picture settings are see-through windows: drag them by their header, the place is
remembered. The bar is slightly see-through while the mouse is not on it. Both can be made solid in the settings.

## Two screens

When an extended desktop is found, the program asks whether to move the picture to the other screen.
The picture then fills that screen and a control panel with the playlist, a preview and all settings
stays on the first one.
The line between the preview and the colour and geometry controls can be dragged: lower controls scroll,
and the preview gets the room. The height is remembered.

## Choosing the monitor

The "Screens" button on the bar shows which monitor has the picture. A click opens a list above it (a second click closes it), as
Win+P does: every monitor (up to four) with its name, size, orientation, the main screen and the one with
the picture. **Ctrl+1** to **Ctrl+4** move the picture without the list.

When Windows duplicates the desktop, the monitors count as one screen: the button says "duplicated", the
list names the monitors and "Extend desktop" gives each its own picture again. WallPlayer changes nothing
in Windows unless you press it.

The choice is remembered. If that monitor is unplugged, the picture returns
to the primary one.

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
| Ctrl+O | open files |
| Ctrl+, | settings |
| Ctrl+1 … Ctrl+4 | move the picture to that monitor |
| Tab | show or hide the controls |
| Alt+F4 / Ctrl+Q | close the program (also the "Close" button) |

## Playlist

- Add files or folders with the buttons or by dragging them onto the list or the picture.
- Tick several files to remove or move them together. Without a tick, "Remove from list" takes the
  highlighted ones. Removing never deletes a file from disk.
- Double click plays a file. Drag rows to change the order.
- The file on screen has a green background. Scissors mark a file with In or Out points; the time next to
  them is the length that is played.
- "Save list" writes `.vwplaylist` files (the text format of `.m3u8`); "Load list" also reads `.m3u8` and `.m3u`.

## In and Out points

Press **I** and **O** while a file plays. Only the part between them is played. An Out point set at the
playing position does not interrupt the picture; it counts from the next time the file plays.
Both marks on the position bar can be dragged: the picture stands still and shows the frame under the
mouse. A mark pulled to its end of the bar is removed.

The points are kept per file and written into playlists as `#EXTVLCOPT:start-time` and `stop-time` lines.

## Geometry and keystone

Open the geometry panel with **G**. The yellow guides jump to the corner nearest to the mouse; press
and drag anywhere (on the output, or on the preview of the control panel) and that corner moves as far as
the mouse does. The arrow keys move the chosen corner by 1 pixel, with Shift by 10. The guides can be
switched off.

Red guides mark the four corners of the picture itself. They stand apart from the pinned corners when the
picture does not fill the screen (another shape of the video, scaling). You always drag the yellow one. The
width of the lines is set in the settings.

The panel also shows X and Y of every corner in pixels of the output. They follow the mouse and the
arrows, can be typed in (Enter applies) and each has its own "Reset".

Rotation, mirroring, cropping and the scaling filter are in the same panel. Colour settings are in the
colour panel (**C**). Both are remembered separately for every screen. Every slider, the volume one too, has a
"Reset" button that returns it to the neutral value.

## Where settings are kept

`%APPDATA%\WallPlayer\settings.json` and `playlist.vwplaylist`. Set the `WALLPLAYER_PROFILE` environment variable
to use another folder. Thumbnails are cached in `%LOCALAPPDATA%\WallPlayer\thumbs`.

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

"Horizontal" and "Vertical" under "Shift" move the picture, by up to one width or height of the screen
either way; below zero is left and up. With pinned corners the picture moves on the plane of the wall.

The chain button between two sliders links them. For the scale it is on at first: width and height change
together and keep their proportion. Under "Cropping" it can tie top to bottom and left to right: both then
take the same value.

## Corners

While a corner is held with the mouse, the bar and the windows over the picture are hidden; they come back
when the button is let go.

## Portrait screens

With two screens the control panel has a layout of its own, see [Portrait output](#portrait-output). With one screen
the bar keeps the size of its icons, captions and keys and takes two or more rows when the screen is narrow.
To see it on a landscape monitor, start `WallPlayer.exe --simulate 1080x1920 <files>`. The simulation has
its own settings and can run beside the player.

## Settings

The "Settings" button at the end of the bar (**Ctrl+P**) opens one window with five tabs.

- **General**: the interface language (changes at once), ask before closing (on at first), see-through or solid
  control bar and windows.
- **Playback**: how long a picture stays on screen, when the progress bar turns red, the default folder for media
  files (without one, the file windows open in the folder used last, shown there).
- **Screens and guides**: what to do when a second screen is found (ask, move the picture there, stay), whether
  the guides are shown (also "Guides" in the geometry panel), their width, 1 to 10 pixels, and their colours: of the
  dragged corner (yellow at first) and of the picture corners (red at first).
- **File types**: the default player, described below, and whether the program checks at start that it is the
  default app for video files (only when it is started without a file).
- **Shortcuts**: the keys, described under [Keys](#keys).

## Default video player

In the settings window tick the file types, then press "Set as default player". It registers WallPlayer for
your user account and opens the Windows "Default apps" page, where you choose it (Windows lets no program do
that itself). The line above the button says which types Windows opens with WallPlayer now.
`WallPlayer.exe --register` does the same registration with videos and playlists, `--unregister` removes it.
Register again after moving the program folder.

Files opened with WallPlayer get icons of their own: a sheet with the program's picture and the format written
on it, orange for videos, green for pictures, yellow for playlists. If you chose WallPlayer as the default
before 1.6, press "Set as default player" again and choose it once more to see them.

## Opening files

"Open", the first button of the bar (**L** or **Ctrl+O**), takes videos, pictures and playlists. The chosen files are
added to the playlist and the first of them plays; a playlist chosen on its own replaces the list.

## One screen

**Tab** (or a double click on the picture) shows and hides the control bar. **Esc** closes an open window and, when only the bar is there, hides the bar;
it never leaves full screen.

The playlist and the picture settings are see-through windows: drag them by their header, the place is
remembered. The X in the header closes them, as Esc does. The bar is slightly see-through while the mouse is not on it. Both can be made solid in the settings.

## Two screens

When an extended desktop is found, the program asks whether to move the picture to the other screen.
The picture then fills that screen and a control panel with the playlist, a large preview and all buttons
stays on the first one.
**Colour**, **geometry** and **masks** (C, G, K, or their buttons) open in a window over the preview, with
landscape and portrait screens alike. Drag it by its header anywhere; its place is remembered. The same key, the X
or **Esc** closes it.

Masks are kept for every screen. When the picture goes to a screen that has none yet, the program asks whether to
copy the masks of the previous screen to it.

### Portrait output

When the output screen is portrait (higher than wide), the panel changes by itself:

- **Left**: the playlist.
- **Middle**: the preview, almost as high as the window. Under it the position bar with the In and Out points, mute
  and volume; on a narrow window the volume takes a second row.
- **Right**: the time played and the time left, then all buttons in one column. "Close" and "Settings" are at the
  bottom, away from the buttons used during a show.
- **Colour, geometry and masks** open in the same floating window as with a landscape screen. On a Full HD
  screen it fits beside the preview, on a smaller one it covers a part of it.

Turn the screen in Windows (Settings, Display, Display orientation), not with "Rotate 90°" in the geometry: that one
turns the picture only. The panel follows at once, also while a file plays. A landscape film on a portrait screen
leaves black bars; "Fit: fill" in the geometry fills the screen and cuts the sides.

Pictures of this layout are in the [README](https://github.com/studiokrause/wallplayer#portrait-projection). To try it
without a portrait screen, use two monitors and start `WallPlayer.exe --simulate 600x1060 --screen 1 <files>`
(screens are counted from 0; choose a height that the second monitor has).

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

The letters follow Winamp, except that Space plays and pauses. These are the keys at first:

| Key | Action |
|---|---|
| Space | play / pause |
| V | stop |
| Z / B | previous / next file (also Page Up / Page Down) |
| Enter | play the file highlighted on the playlist; without one, play or go on |
| Left / Right | back / forward 5 seconds |
| R | loop: list, file, off |
| Up / Down | louder / quieter |
| M | mute |
| I | set the In point of the playing file |
| O | set the Out point |
| X | remove In and Out |
| P | playlist |
| Ins / Shift+Ins | add files / a folder while the playlist is open |
| C | colour panel |
| G | geometry panel |
| K | masks panel |
| Ctrl+D | duplicate the selected masks (in the masks panel) |
| Ctrl+G / Ctrl+Shift+G | group / ungroup the selected masks |
| F2 | rename the selected mask |
| T | test card, grid, video |
| D | blackout |
| Ctrl+Z / Ctrl+Y | undo / redo colour and geometry, or masks while their tab is open |
| F / F11 | full screen or a window (also in the "Screens" list) |
| L / Ctrl+O | open files |
| Shift+L | add a folder |
| Ctrl+P / Ctrl+, | settings |
| Ctrl+1 … Ctrl+4 | move the picture to that monitor |
| Tab | show or hide the controls |
| Alt+F4 / Ctrl+Q | close the program (also the "Close" button) |

To change a key, open the "Shortcuts" tab of the settings, click the key and press the new one. Every action can have
two. **Delete** leaves the action without that key, **Esc** changes nothing. If another action has the key, the
program says which; press it again to take it over. "Default keys" brings all of them back. The buttons always show
the keys that work now. Esc, Ins, Shift+Ins and Delete cannot be changed.

## Playlist

- Add files or folders with the buttons, with **Ins** (files) and **Shift+Ins** (a folder) while the list is
  open, or by dragging them onto the list or the picture.
- Tick several files to remove or move them together. Without a tick, "Remove ticked" takes the
  highlighted ones; the number is on the button. Removing never deletes a file from disk.
- Double click plays a file. Drag rows to change the order.
- The file on screen has a green background and a line that shows how much of it has been played. Near the end
  that line and the position bar turn red: 10 seconds before it, or as set in the settings (0: never). An Out
  point counts as the end.
- Above the list are the number of files and the time they play in total; pictures count with the time set
  for them.
- Scissors mark a file with In or Out points; the time next to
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
"Reset" button that returns it to the neutral value; it is orange while the value differs from that. Dragged
with the right mouse button, a slider moves ten times slower and does not jump to the mouse.

## Masks

Masks black out parts of the output: a window that must stay dark, the sky above a roof, the edge of a screen. Open
them with **K** or the "Masks" button; they are the third tab beside colour and geometry.

![The masks tab](screenshots/masks.jpg)

**Shapes.** "+ Rectangle" and "+ Ellipse" put a shape in the middle of the screen. "Draw" makes a polygon: click
point after point and close it on the first point, with a double click or with Enter. "+ SVG…" reads rectangles,
circles, ellipses, polygons and paths from an SVG file; curves become short straight lines. An SVG with several
shapes comes in as a group named after the file. "+ Image…" takes a PNG or JPG as a mask and asks which part of
it says how much of the picture is seen: the transparency (for a PNG with alpha) or the red, green or blue
channel (for a black and white picture). White shows the picture; "Invert" turns that round.

**Covers and Shows.** A shape either covers the picture ("Covers", black where it is) or brings it back
("Shows"), also inside the shapes under it. The list at the right is the order of the layers: the top one wins.
When there are only shapes that show, the picture is seen only inside them. "Soft edge" fades the border of a
shape over a number of pixels of the output.

**Editing.** With "Select", drag a shape to move it and its handles to change its size (Shift keeps the
proportions). The round handle above it turns it, with Shift in steps of 15°. The arrow keys move the chosen shapes
by one pixel, with Shift by ten. "Points" (or a double click on a shape) lets you drag its points; a double click on
an edge adds a point, a double click on a point or Delete removes it. A rectangle or an ellipse becomes a polygon
when its points are edited or it is turned.

**Snap.** While "Snap" is on, the edges and the middle of the screen, the edges and middles of the other shapes and
their points pull what is dragged; a dashed line shows what it snapped to. Hold Alt to place it freely.

**Several shapes.** Ctrl+click adds or takes away one shape, also one of a group; Shift+click adds or takes away a
whole group. In the list Ctrl and Shift work as usual. The chosen shapes move, scale and turn together. "Group"
(**Ctrl+G**) keeps them together under one name; a click on one of them then chooses the whole group. "Ungroup"
(**Ctrl+Shift+G**) parts them. "Duplicate" (**Ctrl+D**) copies the chosen shapes, "Rename" (**F2**) or a double click
in the list names them, and "Delete" removes them, after a question when there are several. The tick in the list hides
a shape without deleting it. The right mouse button, on the drawing or in the list, opens all of this in a menu, with
turns by 90° and by any angle.

**The view.** The drawing shows the screen with half a screen of room on every side, so masks can reach beyond the
edge. The wheel zooms, the right or middle button (or a drag on an empty place) moves the view, "Fit" shows the
whole of it again.

**What the output shows.** At the top of the tab:

- **Off**: the whole picture, the masks are ignored.
- **On**: for the show, black where the masks cover.
- **Outlines**: for setting up, the whole picture with the outlines of the shapes, in a colour of your choice and
  2, 5 or 10 pixels wide.
- **See-through**: for setting up, the covered parts are only darker; the slider sets how dark.

**Follow the geometry.** On at first: the masks move with the corner pin, scale, shift, rotation and mirroring, so
they stay on the same part of the picture. Off, they stay on the pixels of the output.

**Undo and presets.** **Ctrl+Z** and **Ctrl+Y** undo and redo the last 20 changes of the masks while their tab is
open. "Save…" keeps the whole set of masks as a preset, as for colour and geometry.

## Undo

**Ctrl+Z** takes back the last change of colour or geometry, **Ctrl+Y** makes it again; the arrows beside the
tabs do the same. One drag of the mouse is one step. Up to 100 steps are kept until the program closes or the
picture moves to another monitor.

## Presets

The first row of the colour tab and of the geometry tab keeps settings under a name. "Save…" adds one, a click
uses it, the cross beside it deletes it after a question, and the right mouse button updates or renames it. The
one in use is orange, and the tooltip lists its values. Colour and geometry are independent. A geometry preset
holds everything in that tab but the guides. Presets count for every screen.

## Test card

"Test card" (**T**) on the bar shows a grid in place of the picture, pressed again a colour chart, and once more the
video. It stays until it is switched off, also when the windows are closed.

The grid covers exactly the area of the playing file and follows its geometry, so what fits the wall with the
grid fits with the video. The numbers are those of the pinned corners.

The colour chart goes through the colour settings. From the top: eleven steps of grey with their values and a
smooth ramp, the same steps of red, green and blue, pure colours and two skin tones with their RGB values. In
the two fields at the bottom every square should be told from its ground: raise the black point only as long
as the darkest ones stay visible, and lower the white point only as long as the lightest ones do.

## Blackout

"Blackout" (**D**) fades the output to black in half a second, and back. Playback and sound go on.

## Where settings are kept

`%APPDATA%\WallPlayer\settings.json` and `playlist.vwplaylist`. Set the `WALLPLAYER_PROFILE` environment variable
to use another folder. Thumbnails are cached in `%LOCALAPPDATA%\WallPlayer\thumbs`.

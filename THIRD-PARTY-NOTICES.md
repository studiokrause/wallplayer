# Third-party components

| Component | Use | Licence | Source |
|---|---|---|---|
| mpv / libmpv (with FFmpeg and other libraries) | decoding, audio, thumbnails | GPL | https://github.com/mpv-player/mpv |
| libmpv Windows build by shinchiro, `20261210-git-afd386480c` | binary used by the build | GPL | https://github.com/shinchiro/mpv-winbuild-cmake |
| Qt 6.10 | user interface | LGPL-3.0 / GPL | https://www.qt.io |

These components are not stored in this repository. `scripts/get-mpv.ps1` downloads the pinned libmpv package
and checks its SHA-256. The release package carries the licence texts in `licenses\` and, for Qt, the list of
its parts (`licenses\qt`). Qt is used as unchanged libraries that can be replaced by other builds of the same
version. The package also holds the Microsoft Visual C++ runtime libraries.

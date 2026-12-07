# loguassu

Minimalist X11 window manager inspired by Plan 9 (`rio` / `lola`), forked from iguassu.

![screenshot](preview.png)

## Controls
- **Left Click (root)**: App menu
- **Middle Click (root)**: Window list
- **Right Click (root)**: Actions (`New`, `Shape`, `Move`, `Delete`, `Hide`, `Exit`)
- `Mod4 + f` / `r` / `a`: Fullscreen / Reshape / Redraw

## Build
```sh
make
doas make install
```
Copy `config.def.h` to `config.h` to customize colors, borders (`OUTER_BORDER`), close button (`CLOSE_BUTTON`), fonts, and apps.

# loguassu

A fork of [iguassu](https://github.com) styled after **Plan 9 / 9front (`lola` / `rio`)** with double borders, integrated titlebars, close buttons, proper X11 reparenting and other functions.

![loguassu](image.png)


## Features
- **9front / `lola` aesthetics:** double-bordered frames (`#558888` / `#eaffff`) with flush titlebars and clickable `x` close buttons.
- **Full X11 reparenting:** wraps clients cleanly into custom frames, supporting modern apps (Firefox, Telegram) alongside Plan 9 utilities (`plan9port`).
- **Included rice extras (`extras/`):**
  - `extras/st/config.h` — monochrome `#405355` on `#eaffff` palette for `st` with `Terminus` pixel font.
  - `extras/bin/gf` — Glenda fetch script written in Plan 9 `rc`.
  - `extras/xinitrc` — minimal X11 startup setup (`xsetroot -solid "#405355"`, `xclock`, `loguassu`).

## Build & Install
```sh
make
doas install -Dm755 iguassu /usr/local/bin/iguassu
```

## Warning
Loguassu was made with AI and named 'iguassu' in system

# Bounce Tales DS

A native Nintendo DS port of **Bounce Tales** (2011, Nokia), written in C/C++ with BlocksDS.

This project is **based on decompilation** of the original Nokia JAR game:
[Bounce Tales decompilation](https://github.com/HelloOO7/BounceTales).

It is a native ARM9 port and does not use a Java ME emulator or runtime.

## Screenshots

![Bounce Tales DS - first location](screenshots/first-location.png)

## Download

Download the compiled ROM from the [Releases](https://github.com/MapDex/BounceTalesDS/releases/latest) page:

- [`BounceTalesDS.nds`](https://github.com/MapDex/BounceTalesDS/releases/latest)

## Controls

| Nintendo DS input | Game function |
| --- | --- |
| **D-Pad Left / Right** | Move left / move right; navigate menus and level select |
| **D-Pad Up** | Jump; aim cannon up; navigate menus up |
| **D-Pad Down** | Aim cannon down; navigate menus down |
| **A** | Jump; middle softkey (confirm/select) |
| **Y** | Jump; fire cannon (numeric key 5) |
| **B** or **START** | Right softkey (pause in gameplay, back/right menu action) |
| **X** | Star key (`*`): change ball form |
| **L** or **SELECT** | Left softkey (left menu action) |
| **Touchscreen left half** | Move left |
| **Touchscreen right half** | Move right |
| **Double-tap touchscreen** | Jump / middle softkey |

The bottom screen is split into two transparent touch zones: left half for left, right half for right.

## Building

Requirements:

- [BlocksDS](https://github.com/blocksds/core) toolchain
- `make`

Build from the project directory:

```sh
make -j8
```

The output ROM is `BounceTalesDS.nds`.

## Project Structure

- `source/` — native C/C++ game implementation
- `source_gen/` — generated tables and font data
- `nitrofs/` — game resources, levels, and audio
- `tools/` — asset and table generation scripts
- `Makefile` — BlocksDS build configuration

## Credits

- Based on the [Bounce Tales decompilation](https://github.com/HelloOO7/BounceTales) of the original Nokia game.
- Nintendo DS port and implementation by **MapDex**.
- Built with [BlocksDS](https://github.com/blocksds/core).

**Bounce Tales** and its original assets are the property of their respective rights holders. This is a fan-made preservation/port project.

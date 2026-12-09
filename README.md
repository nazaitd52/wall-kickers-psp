# Wall Kickers PSP

A homebrew prototype for PSP (including PSP Street / E1008), built with the official PSPSDK toolchain.

## Current prototype
- 480x272 PSP display
- 2D wall-jump movement prototype
- X to jump away from the current wall
- Left / Right to steer
- Start to restart the run
- Simple original placeholder graphics (not ripped game assets)

## Build
Install PSPSDK and run:

```sh
make
```

This produces `EBOOT.PBP` in the project directory. Copy the resulting `wallkickers` folder to:

```
/PSP/GAME/wallkickers/EBOOT.PBP
```

Then launch it from Game > Memory Stick.

## Status
Early playable prototype. This is not yet a complete recreation: character selection, scoring, obstacles, menus, sound, and save data are planned for later iterations.

## Controls
- **X** — jump off the wall
- **Left / Right** — steer
- **Start** — restart

# Wall Kickers PSP

An early PSP homebrew prototype inspired by the wall-jumping arcade gameplay of Wall Kickers. Target device includes PSP Street / E1008.

## Current prototype
- 480x272 rendering through PSP GU
- Title screen and start prompt (press X or Start)
- Wall-to-wall jumping
- Left / Right steering
- Score counter and session best
- Pause screen (Start)
- Game-over screen and quick restart (X or Start)
- Original placeholder character and background graphics

## Build
Requires the PSPSDK toolchain. From the project root:

```sh
make
```

The intended output is `EBOOT.PBP`. Copy it to:

```
/PSP/GAME/wallkickers/EBOOT.PBP
```

Then launch it from Game > Memory Stick.

## Controls
- **X** — jump away from the wall / start / retry
- **Left / Right** — steer while airborne
- **Start** — pause or resume; start or retry from menu screens

## Development status
Prototype source is committed, but it has not yet been compiled or tested on PSP hardware. This is not a complete recreation. Animated character sprites, authentic level art, obstacles, sound, persistent save data, and further gameplay tuning remain to be implemented.
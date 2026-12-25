# Optional trigger booster (experimental)

**You do not need this.** The normal setup in the main README passes the game's
own rumble values through unchanged. This extra multiplies the two trigger
values for people who find them too weak. The grips are never changed.

Before using it:

- It was tested on one PC, with one controller (GameSir G7 Pro, `3537:109c`)
  and one game (Forza Horizon 6).
- It loads only in Wine's controller process (`winedevice.exe`), not in the
  game's process. Even so, **nobody can promise how a game's cheat detection
  treats it.** FH6 is an online game; using this is your own risk.
- Stronger vibration is more work for the motors; long-term effects are untested.

## How it works

Wine looks up `libSDL2-2.0.so.0` by name. `LD_LIBRARY_PATH` makes it find this
small stand-in first. It provides one function, `SDL_JoystickRumbleTriggers`,
and depends on the real SDL2 for everything else. Nothing is preloaded or
hooked. It needs a Proton build that uses the host's SDL2, like
`proton-cachyos-native`.

## Build, test, install

```bash
cd extras/trigger-boost
make
make test       # stub library only: no controller, no Wine
make install    # to ~/.local/lib/g7-trigger-boost, no root
```

The real library is expected at `/usr/lib/libSDL2-2.0.so.0` (Arch/CachyOS).
Elsewhere, pass its full path: `make install REAL=/path/to/libSDL2-2.0.so.0`.

## Launch options

This replaces the normal FH6 launch options:

```text
G7_TRIGGER_GAIN=2.0 LD_LIBRARY_PATH="$HOME/.local/lib/g7-trigger-boost:$LD_LIBRARY_PATH" SDL_HIDAPI_LIBUSB=1 SDL_HIDAPI_LIBUSB_WHITELIST=0 SDL_JOYSTICK_HIDAPI=1 SDL_JOYSTICK_HIDAPI_XBOX=1 SDL_JOYSTICK_HIDAPI_XBOX_ONE=1 SDL_JOYSTICK_HIDAPI_GIP=1 SDL_JOYSTICK_HIDAPI_GIP_RESET_FOR_METADATA=0 %command%
```

| Variable | Meaning |
|---|---|
| `G7_TRIGGER_GAIN` | 1 to 20. Default 1: no change |
| `G7_TRIGGER_LOG` | Optional log file, replaced at each game start |
| `G7_TRIGGER_LOG_KB` | Log size limit, default 4096 |

**Clipping:** this is plain multiplication. Every game value above `100 / gain`
percent is sent as 100% and feels the same. At gain 2 that is everything above
50%, so strong brake effects lose their differences.

## Measured in FH6 at gain 2

Values in percent, counted over logged *changes* of nonzero values, not over
time. One driver, one short session.

| Trigger | Changes | Game: median / 95th / max | Sent: median / 95th / max | Sent at 100% |
|---|---:|---|---|---:|
| Left (brake) | 562 | 15.4 / 66.3 / 74.7 | 30.9 / 100 / 100 | 90 (16%) |
| Right (throttle) | 393 | 20.1 / 33.7 / 37.9 | 40.2 / 67.5 / 75.8 | 0 |

## What was tested

The version used in the game had a default gain of 2 and an unused minimum
setting. The version here has the same scaling and loading method, with default
gain 1 and no minimum; it has passed the stub tests but has not itself been run
in a game. In the game test the library path was written out in full instead of
using `$HOME`.

## Remove

Restore the [normal launch options](../../steam/forza-horizon-6.txt), close the
game, then run `make uninstall`.

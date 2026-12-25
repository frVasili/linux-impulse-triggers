# GameSir G7 Pro Tri-Mode over its 2.4 GHz dongle

Tested on 2026-12-25 with one controller and one PC.

## Result

With the dongle in Xbox mode (`3537:109c`), SDL's direct GIP backend drives all
four motors separately. A person holding the controller confirmed each one:
left grip, right grip, left trigger, right trigger. Forza Horizon 6 then ran
with the controller on the same direct GIP path, and its trigger effects were
felt while driving.

## USB modes seen

| ID | Mode | What was observed |
|---|---|---|
| `3537:1022` | HID | How the dongle arrived. SDL and evdev reported no rumble capability |
| `3537:109c` | Xbox/GIP (`ff/47/d0`) | Four-motor rumble works |
| `3537:0575` | "Xbox 360 Controller for Windows" | Seen briefly while connecting and docking; not tested |

To go from `1022` to `109c`, SHARE+MENU was held until the controller
reconnected. The meaning of the IDs and this mode switch come from the
[Deadband](https://github.com/broroeror/deadband) project, which also says that
the switch resets the active profile's button remaps and Shift layer.

Raw USB access came from `scripts/install-udev-rule.sh 3537 109c`; the same rule
is in `udev/70-xbox-gip-3537-109c.rules`. Here it took effect without replugging.

## Versions

- Kernel: `7.4.0-2-cachyos-eac`
- SDL 3.4.22, sdl2-compat 2.32.76, libusb 1.0.30
- Proton: `proton-cachyos-native` 11.0-20261204, Steam Input disabled
- Forza Horizon 6 (AppID `2483190`), build 26910878
- Launch options: [`steam/forza-horizon-6.txt`](../steam/forza-horizon-6.txt)

## Evidence

- `g7-pulse` opened the controller through a USB interface path, not
  `/dev/input`, and SDL reported grip and trigger rumble.
- In the first session, pulses of 0.4 s at 40% were felt only in the motor that
  was addressed, for all four motors.
- While FH6 ran, Wine's controller process held the USB device through
  SDL2, SDL3 and libusb.

The first session used an earlier build of `g7-pulse` that also had an unused
experimental HID mode. The published version, without that mode, was run on the
controller later the same day, again at 40% for 0.4 s:

- Left trigger three times and right trigger once: both confirmed by hand.
- Left grip once: felt more like the middle of the controller than the left.
- Right grip twice: felt on the right side, but the number of pulses was not
  clearly counted.

All pulses and stops were accepted without errors. The clear left/right grip
confirmation therefore comes from the first session.

## Docking

Tested once, with the controller in Xbox mode. When it was put on its charging
base, the dongle briefly appeared as `3537:0575` and then left USB. It came back
by itself as `3537:109c` at about the time the controller was picked up, with no
button press. The udev rule applied again on its own.

## Still unknown

- Whether `109c` survives switching the controller off by hand, unplugging the
  dongle, or rebooting the PC, and whether docking always behaves as above. If
  rumble disappears, check `lsusb` first.
- Other G7 Pro editions, other USB IDs, the wired connection and Bluetooth.
- Long sessions, other games, other distributions and other Proton builds.
- What the other onboard profile settings do to rumble strength.

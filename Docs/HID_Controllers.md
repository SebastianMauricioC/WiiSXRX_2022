# USB (HID) controllers

WiiStation reads USB controllers plugged into the Wii/Wii U the same way
[Nintendont](https://github.com/FIX94/Nintendont) does: through IOS58's
`/dev/usb/hid` (v5) interface. Requires IOS58, like Nintendont.

## Out of the box

Every controller listed below works with **no files on the SD/USB**: its
configuration is compiled into WiiStation (`HidController/HID_controllers.h`).
Plug it in, and it shows up as an input in *Configure Input* (in automatic mode
it is assigned like any other pad).

| VID_PID | Controller |
|---|---|
| 054C_0268 | Sony DualShock 3 |
| 054C_05C4 / 054C_09CC | Sony DualShock 4 (v1 / v2), 8BitDo pads in PS4 mode |
| 054C_0CE6 / 054C_0DF2 | Sony DualSense / DualSense Edge |
| 054C_05C5 | CronusMax (Xbox 360 adapter) |
| 057E_0337 | Nintendo Wii U GameCube adapter (**4 ports = 4 pads**) |
| 0079_1846 | Generic GameCube adapter |
| 0079_1800 | Mayflash Wii U Pro controller adapter |
| 0925_03E8, 1D79_0301 | Mayflash Classic Controller adapters |
| 0926_2526 | Mayflash 3-in-1 Magic Joy Box |
| 0925_8866 | PSX/PS2 to USB splitter (**2 pads**) |
| 2006_0118, 7701_0003 | Trio Linker |
| 0810_0001 | PS2 to USB adapter |
| 046D_C216 / C218 / C219 | Logitech F310 / RumblePad 2, F510 / Cordless RumblePad 2 |
| 045E_001B / 0038 | Microsoft SideWinder |
| 044F_B303 / B315 / D007 | Thrustmaster |
| 0E6F_0185, 0079_181C | Switch wired pads |
| 20D6_CA6D, 1A34_0836 | PowerA / Afterglow PS3 pads |
| 0F0D_0011, 0F0D_00AA, 0C12_0EF9, 2C22_2000 | Hori, Brook, Qanba arcade sticks |
| ... | see `Gamecube/release/controllers` for the full list (43 devices) |

## Overriding or adding a controller

WiiStation looks for a configuration file in this order and uses the first one
whose `VID=`/`PID=` match the device:

1. `sd:/wiisxrx/controllers/VID_PID.ini`, then `usb:/...`
2. `sd:/controllers/VID_PID.ini`, then `usb:/...` (Nintendont's folder)
3. `sd:/controller.ini` (or `controller.ini.ini`), then `usb:/...` (Nintendont's single file)
4. the built-in table

So if you already have a `controllers` folder from Nintendont, WiiStation uses it
as is. A file for another controller is skipped instead of disabling the pad.

### File formats

Both formats are accepted, even mixed in one file.

**WiiStation** (`Gamecube/release/controllers/*.ini`): PlayStation names.

| Key | PSX button (default mapping) |
|---|---|
| `KeyA` / `KeyB` / `KeyX` / `KeyY` | Square / Cross / Circle / Triangle |
| `KeyL1` / `KeyR1` / `KeyL2` / `KeyR2` | L1 / R1 / L2 / R2 |
| `KeyStart` / `KeySelect` | Start / Select |
| `KeyLeft` / `KeyDown` / `KeyRight` / `KeyUp` | D-pad |

**Nintendont**: GameCube names, mapped by position like a real GameCube pad:
`B`=Square, `A`=Cross, `X`=Circle, `Y`=Triangle, `Z`=R1, `L`=L2, `R`=R2,
`S`=Start. A GameCube pad has no L1 or Select, so add `KeyL1=` and `KeySelect=`
lines to a Nintendont file if your controller has those buttons.

Common keys (same meaning in both): `VID`, `PID`, `Polltype`, `DPAD`,
`DigitalLR`, `MultiIn`, `MultiInValue`, `RightUp`/`DownRight`/`DownLeft`/`UpLeft`,
`StickX`/`StickY`/`CStickX`/`CStickY` (`offset,deadzone,radius`), `LAnalog`,
`RAnalog`, `Rumble*`. Values are `byte offset,bit mask` in hexadecimal.
See Nintendont's
[guide](https://gbatemp.net/threads/nintendont-custom-controller-configuration-file.633068/)
and use `HID_Test.dol` to find the offsets of a new controller.

### Multi-controller adapters

`MultiIn` works as in Nintendont:

- `MultiIn=1`: only packets whose first byte is `MultiInValue`.
- `MultiIn=2`: the first byte is the controller number.
- `MultiIn=3`: all controllers in one packet, `MultiInValue` bytes each
  (Wii U GameCube adapter).
- `MultiIn=4`: one packet per controller, first byte = number from 1,
  `MultiInValue` = number of pads (PSX/PS2 splitters).

Each pad of an adapter is a separate input: pick HID port 1-4 in
*Configure Input* (automatic mode uses the ports with a controller plugged in).
Rumble is per port on the Wii U GameCube adapter.

## For developers

- `HidController/HIDConfig.c` parses both formats and holds the built-in table.
- `HidController/HID_controllers.h` is generated from
  `Gamecube/release/controllers`:

  ```
  python HidController/tools/hid_ini_tool.py header --out HidController/HID_controllers.h Gamecube/release/controllers
  ```

- Convert Nintendont files to the WiiStation format (existing files are kept):

  ```
  python HidController/tools/hid_ini_tool.py convert --out Gamecube/release/controllers path/to/Nintendont/controllerconfigs
  ```

- Host test (checks that every shipped file matches its built-in entry):

  ```
  gcc -DHID_CONFIG_HOST_TEST -IHidController -o test_hid_config host_tests/test_hid_config.c HidController/HIDConfig.c
  ./test_hid_config Gamecube/release/controllers [path/to/Nintendont/controllerconfigs]
  ```

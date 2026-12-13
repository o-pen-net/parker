# Parker

Parker is a 3D-printed garage for 1:64 model cars, with a little life of its own. Touch the pad on the back
wall and five numbered doors open one after another like a wave, each bay lighting up in its own colour. The two
small screens on the billboard are its eyes: half asleep while everything is shut, wide open the moment a door moves.

<p align="center">
  <img src="docs/parker_day.jpg" width="400" alt="Parker with its doors open">
  <img src="docs/parker_night.jpg" width="400" alt="Parker at night with its bays lit">
</p>
<p align="center">
  <img src="docs/screens_cow.gif" width="400" alt="The cow walks onto the two screens">
  <img src="docs/screens_pony.gif" width="400" alt="The pony gallops across the two screens with a wheel">
</p>
<p align="center">
  <img src="docs/screens_clock.gif" width="400" alt="The clock on the two screens: the hour turns and a little car tows it in">
  <img src="docs/screens_weather_rain.gif" width="400" alt="The weather on the two screens: a pigeon under an umbrella in the rain, 4 degrees">
</p>

It plays games with the cars, puts on music shows with its doors, lights and eyes, tells the time, knows the weather
and says good night. Two touch pads work the doors and the star gate. Everything else is on a page Parker serves to
your phone over Wi-Fi; there's no app and no account.

## What it runs on

| | |
|---|---|
| Board | ESP32-S3 with two USB-C sockets, module N16R8 (16 MB flash, 8 MB PSRAM), 2 x 22 pins, about 63.5 x 28 mm; not Espressif's own DevKitC-1, which is a different size |
| Doors and star gate | 2 MG90S servos |
| Lights | WS2812B strip, 22 LEDs in four pieces |
| Eyes | 2 SSD1306 OLED screens, 0.96 inch |
| Touch pads | 2 TTP223 modules |
| Sound | INMP441 microphone, MAX98357A amplifier, 40 mm speaker |
| Power | 5 V over USB, 3 A or more |

The [wiring guide](docs/wiring_guide.pdf) shows every connection, one wire per step, and the pins are listed in
[docs/](docs/README.md). The printed parts and the assembly manual are published with the model on MakerWorld.

## Installing

> **Not yet installed on hardware.** The new microphone switch, setup password, workshop lock and update code
> still need tests on a real Parker. See [docs/](docs/README.md#state-of-this-build).

Download `parker-1.0.0.bin` from the [first release, v1.0.0](https://github.com/o-pen-net/parker/releases/tag/v1.0.0).
It holds the program and the songs. Check its SHA-256 against the release notes before installing. To build
it yourself, see [tools/](tools/README.md).

Open the [Espressif web flasher](https://espressif.github.io/esptool-js/) in Chrome or Edge, plug the board's left
USB-C socket into your computer and click **Connect**. Set the address to **0x0**, choose the file and click **Program**.
If it won't connect, hold BOOT, tap RESET, let go of BOOT and try again.

A normal reinstall keeps settings, including Wi-Fi, the setup password, the weather place and the microphone
switch. An older development build may need Wi-Fi setup once on upgrade.

**Giving Parker to someone else?** Choose **Erase everything first** in the
[Parker installer](https://o-pen.net/parker/install/) and install the public release. Leave setup to the new owner.

## First start

1. Plug in the board. On a complete garage the doors and star gate close and the bays light up. On a bare board,
   open a USB serial monitor on the left socket at 115200 baud. Keep the log private.
2. If Parker can't join your Wi-Fi, after about 90 seconds the eyes and the USB serial log show **Parker** and
   a 12-character password made just for this garage. Join that network on your phone with that password.
3. On the page that opens, choose your home Wi-Fi (2.4 GHz) and enter its password. Try `http://192.168.4.1/`
   if the page doesn't open. Then rejoin your home Wi-Fi.

Open **http://parker.local/** for the controls. Under **Play**, choose **Animals and fruits** for the picture grid.
If the name fails, use the board's IP address. Parker refuses router names such as `parker.lan`.
See [Using Parker](docs/README.md) for what changed since the [illustrated guide](docs/user_guide.pdf).

## The workshop and the microphone

**Hold both pads together for 5 seconds** to unlock the workshop. Look for an open padlock and **OPEN** on the
eyes. The workshop locks again after 10 minutes or on restart. Unlock it to send a program or song pack over
Wi-Fi, tune the motors, run the door test, set or clear the weather place, or turn the microphone on.

The microphone starts **off** on a new garage so you choose when Parker first listens. For **Borrow my engine**,
unlock at the garage and turn **Microphone** on under **Sound**. A dot on the eyes shows when it runs. Anyone
with the page can switch it off at any time. Off stops the microphone driver. The part stays powered. Parker
remembers your choice through power cuts and updates. Microphone audio stays on the board. While the
microphone is on, anyone on your network can see the sound level.

Use a home network you trust. Anyone on it can play, including moving the doors. While unlocked,
**everyone on that network** can change protected settings and send songs. Firmware updates also need
the current update code. Someone at the garage can hold the pads or replace the program over USB.

## Updates over Wi-Fi

Download `parker-1.0.0-update.bin` and check its SHA-256 against the release. Hold both pads for 5 seconds.
Each unlock gives you a new 8-character code under **OPEN** on the eyes and in the USB serial log.
It expires when the workshop locks. Replace `CODE` below with that code. Run this in the download folder
with ESPHome 2026.11.0, or see [the Docker instructions](tools/README.md#updates-over-wi-fi).

    esphome upload --device parker.local --file parker-1.0.0-update.bin --ota-password CODE

Leave Parker powered for at least a minute after the update.

## More

| | |
|---|---|
| [docs/](docs/README.md) | using Parker: the control page, the start-up light, pins and power, the microphone |
| [tools/](tools/README.md) | building it yourself, updates over Wi-Fi, the song pack, previews on the PC |
| [sounds-src/](sounds-src/README.md) | changing the music and the shows |
| [include/](include/README.md) | how the firmware is organised |
| [tests/](tests/README.md) | the tests |

## Licence

Parker's own code, control page and pictures are [MIT](LICENSE). The firmware file as a whole is [GPL 3](COPYING)
because it includes ESPHome. See [THIRD_PARTY.md](THIRD_PARTY.md) for the corresponding source and sound credits.

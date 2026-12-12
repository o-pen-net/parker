# Parker

Parker is a toy garage for 1:64 cars: a 3D-printed garage with a little life of its own. Touch the pad on the back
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

> **Not yet installed on hardware.** This build compiles and passes its tests on a computer, but it has not been
> installed on a Parker yet. Treat the first install as a test: watch the start-up light, the doors and the gate, and
> the eyes. See [docs/](docs/README.md#state-of-this-build).

Download `parker-<version>.bin` from the [latest release](../../releases/latest), open the
[Espressif web flasher](https://espressif.github.io/esptool-js/) in Chrome or Edge, plug the board's left USB-C
socket into your computer and click **Connect**. Set the address to **0x0**, choose the file and click **Program**.
If it won't connect, hold BOOT, tap RESET, let go of BOOT and try again.

That one file holds the program and the songs. There is no release yet: until the first one, build the file yourself
with `build.sh`, see [tools/](tools/README.md).

## First start

1. Plug in the power. The doors and the star gate close and a light runs along the bays.
2. Parker doesn't know your Wi-Fi yet, so after about a minute and a half it opens its own: **Parker**. Join it
   with your phone. A page opens where you pick your home Wi-Fi (2.4 GHz) and type its password.
3. Parker restarts and joins your Wi-Fi.

Its page is then at **http://parker.local/**: doors, lights, music shows, games, the eyes, and a page for small hands
at `http://parker.local/#kids`. Type your town on the Workshop tab and Parker knows your weather and your time zone.
The [user guide](docs/user_guide.pdf) goes through all of it.

## Keep it on a network you trust

Parker is made for a home network you trust. Its control page and its updates over Wi-Fi have no password: anyone on
the same network can open the page, move the doors and the gate, change settings, send a new program or song pack,
and switch on the microphone test stream (the raw microphone sound on TCP port 7777; it is off at every start). While
Parker cannot reach your Wi-Fi it opens its own open network, **Parker**, and anyone nearby can join it. Keep Parker on
your own home Wi-Fi, not on a shared or guest network. An update password is described in [tools/](tools/README.md);
it does not protect the control page.

## More

| | |
|---|---|
| [docs/](docs/README.md) | using Parker: the control page, the start-up light, pins and power, the microphone |
| [tools/](tools/README.md) | building it yourself, updates over Wi-Fi, the song pack, previews on the PC |
| [sounds-src/](sounds-src/README.md) | changing the music and the shows |
| [include/](include/README.md) | how the firmware is organised |
| [tests/](tests/README.md) | the tests |

## Licence

MIT for the code, the control page and the pictures, see [LICENSE](LICENSE). The sounds and tunes come from
elsewhere, and ESPHome, which Parker is built on, has its own licence: see [THIRD_PARTY.md](THIRD_PARTY.md).

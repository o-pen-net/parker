# Using Parker

The [user guide](user_guide.pdf) goes through first start, every tab of the control page and the common problems,
with pictures. The [wiring guide](wiring_guide.pdf) builds the electronics one wire per step. This page is the short
version for people who build the firmware.

## The two touch pads

- **Tap the triangle pad:** the five doors open as a wave, and close again.
- **Tap the star pad:** the star gate lifts or comes down.
- **Hold either pad for 3 seconds:** everything opens. If anything is open, everything closes.

## The control page

<p>
  <img src="page_play.png" width="230" alt="The Play tab">
  <img src="page_kids.png" width="230" alt="The page for small hands">
  <img src="page_lights.png" width="230" alt="The Lights tab">
</p>

Open `http://parker.local/` in a browser on the same Wi-Fi. If the name does not open, use the address your router
gave the board.

| Tab | What is there |
|---|---|
| Play | doors, star gate, all lights, music shows, the games and Good night |
| Lights | each of the four strips: colour, brightness, effect; scenes over all 22 LEDs as one line |
| Sound | the songs, the volume, what the eyes show, the microphone switch |
| Workshop | door and gate travel and speed, a door test, the weather place, the time zone, readings from the board |

`http://parker.local/#kids` is the page for small hands: 36 big pictures of animals and fruits to tap. The page
itself offers nothing else until a grown-up holds the corner button, but it is not a lock: the browser's own controls
(back, the address bar, switching apps) still work.

The page is stored on the board (`web/app.js`, `web/app.css`) and talks to it by entity name, so renaming an entity
in `parker.yaml` needs the same change in `web/app.js`.

## Clock and weather on the screens

<p>
  <img src="screens_clock.gif" width="400" alt="The clock: hours on the left screen, minutes on the right">
</p>
<p>
  <img src="screens_weather_sun.gif" width="400" alt="Weather by day: sun, a cloud and 14 degrees">
  <img src="screens_weather_rain.gif" width="400" alt="Weather at night: rain and 4 degrees">
</p>

The clock shows the hours on the left screen and the minutes on the right, with a little car underneath that drives
across when the minute turns and puts on a short act on the hour. The weather shows a pigeon on the roof in today's
weather, with the temperature. Both are picked on the Sound tab, under what the eyes show.

**Weather.** The weather needs a place: type it on the Workshop tab (latitude and longitude). With 0 and 0 nothing is
asked. Parker then asks open-meteo.com over HTTPS every 20 minutes, with the place rounded to two decimals.

**Clock.** The time comes from the internet's time servers. The time zone is set on the Workshop tab. "From the
weather place" is the default: each weather reply sets the clock for that place, so summer time follows by itself.
With no place set the clock shows UTC. Or pick a fixed offset from UTC; that one has no summer time.

## The start-up light

At every start a light runs along the bays for 2.5 seconds. Its colour says why the board started.

| Colour | Meaning |
|---|---|
| White | the power was switched on |
| Green | the program restarted it, for example after an update |
| Orange | the power dipped: the supply is too weak |
| Purple | the program stopped and restarted itself |

## Pins

| Part | What | Pins |
|---|---|---|
| Board | ESP32-S3 with two USB-C sockets, module N16R8 (16 MB flash, 8 MB PSRAM) | |
| Door servo | hobby servo, 50 Hz | GPIO4 |
| Star gate servo | hobby servo, 50 Hz | GPIO5 |
| LED strip, the five bays | WS2812B, 6 LEDs | GPIO6 |
| LED strip, star bay | WS2812B, 4 LEDs | GPIO7 |
| LED strip, roof by the star | WS2812B, 6 LEDs | GPIO15 |
| LED strip, roof back edge | WS2812B, 6 LEDs | GPIO16 |
| Touch pad, doors | TTP223 module (output high while touched) | GPIO1 |
| Touch pad, star gate | TTP223 module | GPIO2 |
| Screen 1 | SSD1306 128 x 64, I2C address 0x3C | SDA GPIO8, SCL GPIO9 |
| Screen 2 | SSD1306 128 x 64, I2C address 0x3C, on its own bus | SDA GPIO13, SCL GPIO14 |
| Microphone | INMP441, I2S | SCK GPIO12, WS GPIO11, SD GPIO10 |
| Amplifier and speaker | MAX98357A, I2S | BCLK GPIO17, LRC GPIO18, DIN GPIO21 |

Both screens have the same fixed address, so each has its own I2C bus.

## Power

Use one 5 V supply rated 3 A or more, feeding the servos, the strips, the amplifier and the board. Two servos starting
together with 22 LEDs lit can draw close to 3 A (an estimate, not a measurement). On a weaker supply the board can
restart at power-up, over and over, until ESPHome puts it in safe mode.

## Microphone and privacy

The switch "Microphone" turns off everything that uses the microphone: the loudness meter, the engine recording, the
sound delay measurement and, if built in, the voice commands. The microphone stays powered. Recordings for "Borrow my
engine" stay in memory and are gone after a restart. Nothing the microphone hears leaves the board unless you turn on
the test stream below. The control page has no password: keep Parker on a home network you trust (see the main
README).

## Experimental

- **Voice commands** are off and not built in by default. `include/voice_commands.yaml` adds a listener that runs on
  the board, with no internet, for "open doors", "close doors", "open star" and "close star". To try it, uncomment
  the `packages:` lines in `parker.yaml` and put four word models in a folder `voice_models/` next to it
  (`open_doors`, `close_doors`, `open_star`, `close_star`, each a `.json` and a `.tflite`, trained with ESPHome's
  microWakeWord). No models are included. The listener has crashed the board; the cause is not known.
- **Microphone test stream.** `include/audio_tap.h` streams the raw microphone samples on TCP port 7777, only while
  the switch "Setup: microphone test stream" is on. It is off at every start.

## State of this build

One Parker has been built so far, and it ran an earlier build of this program. This build compiles and passes the
tests on the computer, but it has not been installed on the hardware yet, and the William Tell screens have not been
watched on real screens. Treat the first install as a test: watch the start-up light, the doors and the gate, and
the eyes.

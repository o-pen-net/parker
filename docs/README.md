# Using Parker

The [user guide](user_guide.pdf) shows the controls and the [wiring guide](wiring_guide.pdf) shows each
connection. Both PDFs predate the workshop lock. Use the instructions here for setup, microphone, motor
limits, weather and updates. The live log has gone from the page.

## First setup

At the Wi-Fi check in wiring step 3, open a USB serial monitor on the left socket at 115200 baud.
After about 90 seconds without Wi-Fi, the log shows **Parker** and its own 12-character password.
If the eyes are already connected, you can read both there too. Keep the log private.
Use that password to join from a phone. Choose your home Wi-Fi and enter its password on the setup page.
If it doesn't open, try `http://192.168.4.1/`. The same setup network returns if your Wi-Fi goes away.

Reinstalling normally keeps Wi-Fi, the setup password, the weather place and the microphone choice.
When passing Parker on, select **Erase everything first** in the [Parker installer](https://o-pen.net/parker/install/)
and install the public build. Let the new owner set up Wi-Fi.

## The two touch pads

- **Tap the triangle pad** to open or close the five doors as a wave.
- **Tap the star pad** to lift or lower the star gate.
- **Hold either pad for 3 seconds** to open everything. If anything is open, everything closes.
- **Hold both pads together for 5 seconds** to unlock the workshop without moving the doors.

## The workshop

An open padlock and **OPEN** on the eyes mean the workshop is unlocked. It locks after 10 minutes or a restart.
While unlocked, anyone on your home Wi-Fi can send songs, enable the microphone, change the weather place,
tune the motors or run the door test. You can always stop the test. [Firmware updates over Wi-Fi](../tools/README.md#updates-over-wi-fi)
also require the 8-character code under **OPEN**. It appears in the USB serial log too. Each unlock gives a
new code. In safe mode use USB for recovery.

Follow the ranges on the page. The five doors take 10 to 70 closed and -72 to -10 open. The star gate takes
10 to 80 shut and -80 to -10 open. Check the travel on your own garage and keep fingers clear of moving parts.

Use a network you trust. Anyone on it can play and read the settings. Someone at the garage can unlock it
or put another program on over USB.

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

For weather, unlock the workshop and pick **Weather place** on the Workshop tab. Try a town centre.
**Look up** sends the town to Open-Meteo. The page shows the saved coordinates to anyone on your Wi-Fi.
Parker sends them rounded to two decimals over HTTPS to Open-Meteo about every 20 minutes. The service
also sees your internet address. **Clear location** restores the two zeros and stops new weather requests.
A new board starts with no location.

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

A new Parker starts with the microphone **off** so you decide when it first listens. To try the microphone
in wiring step 23, or play **Borrow my engine**, unlock the workshop at the garage and switch **Microphone**
on under **Sound**. A dot on the eyes shows when the driver runs. The page can show a sound level.
Recordings stay in memory on the board and disappear at restart.

Anyone with the page can turn the microphone off at any time. Off stops the driver, including the meter,
recording, sound delay check and any voice commands. The microphone stays powered. Parker remembers your
choice through restarts, updates and power cuts. If the setting fails to save, choose **Save microphone off
again** before unplugging. An old setting can return on restart if the board cannot store the new one.

## Experimental

- **Voice commands** are off and not built in by default. `include/voice_commands.yaml` adds a listener that runs on
  the board, with no internet, for "open doors", "close doors", "open star" and "close star". To try it, uncomment
  the `packages:` lines in `parker.yaml` and put four word models in a folder `voice_models/` next to it
  (`open_doors`, `close_doors`, `open_star`, `close_star`, each a `.json` and a `.tflite`, trained with ESPHome's
  microWakeWord). No models are included. Unlock at the garage and turn on the microphone and voice commands.
  The listener has crashed the board. The cause is unknown.

## State of this build

**Not yet installed on hardware.** One Parker ran an earlier build. Check the start-up light, doors, gate
and eyes, including the William Tell screens. Also check the setup password, workshop lock, update code
and microphone switch on the real garage.

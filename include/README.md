# How the firmware is organised

`parker.yaml` at the top is the program: ESPHome's parts (Wi-Fi, the control page, the motors, the strips, the
screens, the microphone and the speaker) and the scripts that join them. The C++ parts it uses are in headers here,
listed under `includes:` in `parker.yaml`. The parts marked *PC* have no chip code of their own, so the tests in
`tests/` and the previews in `tools/` build them on a computer as they are.

| | |
|---|---|
| `lights_fx.h` | the light effects of the four strips and the scenes that run across all 22 LEDs (*PC*) |
| `fx_effects.yaml` | the 24 effects of a strip, included once per strip by `parker.yaml` |
| `show_engine.h` | plays a music show's cues against the clock (*PC*) |
| `show_data.h` | the shows' cue tables, written by `sounds-src/music/make_shows.py` (*PC*) |
| `audio_clock.h` | the music's own clock: which moment of the track is coming out of the speaker now |
| `sync_probe.h` | measures the speaker's delay with the microphone |
| `games.h` | the games: deliveries, counting, last car home, borrow my engine, the clock and the weather, and what each asks of doors, gate, lights and sound (*PC*) |
| `engine_rec.h` | "Borrow my engine": records a few seconds from the microphone and plays them back as a car, a lorry or a scooter (*PC*) |
| `weather.h` | today's weather from open-meteo.com for the clock and weather screens, and the place's offset from UTC (*PC*, with stand-ins for the network) |
| `clock_zone.h` | the clock's time zone, set on the control page: the weather place's offset or a fixed one, and what the page says about it (*PC*) |
| `sound_pack.h` | the songs' own area of the flash: finds the songs, takes a new pack over Wi-Fi (*PC*) |
| `sound_volume.h` | the volume setting as the player's own volume (*PC*) |
| `workshop.h` | the pad gestures, workshop timer and microphone switch (*PC* except for storage) |
| `workshop_settings.h` | checks motor settings and weather changes before saving (*PC* with stand-ins for ESPHome) |
| `eye_status.h` | the setup name and password, workshop padlock, update code and microphone dot on the eyes (*PC*) |
| `boot_info.h` | why the board last restarted (the start-up light's colour) |
| `eyes.h` | the eye shapes and expressions, one eye per screen |
| `eyes_show.h`, `eyes_art.h` | the screens as performers in a show, and their two stored pictures |
| `stage.h`, `stage_art.h` | the screens in the games: clock, weather, engine, last car home, deliveries, counting |
| `zoo.h`, `zoo_art.h` | the screens of the animals and fruits game: the first twelve animals' pictures and the game's state |
| `zoo_fruit.h`, `zoo_fruit_art.h` | the twelve fruits (things 12 to 23) |
| `zoo_more.h`, `zoo_more_art.h` | six more animals and six more fruits (things 24 to 35) |
| `story.h` | the picture engine: sets, sprites, actors and effects, shared by the animals game and the William Tell show |
| `animals_art.h` | the animals' sets and poses drawn on the picture engine |
| `zoo2.h`, `zoo2_art.h` | things 0 to 11 drawn on the picture engine |
| `zoo3.h`, `zoo3_art.h` | the lion, elephant, owl and fish drawn on the picture engine |
| `story_tell.h`, `story_tell_art.h` | the screens of the William Tell show |
| `voice_commands.yaml` | experimental voice commands, not built in unless `parker.yaml` includes it |

The local [garage_net component](../components/garage_net/) handles Wi-Fi setup, web requests and the update lock.
The control page is in [web/](../web/README.md), the flash layout in [partitions/](../partitions/README.md).

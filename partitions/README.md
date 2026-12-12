# Flash layout

`parker.csv` divides the board's 16 MB flash: two program slots of 3.5 MiB (the running program and the one before
it, for the fall-back after a bad update), one area of 8.5 MiB for the song pack (`sounds`, at 0x710000), and the
settings at the end. `parker.yaml` names it under `esp32: partitions:`; `build.sh` reads the songs' offset from it.

A changed layout needs a new install over USB (`tools/flash_usb.sh`, see [tools/](../tools/README.md)): an update
over Wi-Fi cannot change it.

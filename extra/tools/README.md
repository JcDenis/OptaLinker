# OptaLinker OTA tool

Build an Arduino Opta sketch and create its OTA file (`.ota`) in one step.

It replaces the manual steps "Export compiled binary" in Arduino IDE + the former `lzss.py` + `bin2ota.py` scripts
(removed from `extra/` in 1.4.3, no more `lzss.dll` nor `crccheck` needed).

## Download

Windows executables are built by GitHub Actions and attached to each OptaLinker release in `optalinker-ota-windows.zip`.
Unzip it anywhere, the `OptaLinkerOta` folder contains:

* `optalinker-ota-gui.exe` : window version (double click)
* `optalinker-ota.exe` : command line version
* `_internal` : Python runtime shared by both executables (keep it next to them)

Executables are not a self-extracting single file, their bootloader is compiled from source and they carry version information:
this avoids most antivirus false positives and they start immediately. They are not signed.

You can also run the Python script `optalinker_ota.py` directly (Python 3.8+, no other dependency) on Windows, Linux or macOS.

## What it does

1. It uses Arduino IDE 2 when it is installed: its arduino-cli, its board cores and its libraries
   (folders read from the IDE configuration `~/.arduinoIDE/arduino-cli.yaml`), so nothing is downloaded twice.
   * If the Opta core or a library is missing, it is installed in Arduino IDE (core 4.6.0 and versions of OptaLinker `library.properties`).
   * If Arduino IDE has another version of the Opta core or of a library, it is kept (a warning is shown),
     the tool never changes nor downgrades what is installed in Arduino IDE.

   Without Arduino IDE (or with `--no-ide`, or "Use Arduino IDE" unchecked in the window), it uses its own environment,
   downloaded once on first run into its own folder:
   * arduino-cli 1.6.0
   * board core `Arduino Mbed OS Opta Boards` 4.6.0
   * libraries listed in OptaLinker `library.properties` (`depends`), with their exact versions

   This first run takes a few minutes and a few hundred MB, next runs only check them.
   Folder is `%LOCALAPPDATA%\OptaLinkerOta` on Windows, `~/.local/share/optalinker-ota` on Linux and macOS.
   Build files are kept in this folder too, so next builds of a sketch are faster.
2. It compiles the sketch with OptaLinker settings: Opta, Flash split 2MB M7, Main core, Security none.
   The OptaLinker library used is the one you choose (your clone), not an installed copy.
3. It compresses the binary (LZSS) and adds the OTA header (Opta magic number, length, CRC32),
   then writes the version file next to it (`MySketch.json` for `MySketch.ota`) with the firmware version
   (OptaLinker version of the library, `10401` for 1.4.1) and the SHA-256 fingerprint of the `.ota` file, read by OptaLinker.
   Output is byte identical to the former `lzss.py` + `bin2ota.py OPTA` scripts.
   The compressed data is decompressed and compared to the binary before writing the `.ota` file.

4. At the end, it tells if newer versions of the Opta core or of the libraries are available (or installed in Arduino IDE)
   than the ones OptaLinker is tested with (`depends` of `library.properties`).
   Boards and libraries index is refreshed once a day for this. It is only informative, nothing is updated.

## Window

Run `optalinker-ota-gui.exe` (or `optalinker_ota.py` without argument):

* Sketch: choose the `.ino` file of your sketch
* OptaLinker library: your OptaLinker folder (found automatically from the sketch path or the tool path when possible)
* Output folder: where to write the `.ota` file (empty = sketch folder)
* Use Arduino IDE: checked when Arduino IDE 2 is found, uncheck it to use the tool own environment
* `Build sketch OTA` builds the chosen sketch, `Build all examples OTA` builds all OptaLinker examples

## Command line

```
optalinker-ota SKETCH [SKETCH...] [-o OUTPUT_DIR] [-l LIBRARY_DIR] [--no-ide]
optalinker-ota --examples [-l LIBRARY_DIR] [-o OUTPUT_DIR] [--no-ide]
optalinker-ota --bin firmware.bin [-o firmware.ota]
```

Examples:

```
optalinker-ota C:\Arduino\MySketch
optalinker-ota --examples -l Z:\docker\OptaLinker -o Z:\docker\OptaLinker\extra\ota
optalinker-ota --bin MySketch.ino.bin
```

* `SKETCH` : sketch folder or `.ino` file
* `-l` : OptaLinker library folder (default: searched from sketch path)
* `-o` : output folder (default: sketch folder), or output file with `--bin`
* `--examples` : build all OptaLinker examples
* `--no-ide` : do not use Arduino IDE, use the tool own environment
* `--bin` : only convert an existing `.bin` (exported from Arduino IDE) to `.ota`, without compilation
  (the version file gets the firmware version only if `-l` gives the OptaLinker library folder)

Exit code is 0 on success, 1 on error.

## Then

Put the `.ota` file on your web server, set OptaLinker device "Update URL" to it,
and publish the new version on MQTT topic `<base_topic>distant/ota/version` (see main README, OTA section).

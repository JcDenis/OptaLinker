# OTA firmware update

[Back to documentation](README.md)

OptaLinker devices can update their firmware over the network (Ethernet or WiFi), from a `.ota` file on a web server.
It uses Arduino_Portenta_OTA, but not the Arduino IoT Cloud.

## Create the .ota file

### With the OptaLinker OTA tool (recommended)

The [OTA tool](../extra/tools/README.md) compiles your sketch and creates its `.ota` file in one step,
installing arduino-cli, the board core and the libraries by itself:

* Windows: `optalinker-ota-windows.zip` attached to each release, with `optalinker-ota-gui.exe` (window) and `optalinker-ota.exe` (command line).
* Any system: `python extra/tools/optalinker_ota.py` (Python 3.8+).

```
optalinker-ota MySketch -o C:\www\firmware
```

### From a binary exported by Arduino IDE

1. Arduino IDE: _Sketch > Export compiled binary_ (board settings as in [Getting started](getting-started.md#arduino-ide)).
2. Convert the `.bin` file with the OTA tool: `optalinker-ota --bin MySketch.ino.bin`.

The former `lzss.py` and `bin2ota.py` scripts (with `lzss.dll`) are no longer needed: the OTA tool gives the same `.ota` file.

`extra/ota` contains `.ota` files of the OptaLinker examples, to test OTA update.

## Update devices

1. Put the `.ota` file on a web server reachable by the devices (HTTP or HTTPS).
2. Put next to it a **version file**: same name with `.json` extension, containing the firmware version
   and the SHA-256 fingerprint of the `.ota` file, for example `MySketch.json` for `MySketch.ota` version 1.4.1:
   `{"version":10401,"sha256":"8c153b78..."}`. The OTA tool creates this file next to the `.ota` file.
3. Set the device `updateUrl` setting to the firmware file URL, for example `http://192.168.1.10/firmware/MySketch.ota`
   (web configuration page field "Firmware file URL", or Modbus, see [Configuration](configuration.md)).

The device reads the version file 1 minute after boot, then every hour, and starts the update if this version is higher
than its own version (OptaLinker version as a number, 1.4.1 = `10401`), else it reports "up to date".
The firmware URL and its version are linked: each device gets the version of the firmware of its own URL.

To check now instead of waiting for the next hourly check, request a check:

* MQTT: publish the version on `<base>distant/ota/version`, for example `10401`. All devices using this base topic check their version file.
* Modbus: write the version in the "OTA version" Holding Registers, the device password, then set "config validate" to 1
  (see [Modbus server](modbusserver.md)). When an update is requested this way, the device does not reboot:
  the configuration is stored and applied after the update reboot.
* Serial command `check ota`, which also prints the OTA state.

If the version file can not be read, the cause is displayed on the serial monitor and on the home page of the web interface
(`otaFile` in `GET /data`):

| `otaFile` | Cause | What to check |
| --- | --- | --- |
| 0 | Version file read, or no firmware URL | |
| 1 | No connection to the server | `http` or `https`, address and port of the firmware URL |
| 2 | HTTP error, for example 404 | Path of the firmware URL, firmware uploaded on the server (http only, else 3 or 4) |
| 3 | Empty answer | Version file on the server |
| 4 | Answer is not a version file | `version` in the version file, login page or proxy page instead of the file |

Without version file (a server that only serves the `.ota` file), the device uses the version announced by MQTT or Modbus, as before.

## Fingerprint

When the version file contains `sha256`, the device computes the SHA-256 of the downloaded `.ota` file
and installs it only if it matches. Otherwise the update is canceled ("Wrong firmware fingerprint") and its state is Fail.
This detects a corrupted file or a file replaced on the way. Without `sha256`, the file is not verified (only its CRC).

Compute it with `sha256sum MySketch.ota` (Linux) or `certutil -hashfile MySketch.ota SHA256` (Windows), in lowercase hexadecimal.

## Test a firmware on one device

1. Put the test firmware and its version file on a second URL, for example `http://192.168.1.10/firmware/MySketch-test.ota`
   and `MySketch-test.json`.
2. Set the `updateUrl` of the test device only to this second URL.
3. The test device installs the test firmware, other devices keep their own URL and firmware.
4. When the test is OK, put the new firmware on the main URL (the other devices update), and set back the main URL on the test device.

A device never goes back to a lower version by itself.

OptaEquipments manages this with its "test firmware" (see its documentation).

The update runs in background and may take up to 10 minutes: the device keeps working normally, except the web server
which is stopped during the download. The firmware is downloaded, decompressed, written for the bootloader,
then the device reboots on the new firmware.

With an `http://` URL, an interrupted download is resumed: when no data comes for 15 seconds (or the connection is closed),
the device opens a new connection and asks only the missing part of the file (HTTP `Range` request).
This helps on networks (proxy, firewall) that cut or freeze long downloads. A server that does not support ranges
sends the whole file again: the download restarts from the beginning. The device gives up after 30 connections,
or 5 connections in a row without new data, and tries again at the next check.

With an `https://` URL the download is not resumed. In all cases, if the download stalls for more than 60 seconds, the device reboots.

## States

OTA state is published on MQTT `<base><id>/device/ota`, in web `GET /data` (`otaState`) and printed by `check ota`:

| State | Name | Description |
| --- | --- | --- |
| 0 | None | No update done, or missing network, URL or announced version |
| 1 | Request | Update check requested |
| 2 | Skip | Device is up to date |
| 3 | Success | Update done, device is rebooting |
| 4 | Ongoing | Update in progress |
| 5 | Fail | Update failed |

After a failure, the device does not retry until next reboot
(Arduino_Portenta_OTA can not be started twice, see https://github.com/arduino-libraries/Arduino_Portenta_OTA/issues/55).

## Requirements

* Board settings: Flash split 2MB M7, Security None.
* An up to date bootloader (if the serial monitor asks for it: _File > Examples > STM32H747_System > STM32H747_manageBootloader_).
* Flash partitions created by OptaLinker on first boot (serial command `flash memory` to redo it).

## Security

The firmware is not signed: the fingerprint of the version file detects a corrupted or replaced file, but someone able to
impersonate the server can also serve a matching version file. Anyone able to publish on the MQTT base topic
or to write Modbus registers can trigger an update, and with plain HTTP someone on the network could serve another file.
Keep devices on a trusted network. See issue #8 for planned improvements.

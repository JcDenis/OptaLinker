# OTA firmware update

[Back to documentation](README.md)

OptaLinker devices can update their firmware over the network (Ethernet or WiFi), from a `.ota` file on a web server.
It uses Arduino_Portenta_OTA, but not the Arduino IoT Cloud.

## Create the .ota file

### With the OptaLinker OTA tool (recommended)

The [OTA tool](../extra/tools/README.md) compiles your sketch and creates its `.ota` file in one step,
installing arduino-cli, the board core and the libraries by itself:

* Windows: `optalinker-ota-gui.exe` (window) or `optalinker-ota.exe` (command line), attached to each release.
* Any system: `python extra/tools/optalinker_ota.py` (Python 3.8+).

```
optalinker-ota MySketch -o C:\www\firmware
```

### With Arduino IDE and the python scripts

1. Arduino IDE: _Sketch > Export compiled binary_ (board settings as in [Getting started](getting-started.md#arduino-ide)).
2. Compress and convert the `.bin` file with the scripts of `extra/unix` or `extra/windows`:

```
python lzss.py --encode MySketch.ino.bin MySketch.lzss
python bin2ota.py OPTA MySketch.lzss MySketch.ota
```

The OTA tool can also convert an exported binary: `optalinker-ota --bin MySketch.ino.bin`.

`extra/ota` contains `.ota` files of the OptaLinker examples, to test OTA update.

## Update devices

1. Put the `.ota` file on a web server reachable by the devices (HTTP or HTTPS).
2. Set the device `updateUrl` setting to the file URL, for example `http://192.168.1.10/firmware/MySketch.ota`
   (web configuration page field "Firmware file URL", or Modbus, see [Configuration](configuration.md)).
3. Announce the new version number:
   * MQTT: publish the version on `<base>distant/ota/version`, for example `10401` for 1.4.1.
     All devices using this base topic receive it.
   * or Modbus: write the version in the "OTA version" Holding Registers, the device password, then set "config validate" to 1
     (see [Modbus server](modbusserver.md)). When an update is requested this way, the device does not reboot:
     the configuration is stored and applied after the update reboot.
4. The device starts the update if the announced version is higher than its own version (OptaLinker version as a number,
   1.4.1 = `10401`), else it reports "up to date".

The device also checks the announced version every hour. Serial command `check ota` prints the OTA state and requests a check.

The update runs in background and may take up to 10 minutes: the device keeps working normally, except the web server
which is stopped during the download. The firmware is downloaded, decompressed, written for the bootloader,
then the device reboots on the new firmware.

If the download stalls for more than 60 seconds, the device reboots.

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

The firmware is not signed and its integrity is only checked by a CRC. Anyone able to publish on the MQTT base topic
or to write Modbus registers can trigger an update, and with plain HTTP someone on the network could serve another file.
Keep devices on a trusted network. See issue #8 for planned improvements.

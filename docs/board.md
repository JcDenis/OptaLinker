# Board

[Back to documentation](README.md)

## LEDs

During boot:

* Fast blinking green: waiting for a button push to reset the device (see below)
* Fast blinking green and red: the device is going to reboot
* Fixed green and red: the device is doing a long task (network connection, flash formatting...)

After boot:

* Fixed green and red: long task in progress (freeze mode, for example a network connection)
* Short green and red blink every 10 seconds: heartbeat, the library loop is running
* Slow blinking red: no network connection
* Slow blinking green: network OK, no MQTT connection
* Fixed green: MQTT connected
* Fixed red only: library stopped after a setup error (see serial monitor)

Opta WiFi blue LED:

* Fixed blue: WiFi standard mode
* Slow blinking blue: WiFi access point mode
* Off: Ethernet mode

## Button

The user button (under the Opta front cover) does different actions according to the push duration:

| Push | When | Action |
| --- | --- | --- |
| More than 5 s | During boot, LED fast blinking green, or after boot | Reset configuration to default values and reboot |
| Less than 1 s | No network connection, or WiFi access point mode | Switch DHCP mode and reboot |
| 1 to 3 s | No network connection, or WiFi access point mode | Switch WiFi / Ethernet mode and reboot |
| Less than 1 s | MQTT connected | Publish device information and all inputs and outputs |

## Watchdog

The hardware watchdog reboots the device if the library loop stops for about 30 seconds.
The library feeds it on each loop and during long tasks (network connection, OTA download...).
It can not be stopped once started (Opta limitation).

## States

The library is in one of these states (`linker.state`):

| State | Description |
| --- | --- |
| Setup | `linker.setup()` in progress |
| Run | Normal running |
| Freeze | Long task in progress (network connection, configuration save...) |
| Stop | A module failed during setup: the library stopped, red LED fixed |

Check `linker.state->isStop()` in your sketch loop (see [Programming](api.md)).

## Flash memory

On first boot (or with serial command `flash memory`), OptaLinker formats the QSPI flash partitions,
installs the WiFi firmware and certificates, and creates the KVStore partition used to store
the configuration, inputs and outputs counters and the boot counter.

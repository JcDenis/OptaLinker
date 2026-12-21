# Serial monitor

[Back to documentation](README.md)

The library prints its activity on the USB serial port at **115200 bauds** (setup steps, network, MQTT, input changes, errors...).

Note: on USB cable disconnection, the board reboots after about 10 seconds (Opta limitation).

## Commands

Type a command in the serial monitor and send it:

| Command | Action |
| --- | --- |
| `print version` | Print OptaLinker library version |
| `print config` | Print the stored configuration (JSON, **passwords included**) |
| `print io` | Print all inputs and outputs values (JSON) |
| `print store` | Print the keys stored in the flash memory |
| `print boot` | Print the number of boots of the device |
| `print loop` | Print the number of library loops per second, and the longest reading and delay between readings of the board inputs |
| `print ip` | Print the device IP address |
| `print time` | Print the device time |
| `update time` | Synchronize the device time with the NTP server |
| `check ota` | Print OTA version and state, and request an OTA update check (see [OTA](ota.md)) |
| `publish mqtt` | Publish device information and all inputs and outputs to MQTT |
| `switch dhcp` | Switch DHCP mode in configuration (applied on next boot) |
| `switch wifi` | Switch WiFi / Ethernet mode in configuration (applied on next boot) |
| `reset config` | Reset configuration to default values and reboot |
| `reset io` | Reset all inputs and outputs counters (no reboot) |
| `flash memory` | Format flash partitions, reinstall WiFi firmware and reboot |
| `reboot` | Reboot the device |

Your sketch can also read incoming lines with `linker.monitor->hasIncoming()` and `linker.monitor->getIncoming()`,
and print messages with `linker.monitor->setMessage(message, type)` (see [Programming](api.md)).

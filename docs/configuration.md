# Configuration

[Back to documentation](README.md)

The configuration is stored in the flash memory (key `config` of the KVStore partition) as JSON.
It is read at boot. Most changes need a reboot to be applied, the web form and Modbus validation reboot the device.

## How to change the configuration

* **Web interface**: page `http://<device ip>/device`, see [Web interface](web.md).
* **Modbus**: write Holding Registers then validate with the device password, see [Modbus server](modbusserver.md).
* **Serial monitor**: `switch dhcp`, `switch wifi`, `reset config`, see [Serial monitor](serial.md).
* **Button**: switch DHCP or WiFi mode, reset configuration, see [Board](board.md).
* **Sketch**: call `linker.config->setXxx()` before `linker.setup()`, and `linker.config->writeToFile()` to store it.
* **Compilation defaults**: values of `src/define.h`, used on first boot and after a configuration reset.

## Settings

JSON name is the name used by the web interface (`GET /config`, `POST /form`) and the configuration file.

### Device

| JSON name | Default | Values | Description |
| --- | --- | --- | --- |
| `deviceId` | 0 | 0 ~ 254 | Device unique ID. Used in MQTT topics, MQTT client ID, WiFi access point name and as Modbus server ID |
| `deviceUser` | admin | string, 48 chars max | Web interface user |
| `devicePassword` | admin | string, 5 ~ 48 chars | Web interface password, also required to validate a configuration through Modbus. An empty or too short value keeps the current password |
| `timeOffset` | 0 | -23 ~ 23 | Time offset from GMT, in hours |
| `timeServer` | pool.ntp.org | domain name | NTP server |
| `updateUrl` | empty | URL (48 chars max through Modbus) | URL of the firmware `.ota` file, see [OTA](ota.md) |

### Inputs

| JSON name | Default | Values | Description |
| --- | --- | --- | --- |
| `ioDebounce` | 10 | 0 ~ 250 | Time an input must keep its new state to change, in milliseconds, see [Inputs and outputs](io.md#debounce) |

### Network

| JSON name | Default | Values | Description |
| --- | --- | --- | --- |
| `networkWifi` | 0 | 0 ~ 1 | 0 = Ethernet, 1 = WiFi (Opta WiFi only) |
| `networkDhcp` | 0 | 0 ~ 1 | 0 = static IP, 1 = DHCP |
| `networkIp` | 192.168.1.231 | IPv4 | Static IP |
| `networkGateway` | 192.168.1.1 | IPv4 | Static gateway |
| `networkSubnet` | 255.255.0.0 | IPv4 | Static subnet mask |
| `networkDns` | 4.4.4.4 | IPv4 | Static DNS server |
| `networkSsid` | empty | string, 32 chars max (WiFi limit) | WiFi network name. Empty = access point mode |
| `networkPassword` | empty | string, 48 chars max | WiFi password. An empty or too short value keeps the current password |

IP addresses are JSON arrays of 4 numbers, for example `"networkIp": [192, 168, 1, 231]`.

The board names itself `OPTA-` followed by the last 3 bytes of its factory MAC address, for example `OPTA-4F2A1C`
(not a setting: unique for each board, it does not change with the configuration). In DHCP mode this host name is sent
to the DHCP server, which can register it in the DNS. It is shown at startup on the serial monitor and in web `GET /data` (`hostname`).

Network modes:

* **Ethernet** (`networkWifi` = 0): WiFi is disabled. Ethernet cable can be plugged after boot.
* **WiFi standard mode** (`networkWifi` = 1 and `networkSsid` set): the device connects to the WiFi network,
  and reconnects automatically if the connection is lost.
* **WiFi access point mode** (`networkWifi` = 1 and `networkSsid` empty): the device creates its own WiFi network
  named `optalinker<deviceId>` (for example `optalinker0`) with password `optalinker`.
  The device uses the configured static IP (`networkIp`, default `192.168.1.231`): connect to the access point,
  set a static IP on your computer in the same network, and open `http://192.168.1.231/` to configure the device.

Network settings are applied at boot only.

### MQTT

| JSON name | Default | Values | Description |
| --- | --- | --- | --- |
| `mqttIp` | 0.0.0.0 | IPv4 | MQTT broker IP. 0.0.0.0 disables MQTT |
| `mqttPort` | 1883 | 1 ~ 65535 | MQTT broker port |
| `mqttUser` | mqtt_user | string, 48 chars max | MQTT user |
| `mqttPassword` | mqtt_password | string, 48 chars max | MQTT password. An empty value keeps the current password |
| `mqttBase` | opta/ | string, 48 chars max | Base topic, must end with `/` |
| `mqttInterval` | 0 | seconds | Publish device information and all inputs every X seconds. 0 = only on change |

See [MQTT](mqtt.md).

### Modbus

| JSON name | Default | Values | Description |
| --- | --- | --- | --- |
| `modbusType` | 0 | 0 ~ 4 | 0 = disabled, 1 = RTU server, 2 = TCP server, 3 = RTU client, 4 = TCP client |
| `modbusIp` | 0.0.0.0 | IPv4 | TCP client mode: IP of the Modbus TCP server to reach |
| `modbusPort` | 502 | 1 ~ 65535 | TCP server port (server mode), or port of the server to reach (client mode) |
| `modbusFrame` | 0 | 0 ~ 5 | RTU frame format: 0 = 8E1, 1 = 8N1, 2 = 8O1, 3 = 8N2, 4 = 8E2, 5 = 8O2 (8 data bits, parity, stop bits) |

Modbus RTU uses the RS485 port: RS485 must be disabled (`rs485Type` = 0) to use Modbus RTU.
See [Modbus server](modbusserver.md) and [Modbus client](modbusclient.md).

### RS485

| JSON name | Default | Values | Description |
| --- | --- | --- | --- |
| `rs485Type` | 0 | 0 ~ 2 | 0 = disabled, 1 = receiver, 2 = sender |
| `rs485Baudrate` | 19200 | 1 ~ 921599 | RS485 speed in bauds (also used by Modbus RTU) |
| `rs485ToMqtt` | 0 | 0 ~ 1 | Publish received RS485 messages to MQTT |
| `rs485EndChar` | 0 | 0 ~ 255 | End of message character (ASCII code), 0 = `\n` or `\r`, see [RS485](rs485.md#end-of-message-character) |

See [RS485](rs485.md).

### Actions

| JSON name | Values | Description |
| --- | --- | --- |
| `clearIo` | 0 ~ 1 | Web form only: 1 resets all inputs and outputs counters and timers when the form is saved. The web page always sends 0: counters are reset from the I/O page, without reboot |

## Reset

The configuration goes back to `src/define.h` values:

* with the serial command `reset config`,
* by pushing the button more than 5 seconds,
* if the stored configuration can not be read.

Inputs and outputs counters are stored separately and are not reset with the configuration.

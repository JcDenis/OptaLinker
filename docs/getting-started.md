# Getting started

[Back to documentation](README.md)

## Hardware

Supported Opta boards:

* Arduino Opta RS485 (AFX00001) : Ethernet + RS485
* Arduino Opta WiFi (AFX00002) : Ethernet + RS485 + WiFi
* Arduino Opta Lite (AFX00003) : Ethernet only

Supported expansions (up to 5):

* Arduino Pro Opta Ext D16O8E (AFX00005) : 16 inputs, 8 electromechanical relays
* Arduino Pro Opta Ext D16O8S (AFX00006) : 16 inputs, 8 solid state relays

Analog expansions (A0602) are not supported yet.

## Installation

### Arduino IDE

1. Boards manager: install `Arduino Mbed OS Opta Boards` version 4.6.0.
2. Library manager: install the libraries listed in `library.properties` (`depends`), with these versions:
   * ArduinoHttpClient 0.6.2
   * MQTT (Joel Gaehwiler) 2.6.0
   * ArduinoJson 7.4.3
   * ArduinoRS485 1.1.1
   * ArduinoModbus 1.0.9
   * Arduino_Opta_Blueprint 0.2.9
   * Arduino_Portenta_OTA 1.2.1
   * NTPClient 3.2.1
3. Copy the `OptaLinker` folder into your Arduino `libraries` folder and restart the IDE.
4. Board settings:
   * Tools > Board > Arduino Mbed OS Opta Boards > Opta
   * Tools > Flash split > 2MB M7
   * Tools > Target core > Main Core
   * Tools > Security > None

### Without Arduino IDE

The [OTA tool](../extra/tools/README.md) installs arduino-cli, the board core and the libraries by itself,
compiles a sketch and creates its `.ota` file. Useful to build firmwares for OTA update.

## First sketch

The minimal sketch is `examples/OptaLinkerSimple`:

```cpp
#include <OptaLinker.h>

using namespace optalinker;

OptaLinker &linker = OptaLinker::getInstance();

void setup() {
  if (linker.setup()) {   // setup all modules (network, MQTT, Modbus, web...)
    linker.thread();      // run library loop in its own thread
  }
}

void loop() {
  // your code here
  yield(); // mandatory, or your loop becomes very slow
}
```

Always use a reference (`OptaLinker &linker`), OptaLinker is a singleton and can not be copied.

Other examples:

| Example | What it shows |
| --- | --- |
| OptaLinkerSimple | Minimal sketch |
| OptaLinkerAuto | Copy each input state to the output with the same number |
| OptaLinkerMQTTWatchdog | Switch outputs off when the distant server stops sending its MQTT watchdog |
| OptaLinkerModbusServer | Device as Modbus server, read its own registers |
| OptaLinkerModbusClient | Device as Modbus client, read and write another OptaLinker device |
| OptaLinkerModbusMeters | Device as Modbus RTU client, read several energy meters on the RS485 bus |
| OptaLinkerRS485Sender | Send text messages on RS485 |
| OptaLinkerRS485Receiver | Receive text messages on RS485 |

## First boot

On first boot, the library formats the flash memory partitions and installs the WiFi firmware if needed,
then it reboots. This takes a few minutes, do not unplug the board.

Default configuration:

* Ethernet, static IP `192.168.1.231`, gateway `192.168.1.1`, mask `255.255.0.0`
* Web interface `http://192.168.1.231/`, user `admin`, password `admin`
* MQTT, Modbus and RS485 disabled

Change the web password first, then configure the device from the web interface (see [Configuration](configuration.md)).

If you can not reach the device:

* Open the serial monitor (115200 bauds) to see what happens, and use `print ip` command.
* Use the button to switch DHCP or WiFi mode, or to reset the configuration (see [Board](board.md)).
* On an Opta WiFi without network configured, the device can start a WiFi access point (see [Configuration](configuration.md#network)).

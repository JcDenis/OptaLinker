# OptaLinker documentation

OptaLinker is an Arduino library that turns an Arduino Opta into an industrial IoT gateway:
inputs/outputs with counters and timers, MQTT, Modbus (RTU/TCP, client/server), RS485, web interface,
OTA firmware update, watchdog...

## Contents

* [Getting started](getting-started.md) : hardware, installation, first sketch, first boot
* [Configuration](configuration.md) : all settings, default values and how to change them
* [Inputs and outputs](io.md) : numbering, expansions, states, counters and timers
* [Web interface](web.md) : pages, JSON entry points, authentication
* [Serial monitor](serial.md) : messages and commands
* [MQTT](mqtt.md) : topics, commands, watchdog
* [Modbus server](modbusserver.md) : registers, discrete inputs and coils
* [Modbus client](modbusclient.md) : read and write another Modbus device
* [RS485](rs485.md) : send and receive text messages
* [OTA firmware update](ota.md) : create `.ota` files and update devices
* [Board](board.md) : LEDs, button, watchdog, states
* [Programming](api.md) : use OptaLinker in your own sketch

## Conventions

* Inputs, outputs and expansions are numbered from 0, as in industry: first input of the Opta board is `I0.0`,
  second output of first expansion is `O1.1`. See [Inputs and outputs](io.md).
* The Opta board itself is expansion 0.
* Durations (high/low timers) are in seconds, voltages in mV.

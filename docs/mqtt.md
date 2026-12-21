# MQTT

[Back to documentation](README.md)

OptaLinker has a MQTT 3.1.1 client. It publishes inputs and outputs changes, and receives commands.

## Settings

Set `mqttIp` (0.0.0.0 disables MQTT), `mqttPort`, `mqttUser`, `mqttPassword`, `mqttBase` and `mqttInterval`,
see [Configuration](configuration.md#mqtt).

* Client ID is `opta<deviceId>` (for example `opta12`): each device on the same broker needs a different device ID.
* If the connection is lost, the device retries to connect periodically.
* Messages are published as **retained**, with QoS 1 by default.
  QoS 1 waits for the broker acknowledgment on each message: with lots of expansions,
  `linker.mqtt->setPublishQos(0)` publishes faster (see [Programming](api.md)).
* Maximum message size (topic + payload) is about 512 bytes.

## Topics

In topics below:

* `<base>` is the base topic (`mqttBase`, default `opta/`, must end with `/`),
* `<id>` is the device ID,
* `<uid>` is an input or output UID (expansion × 100 + number, see [Inputs and outputs](io.md#numbering)).

For example, state of input I1.2 of device 12 with default base topic is `opta/12/input/state/102`.

### Published by the device

Inputs and outputs:

| Topic | Payload |
| --- | --- |
| `<base><id>/input/state/<uid>` | Digital state, 0 or 1 |
| `<base><id>/input/voltage/<uid>` | Voltage in mV |
| `<base><id>/input/pulse/<uid>` | Total number of pulses |
| `<base><id>/input/partialPulse/<uid>` | Number of pulses since last partial reset |
| `<base><id>/input/high/<uid>` | Total time in high state, in seconds |
| `<base><id>/input/partialHigh/<uid>` | Time in high state since last partial reset, in seconds |
| `<base><id>/input/low/<uid>` | Total time in low state, in seconds |
| `<base><id>/input/partialLow/<uid>` | Time in low state since last partial reset, in seconds |
| `<base><id>/output/...` | Same topics for outputs (`voltage` not implemented) |

When an input or output changes:

* `state` and `voltage` are always published,
* `pulse` and `partialPulse` are published when it goes high (or low, if pulses have been counted since the last publish),
* `high`, `partialHigh`, `low` and `partialLow` are published when it goes low.

Timers of all inputs and outputs are also refreshed every minute.

Device:

| Topic | Payload |
| --- | --- |
| `<base><id>/device/type` | Board name, for example `Arduino OPTA Wifi -- AFX00002` |
| `<base><id>/device/ip` | Device IP address |
| `<base><id>/device/revision` | OptaLinker version as a number: 1.4.1 is `10401` |
| `<base><id>/device/ota` | OTA state (see [OTA](ota.md#states)) |
| `<base><id>/device/status` | `online` on connection, `offline` published by the broker when the device disappears (MQTT last will) |
| `<base><id>/watchdog` | Device uptime in ms, every minute |
| `<base><id>/rs485` | Received RS485 message, if `rs485ToMqtt` is enabled (see [RS485](rs485.md)) |

`device/status` is retained and sent with QoS 1: `online` is published at each connection, and the broker
publishes `offline` itself when the connection is lost without a clean disconnection (power cut, network cut, crash),
after the keep alive delay (10 seconds by default, up to 1.5 times this delay).

Device information is published on connection. Device information and all inputs and outputs are published:

* every `mqttInterval` seconds if not 0,
* on demand: MQTT `device/get` (device only), web `GET /publish`, serial command `publish mqtt`,
  or a short push (less than 1 second) on the button.

### Commands received by the device

| Topic | Payload | Action |
| --- | --- | --- |
| `<base><id>/output/set/<uid>` | `0` or `1` | Switch the output off or on |
| `<base><id>/output/get` | `<uid>` | Publish all values of this output |
| `<base><id>/output/reset` | `<uid>` | Reset partial counters of this output |
| `<base><id>/input/get` | `<uid>` | Publish all values of this input |
| `<base><id>/input/reset` | `<uid>` | Reset partial counters of this input |
| `<base><id>/device/get` | any | Publish device information |
| `<base>distant/ota/version` | version number, for example `10401` | Request all devices using this base topic to check for a firmware update now. Without version file next to the firmware, this version is used (see [OTA](ota.md)) |
| `<base>distant/watchdog` | any | Tell devices the distant server is alive |

Example: switch on output O1.3 of device 98: publish `1` on `opta/98/output/set/103`.

## Distant watchdog

A distant server (for example a Node-RED flow) can publish on `<base>distant/watchdog` regularly (every minute).
`linker.mqtt->isWatched()` returns 0 if no message was received for more than 5 minutes
(it returns 1 until the first message is received).

Example `OptaLinkerMQTTWatchdog` uses it to switch all outputs off when the server is dead, and reboot after 10 minutes.

## From your sketch

```cpp
linker.mqtt->publishMessage("my/topic", "hello");   // publish (retained), returns 0 if not connected
linker.mqtt->subscribeTopic("my/command");          // subscribe, returns 0 if not connected
```

Note: messages received on your own topics are only printed on the serial monitor, there is no sketch callback yet.

See [Programming](api.md).

# Programming

[Back to documentation](README.md)

## Structure of a sketch

```cpp
#include <OptaLinker.h>

using namespace optalinker;

OptaLinker &linker = OptaLinker::getInstance(); // always a reference, OptaLinker can not be copied

void setup() {
  // optional: disable modules or change settings here, before linker.setup()

  if (linker.setup()) {   // returns 0 if a module failed (library stopped)
    linker.thread();      // run library loop in its own thread
  }
}

void loop() {
  if (linker.state->isStop()) {
    while (1) {}          // library stopped, see serial monitor
  }

  // your code

  yield();                // mandatory, gives time to the library thread
}
```

* `linker.setup()` sets up all modules: flash memory, configuration, inputs/outputs, network, time, RS485, Modbus, MQTT, web server,
  and starts the OTA thread.
* `linker.thread()` runs `linker.loop()` in a dedicated thread, so your `loop()` runs at the same time.
  Without thread, call `linker.loop()` yourself in `loop()`.
* The library uses its own threads: avoid long blocking code in your loop and always end it with `yield()`.

## Modules

Modules are public members of `linker`:

| Member | Role |
| --- | --- |
| `version` | Library version, OTA version and state |
| `state` | Library state (setup, run, freeze, stop) and loop time |
| `monitor` | Serial monitor messages and commands |
| `board` | Board type, LEDs, button, watchdog, reboot |
| `store` | Flash memory key/value storage |
| `config` | Configuration |
| `io` | Inputs and outputs |
| `network` | Ethernet / WiFi |
| `clock` | Time and NTP |
| `rs485` | RS485 messages |
| `modbus` | Modbus server or client |
| `mqtt` | MQTT client |
| `web` | Web server |

Optional modules can be disabled before `linker.setup()`: `linker.mqtt->disable()`, `linker.web->disable()`,
`linker.clock->disable()`, `linker.modbus->disable()`, `linker.rs485->disable()`.
`linker.config->disable()` does not read the stored configuration: built-in default values and the values set by your sketch are used, and the boot reset button wait is skipped.

## Main methods

### Inputs and outputs (`linker.io`)

| Method | Description |
| --- | --- |
| `getInput(expansion, input, field)` | Value of an input, `field` is one of `IoFieldExists`, `IoFieldType`, `IoFieldState`, `IoFieldVoltage`, `IoFieldUpdate`, `IoFieldReset`, `IoFieldPulse`, `IoFieldPartialPulse`, `IoFieldHigh`, `IoFieldPartialHigh`, ... |
| `getOutput(expansion, output, field)` | Value of an output |
| `getInputName(expansion, input)` | Name given to an input, empty if not set |
| `getOutputName(expansion, output)` | Name given to an output, empty if not set |
| `setOutput(expansion, output, value)` | Switch an output on (1) or off (0) |
| `resetInput(expansion, input)` / `resetOutput(expansion, output)` | Reset partial counters |
| `clearIo()` | Reset all counters of all inputs and outputs |
| `getExpansions()` | Array of `ExpansionStruct` (`exists`, `name`, `type`, `input[16]`, `output[8]`) |
| `getExpansionsNum()` | Number of expansions including the Opta board |
| `getMaxInputNum()` / `getMaxOutputNum()` | 16 / 8 |
| `getName(expansion)` | Expansion name |
| `toPinId(expansion, number)` | UID of an input or output |

Example, copy each input state to the output with the same number (`examples/OptaLinkerAuto`):

```cpp
ExpansionStruct *expansion = linker.io->getExpansions();
for (uint8_t e = 0; e < linker.io->getExpansionsNum(); e++) {
  if (expansion[e].exists) {
    for (uint8_t i = 0; i < linker.io->getMaxOutputNum(); i++) {
      if (expansion[e].output[i].exists) {
        linker.io->setOutput(e, i, linker.io->getInput(e, i, IoFieldState));
      }
    }
  }
}
```

See [Inputs and outputs](io.md).

### MQTT (`linker.mqtt`)

| Method | Description |
| --- | --- |
| `isConnected()` | 1 if connected to the broker |
| `publishMessage(topic, message)` | Publish a retained message |
| `subscribeTopic(topic)` | Subscribe to a topic |
| `publishDevice()` / `publishInputs()` | Publish device information / all inputs and outputs |
| `isWatched()` | 0 if the distant watchdog was not received for 5 minutes |
| `setPublishQos(qos)` | 0 or 1 (default 1) |

See [MQTT](mqtt.md).

### Modbus (`linker.modbus`)

`isRtuServer()`, `isTcpServer()`, `isRtuClient()`, `isTcpClient()`, `setServer(id)` and register methods,
see [Modbus client](modbusclient.md) and [Modbus server](modbusserver.md).

### RS485 (`linker.rs485`)

`send(message)`, `incoming()`, `received()`, `isSender()`, `isReceiver()`, `getEndChar()`, see [RS485](rs485.md).

### Board (`linker.board`)

| Method | Description |
| --- | --- |
| `getName()`, `isLite()`, `isWifi()` | Board type |
| `setGreen(1)`, `setRed(1)`, `setBlue(1)` | LEDs (the library also uses them) |
| `isPushed()`, `isPushDuration(min, max)` | Button |
| `pingTimeout()` | Feed the watchdog during a long task of your sketch |
| `reboot()` | Reboot |

### Serial monitor (`linker.monitor`)

| Method | Description |
| --- | --- |
| `setMessage(message, type)` | Print a message, `type` is `MonitorInfo`, `MonitorSuccess`, `MonitorFail`, `MonitorWarning`, `MonitorAction`, `MonitorReceive`, `MonitorSend`... |
| `hasIncoming()` / `getIncoming()` | Read a line sent from the serial monitor |

### Configuration (`linker.config`)

Getters and setters for each setting: `getDeviceId()` / `setDeviceId()`, `getMqttIp()` / `setMqttIp()`, ...
(see [Configuration](configuration.md)), `writeToFile()` to store it, `reset()` to go back to defaults.

Example, force RS485 receiver mode (`examples/OptaLinkerRS485Receiver`):

```cpp
linker.config->disable();
linker.config->setRs485Type(Rs485Receiver);
linker.config->setRs485Baudrate(19200);
linker.setup();
```

## Thread safety

The library loop, the OTA thread and your sketch loop run in different threads.
Reading values is safe enough for most uses; avoid calling the same module from your loop while it may be used by the library
for long operations (for example writing configuration while the web form is saved).

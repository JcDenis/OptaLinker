# Inputs and outputs

[Back to documentation](README.md)

## Numbering

As in industry, numbering starts at 0, not at 1 as printed on the device:

* The Opta board is expansion 0, first expansion is 1, second is 2, ...
* `I<expansion>.<input>` is an input, `O<expansion>.<output>` is an output.
* First input of the Opta board (printed `I1`) is `I0.0`, second output of first expansion (printed `2`) is `O1.1`.

Each input and output also has a **UID** = expansion × 100 + number:

| Name | UID | Printed on device |
| --- | --- | --- |
| I0.0 | 0 | Opta board input I1 |
| I0.7 | 7 | Opta board input I8 |
| O0.2 | 2 | Opta board relay 3 |
| I1.0 | 100 | Expansion 1 input 1 |
| O1.3 | 103 | Expansion 1 output 4 |
| I2.15 | 215 | Expansion 2 input 16 |

UIDs are used in MQTT topics, in the web interface, and as Modbus discrete inputs and coils addresses.

## Expansions

* Opta board: 8 inputs (0~10V), 4 relay outputs.
* Arduino Pro Opta Ext D16O8E: 16 inputs, 8 electromechanical relay outputs.
* Arduino Pro Opta Ext D16O8S: 16 inputs, 8 solid state relay outputs.
* Up to 5 expansions. Plug expansions and reboot: they are detected at boot and their inputs and outputs are added.
* Analog expansions are not supported yet.

## Inputs

* **Opta board**: inputs are read every 2 ms by a dedicated thread with a high priority. Pulses are counted
  even if network, web or MQTT slow down the library loop.
* **Expansions**: inputs are read by the library loop every 25 ms (poll delay, see `linker.io->setPollDelay()`),
  because their communication is too slow. Short pulses can be missed if the loop is slowed down:
  connect fast machines to the Opta board inputs.

Each input is read as a voltage, then converted to a digital state with a hysteresis:

| Board | Goes high above | Stays high above |
| --- | --- | --- |
| Opta board (0~10V inputs) | 6.5 V | 3.5 V |
| Expansions (0~24V inputs) | 16 V | 8 V |

Note: Opta board voltage is computed with a 10V full scale.

A pulse is counted on each rising edge (low to high).

### Debounce

An input changes only if it keeps its new state during `ioDebounce` milliseconds (default 10, from 0 to 250,
see [Configuration](configuration.md#inputs)): bounces of a contact are not counted. It must be:

* longer than the bounces of the contact (a few milliseconds for most relays and switches),
* shorter than the shortest pulse **and** the shortest pause between two pulses.

With 0 there is no debounce: use it only with solid state sensors, or each bounce can be counted as a pulse.
On expansions, a debounce up to the poll delay (25 ms) has no effect.

Serial command `print loop` also displays the longest reading of the board inputs and the longest delay between two readings.

## Outputs

Outputs are set by:

* MQTT topic `<base_topic><device_id>/output/set/<uid>` (see [MQTT](mqtt.md)),
* Modbus coil `<uid>` (see [Modbus server](modbusserver.md)),
* your sketch with `linker.io->setOutput(expansion, output, value)` (see [Programming](api.md)).

A pulse is counted each time an output goes from off to on.

## Values

Each input and output exposes these values:

| Field | Unit | Description |
| --- | --- | --- |
| `exists` | 0/1 | IO exists on this device |
| `uid` | | Unique ID (expansion × 100 + number) |
| `id` | | Number in its expansion (from 0) |
| `type` | | 0 = none, 1 = analog, 2 = digital, 3 = relay, 4 = PWM. Expansion D16O8S outputs are digital (solid state) |
| `state` | 0/1 | Digital state |
| `voltage` | mV | Measured voltage (inputs) |
| `update` | ms | Device uptime of last change |
| `reset` | ms | Device uptime of last partial reset |
| `pulse` | count | Total number of pulses |
| `partialPulse` | count | Number of pulses since last partial reset |
| `high` | s | Total time in high state |
| `partialHigh` | s | Time in high state since last partial reset |
| `low` | s | Total time in low state |
| `partialLow` | s | Time in low state since last partial reset |

High and low times are measured from real elapsed time, so they stay accurate even if the loop is slowed down.

## Reset

* **Partial reset** of one input or output (partial pulse, high and low counters):
  MQTT `input/reset` or `output/reset` (see [MQTT](mqtt.md)), Modbus register "partial counter reset" (see [Modbus server](modbusserver.md)),
  or `linker.io->resetInput()` / `resetOutput()`.
* **Full reset** of all inputs and outputs (all counters): "reset ALL" checkbox of the web configuration page,
  or serial command `reset io`.

## Names

Each input and output can have a name (24 characters), set in the "Names" page of the [web interface](web.md) and displayed on its home page.
Names are saved at once, without reboot.

A name belongs to a number (`I1.3`), not to a physical expansion: if the order of the expansions changes, check the names.
Names are not published to MQTT nor Modbus. `reset config` and `reset io` serial commands keep them.

## Persistence

Counters and timers are saved in the flash memory every minute and restored at boot.
Up to one minute of counting can be lost on power loss.

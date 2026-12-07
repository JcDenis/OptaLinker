# Modbus client

[Back to documentation](README.md)

As Modbus client, an OptaLinker device reads and writes registers of another Modbus device (server),
for example another OptaLinker device configured as Modbus server, or energy meters on the RS485 bus.
The library manages the connection, your sketch decides what to read and write.

## Settings

* `modbusType` = 3 (RTU client, over RS485) or 4 (TCP client, over Ethernet or WiFi).
* TCP: `modbusIp` and `modbusPort` of the server to reach.
* RTU: `rs485Baudrate` and `modbusFrame` (frame format, 8E1 by default: 8N1, 8O1, 8N2, 8E2 and 8O2 are also available).
  RS485 must be disabled (`rs485Type` = 0). Not available on Opta Lite.
  All devices on the bus must use the same baudrate and frame format.

See [Configuration](configuration.md#modbus).

## Server ID

Set the ID of the server to query (default 0) in your sketch, after `linker.setup()`:

```cpp
linker.modbus->setServer(98);
```

An OptaLinker device as Modbus RTU server uses its device ID as server ID.

## Reading and writing

All methods return an error value (-1, 0 or empty value) on failure.

| Method | Description |
| --- | --- |
| `getInputRegisters(int *response, uint16_t start, uint16_t length)` | Read `length` Input Registers into `response`, returns 1 on success |
| `getHoldingRegisters(int *response, uint16_t start, uint16_t length)` | Read Holding Registers |
| `getInputRegisterUint16(start)` / `getHoldingRegisterUint16(start)` | Read a T1 value |
| `getInputRegisterInt16(start)` / `getHoldingRegisterInt16(start)` | Read a T3 value |
| `getInputRegisterUint32(start)` / `getHoldingRegisterUint32(start)` | Read a T2 value |
| `getInputRegisterString(start)` / `getHoldingRegisterString(start)` | Read a T4 string |
| `getInputRegisterIp(start)` / `getHoldingRegisterIp(start)` | Read a T5 IPv4 |
| `setRegisterUint16(offset, value)`, `setRegisterInt16()`, `setRegisterUint32()`, `setRegisterString()`, `setRegisterIp()` | Write Holding Registers |
| `getDiscreteInput(offset)` | Read a discrete input |
| `getCoil(offset)` / `setCoil(offset, state)` | Read or write a coil, `setCoil` returns -1 on failure |

Value types (T1 ~ T5) and OptaLinker server addresses are described in [Modbus server](modbusserver.md).

### Other Modbus devices (energy meters...)

Other devices use standard Modbus types. These methods read them (`order` is optional, see below):

| Method | Description |
| --- | --- |
| `getInputRegisterSigned16(start)` / `getHoldingRegisterSigned16(start)` | Signed 16 bits integer on 1 register (two's complement) |
| `getInputRegisterUint32(start, order)` / `getHoldingRegisterUint32(start, order)` | Unsigned 32 bits integer on 2 registers |
| `getInputRegisterSigned32(start, order)` / `getHoldingRegisterSigned32(start, order)` | Signed 32 bits integer on 2 registers (two's complement) |
| `getInputRegisterFloat(start, order)` / `getHoldingRegisterFloat(start, order)` | 32 bits float on 2 registers (IEEE 754), `NAN` on failure: check with `isnan()` |

Do not use `getInputRegisterInt16()` for other devices: it reads the OptaLinker T3 type (a sign register then a value register).

32 bits values are on 2 registers, and the order of their 4 bytes A B C D (A is the most significant) depends on the device:

| `order` | Registers content | Also called |
| --- | --- | --- |
| `ModbusOrderABCD` (default) | AB, CD | high word first, big endian, Modbus standard |
| `ModbusOrderCDAB` | CD, AB | low word first, word swap |
| `ModbusOrderBADC` | BA, DC | byte swap |
| `ModbusOrderDCBA` | DC, BA | little endian |

If a value looks wrong (huge or tiny numbers), try another order. Check the registers map of the device:
addresses are sometimes given from 1 (subtract 1), or in hexadecimal.

### Several devices on the same bus

Each device on an RTU bus has its own Modbus ID. Select the device with `setServer()` before reading it:

```cpp
for (uint8_t id = 1; id <= 2; id++) {
  linker.modbus->setServer(id);
  float voltage = linker.modbus->getInputRegisterFloat(0x0000); // SDM120 voltage
}
```

`examples/OptaLinkerModbusMeters` reads several energy meters and publishes their energy on MQTT.
Address constants (`ModbusRegisterInput`, `ModbusRegisterIoLength`, `ModbusRegisterIoState`...) are available in your sketch.

## Example

`examples/OptaLinkerModbusClient` reads and writes another OptaLinker device:

```cpp
// state of input I0.1 of the server
uint16_t addr = ModbusRegisterInput
  + ((0 * ModbusRegisterInputsPerExpansion) + 1) * ModbusRegisterIoLength
  + ModbusRegisterIoState;
uint16_t state = linker.modbus->getInputRegisterUint16(addr);

// switch on output O0.2 of the server (coil = output UID)
linker.modbus->setCoil(2, 1);
```

To change the configuration of an OptaLinker server: write the Holding Registers,
write the server device password, then set "config validate" to 1 (see [Modbus server](modbusserver.md)).

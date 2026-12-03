# Modbus client

[Back to documentation](README.md)

As Modbus client, an OptaLinker device reads and writes registers of another Modbus device (server),
for example another OptaLinker device configured as Modbus server.
The library manages the connection, your sketch decides what to read and write.

## Settings

* `modbusType` = 3 (RTU client, over RS485) or 4 (TCP client, over Ethernet or WiFi).
* TCP: `modbusIp` and `modbusPort` of the server to reach.
* RTU: `rs485Baudrate` (frame format 8E1). RS485 must be disabled (`rs485Type` = 0). Not available on Opta Lite.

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

/*
 * OptaLinker
 *
 * Author: Jean-Christian Paul Denis
 * Source: https://github.com/JcDenis/OptaLinker
 *
 * see README.md file
 */

/**
 * Read several energy meters on the same RS485 bus (Modbus RTU client).
 *
 * This example reads two single phase meters with Eastron SDM120 registers
 * (float values, high word first). Check the registers map of your own meters:
 * addresses, type (float, 16 or 32 bits integer), word order and unit change from one brand to another.
 *
 * Device configuration (web page, JSON or here below):
 * - Modbus type: RTU client (3)
 * - RS485: disabled, baudrate and frame format of the meters (SDM120 default: 2400 bauds, 8N1)
 * - each meter on the bus has its own Modbus ID (here 1 and 2)
 */

#include <OptaLinker.h>

using namespace optalinker;

OptaLinker &linker = OptaLinker::getInstance();

/**
 * Modbus IDs of the meters.
 */
const uint8_t meters[] = {1, 2};

/**
 * Meter input registers (SDM120), each value is a float on 2 registers.
 */
const uint16_t RegisterVoltage = 0x0000; // V
const uint16_t RegisterCurrent = 0x0006; // A
const uint16_t RegisterPower   = 0x000C; // W
const uint16_t RegisterEnergy  = 0x0156; // kWh, total active energy

uint32_t _lastPoll = 0;

void setup() {

  /**
   * Force configuration, as for a meters reader device.
   */
  linker.config->setRs485Type(Rs485None);
  linker.config->setRs485Baudrate(2400);
  linker.config->setModbusType(ModbusRtuClient);
  linker.config->setModbusFrame(ModbusFrame8N1);

  /**
   * Setup library.
   */
  if (linker.setup()) {

    /**
     * Start library loop in a dedicated thread.
     */
    linker.thread();
  }
}

/**
 * Read a float register of the current meter and format it.
 */
String readValue(uint16_t reg, const char *unit) {
  float value = linker.modbus->getInputRegisterFloat(reg, ModbusOrderABCD);

  return isnan(value) ? String("error") : String(value, 2) + " " + unit;
}

void loop() {

  /**
   * Check if library is not stopped.
   */
  if (linker.state->isStop()) {
    Serial.println("\nLibrary is stopped !\n");

    while(1){}

  } else {

    if (!linker.modbus->isRtuClient()) {
      linker.monitor->setMessage(">>> You must configure this device as modbus RTU client <<<", MonitorReceive);

      while(1) {}
    }

    // Read all meters every 10 seconds
    if (millis() - _lastPoll > 10000) {
      _lastPoll = millis();

      for (uint8_t m = 0; m < sizeof(meters); m++) {

        // Select the meter to query, then read its values
        linker.modbus->setServer(meters[m]);

        String id = String("Meter ") + meters[m] + " : ";
        linker.monitor->setMessage(id + "voltage " + readValue(RegisterVoltage, "V"), MonitorReceive);
        linker.monitor->setMessage(id + "current " + readValue(RegisterCurrent, "A"), MonitorReceive);
        linker.monitor->setMessage(id + "power " + readValue(RegisterPower, "W"), MonitorReceive);

        // Publish energy on MQTT if connected: <base><id>/meter/<meter id>/energy
        float energy = linker.modbus->getInputRegisterFloat(RegisterEnergy, ModbusOrderABCD);
        linker.monitor->setMessage(id + "energy " + (isnan(energy) ? String("error") : String(energy, 3) + " kWh"), MonitorReceive);
        if (!isnan(energy)) {
          linker.mqtt->publishMessage(linker.config->getMqttBase() + linker.config->getDeviceId() + "/meter/" + meters[m] + "/energy", String(energy, 3));
        }

        // Give the bus a short rest between two meters
        delay(50);
      }
    }
  }
}

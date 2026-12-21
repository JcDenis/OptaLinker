/*
 * OptaLinker
 *
 * Author: Jean-Christian Paul Denis
 * Source: https://github.com/JcDenis/OptaLinker
 *
 * @see OptaLinker.h
 * @see README.md file
 */

#ifndef OPTALINKER_ENUM_H
#define OPTALINKER_ENUM_H

#include <Arduino.h>

namespace optalinker {

/**
 * Monitor message type.
 */
enum MonitorType {
  MonitorNone = 0,
  MonitorInfo,
  MonitorSuccess,
  MonitorFail,
  MonitorWarning,
  MonitorAction,
  MonitorLock,
  MonitorStop,
  MonitorReceive,
  MonitorSend,
  MonitorConfig,
  MonitorPlus,
  MonitorMinus,
};

/**
 * Icons used in monitor message.
 */
static const String MonitorTypeIcons[] = { "", "➡️", "✅", "❌", "⚠️", "⚪️", "🔒", "⛔", "🔍", "🚀", "📝", "➕", "➖" };

/**
 * Board type.
 */
enum BoardType {
  BoardNone = 0,
  BoardRs485,
  BoardWifi,
  BoardLite
};

/**
 * RS485 usage type.
 */
enum Rs485Type {
  Rs485None = 0,
  Rs485Receiver,
  Rs485Sender
};

/**
 * Modbus usage type.
 */
enum ModbusType {
  ModbusNone = 0,
  ModbusRtuServer,
  ModbusTcpServer,
  ModbusRtuClient,
  ModbusTcpClient
};

/**
 * Modbus RTU serial frame format (data bits, parity, stop bits).
 */
enum ModbusFrame {
  ModbusFrame8E1 = 0, // default, Modbus standard
  ModbusFrame8N1,
  ModbusFrame8O1,
  ModbusFrame8N2,
  ModbusFrame8E2,
  ModbusFrame8O2
};

/**
 * Word and byte order of 32 bits values read from other Modbus devices.
 *
 * A B C D are the 4 bytes of the value, A is the most significant one.
 */
enum ModbusOrder {
  ModbusOrderABCD = 0, // high word first, big endian (Modbus standard, OptaLinker)
  ModbusOrderCDAB,     // low word first (word swap)
  ModbusOrderBADC,     // high word first, bytes swapped in words (byte swap)
  ModbusOrderDCBA      // low word first, bytes swapped in words (little endian)
};

/**
 * Network connection type.
 */
enum NetworkType {
  NetworkNone = 0,
  NetworkEthernet,    // Ethernet
  NetworkStandard,    // Wifi STA
  NetworkAccessPoint  // Wifi AP
};

/**
 * Library execution status type.
 */
enum StateType {
  StateStop = 0,
  StateFreeze,
  StateSetup,
  StateRun
};

/**
 * OTA firmware update status.
 */
enum OtaType {
  OtaNone = 0,  // never done
  OtaRequest,   // update requested
  OtaSkip,      // up to date
  OtaSuccess,   // updated successfully
  OtaOngoing,   // ongoing update
  OtaFail       // update failed
};

/**
 * Result of the last reading of the firmware version file.
 */
enum OtaFileType {
  OtaFileOk = 0,      // read, or no firmware URL
  OtaFileConnection,  // no connection to the server
  OtaFileStatus,      // HTTP error, for example 404 not found
  OtaFileEmpty,       // empty answer
  OtaFileInvalid      // answer is not a version file
};

/**
 * Input/Output type.
 */
enum IoType {
  IoNone = 0,
  IoAnalog,
  IoDigital,
  IoRelay,
  IoPwm
};

/**
 * Input/Ouput description field.
 */
enum IoField {
  IoFieldExists = 0,
  IoFieldType,
  IoFieldState,
  IoFieldVoltage,
  IoFieldUpdate,
  IoFieldReset,
  IoFieldPulse,
  IoFieldPartialPulse,
  IoFieldHigh,
  IoFieldPartialHigh,
  IoFieldTickHigh,
  IoFieldLow,
  IoFieldPartialLow,
  IoFieldTickLow
};

/**
 * Input/Output description structure.
 */
struct IoStruct {
  uint8_t exists;
  uint16_t uid;
  uint16_t id; // eii, eoo
  IoType type;
  uint8_t state;
  int voltage;
  uint32_t update;
  uint32_t reset;
  uint32_t pulse;
  uint32_t partialPulse;
  uint32_t high;
  uint32_t partialHigh;
  uint32_t tickHigh; // high time not yet counted in high (ms)
  uint32_t low;
  uint32_t partialLow;
  uint32_t tickLow;  // low time not yet counted in low (ms)
  uint32_t lastTick; // last timers update time (ms)
  uint8_t pending;       // state change waiting for debounce
  uint32_t pendingTime;  // start time of the pending state change (ms)
};

/**
 * Expension type.
 */
enum ExpansionType {
  ExpansionNone = 0,
  ExpansionDmec,
  ExpansionDsts,
  ExpansionAnalog
};

/**
 * Expansion decription structure.
 */
struct ExpansionStruct {
  uint8_t exists;
  uint8_t id;
  String name;
  ExpansionType type;
  IoStruct input[16];
  IoStruct output[8];
};


/**
 * Modbus InputRegisters and HoldingRegisters addresses and offset.
 *
 * Types:
 * * T1 : uint16 : 1 offset
 * * T2 : uint32 : 2 offsets
 * * T3 : int16  : 2 offsets : first offset is sign, second offset is absolute value as uint16
 * * T4 : string : 49 offsets : first offset is length of the string, next offsets are the string char by char
 * * T5 : IPv4   : 4 offsets : One offset per Ip bloc
 */

// Groups starting offset and length definition
constexpr uint16_t ModbusRegisterAddress         = 10000; // 10011 to 10019 empty. This address MUST never change through firmware versions
constexpr uint16_t ModbusRegisterFirmware        = 10020; // 10074 to 10079 empty
constexpr uint16_t ModbusRegisterDevice          = 10080; // 10184 to 10189 empty
constexpr uint16_t ModbusRegisterNetwork         = 10190; // 10308 to 10309 empty
constexpr uint16_t ModbusRegisterRs485           = 10310; // 10315 to 10319 empty
constexpr uint16_t ModbusRegisterModbus          = 10320; // 10327 to 10329 empty
constexpr uint16_t ModbusRegisterMqtt            = 10330; // 10487 to 10489 empty
constexpr uint16_t ModbusRegisterExpansion       = 10490; // 10543, 10544, 10598, 10599, 10653, 10654, 10708, 10709, 10763, 10764, 10818, 10819 empty
constexpr uint16_t ModbusRegisterInput           = 10820; // 6 expansions * 16 inputs * 20 = 1920 registers, last offset of each input is empty
constexpr uint16_t ModbusRegisterOutput          = 12740; // 6 expansions * 8 outputs * 20 = 960 registers, last offset of each output is empty. END 13700
constexpr uint16_t ModbusRegisterExpansionLength = 55;
constexpr uint16_t ModbusRegisterIoLength        = 20;
constexpr uint16_t ModbusRegisterTotalLength     = 3700;
constexpr uint16_t ModbusRegisterInputsPerExpansion  = 16; // Inputs slots per expansion in registers (even if expansion has less inputs)
constexpr uint16_t ModbusRegisterOutputsPerExpansion = 8;  // Outputs slots per expansion in registers (even if expansion has less outputs)
constexpr uint16_t ModbusBitsPerExpansion            = 100; // Discrete inputs and coils are addressed by io uid (expansion * 100 + io number)

// Offset starting at address ModbusRegisterAddress
constexpr uint16_t ModbusRegisterAddressExpansionLength = 0;
constexpr uint16_t ModbusRegisterAddressIoLength        = 1;
constexpr uint16_t ModbusRegisterAddressFirmware        = 2;
constexpr uint16_t ModbusRegisterAddressExpansion       = 3;
constexpr uint16_t ModbusRegisterAddressInput           = 4;
constexpr uint16_t ModbusRegisterAddressOutput          = 5;
constexpr uint16_t ModbusRegisterAddressDevice          = 6;
constexpr uint16_t ModbusRegisterAddressNetwork         = 7;
constexpr uint16_t ModbusRegisterAddressRs485           = 8;
constexpr uint16_t ModbusRegisterAddressModbus          = 9;
constexpr uint16_t ModbusRegisterAddressMqtt            = 10;
// next 11

// Offset starting at address ModbusRegisterFirmware
constexpr uint16_t ModbusRegisterVersionMajor    = 0;  // T1
constexpr uint16_t ModbusRegisterVersionMinor    = 1;  // T1
constexpr uint16_t ModbusRegisterVersionRevision = 2;  // T1
constexpr uint16_t ModbusRegisterConfigValidate  = 3;  // T1, value 0~1, for holding register only, set to 1 to announce end of configuration update. (board reboot after)
constexpr uint16_t ModbusRegisterConfigPassword  = 4;  // T4, Before setting ModbusRegisterConfigValidate, you MUST confirm device password here
constexpr uint16_t ModbusRegisterOtaVersion      = 54; // T2, in form of concat version like 10302
// next 56

// Offset starting at address ModbusRegisterDevice
constexpr uint16_t ModbusRegisterDeviceId       = 0;  // T1, value 0~254
constexpr uint16_t ModbusRegisterTimeOffset     = 1;  // T3, value -24~24
constexpr uint16_t ModbusRegisterDeviceUser     = 3;  // T4
constexpr uint16_t ModbusRegisterDevicePassword = 53; // T4
constexpr uint16_t ModbusRegisterDeviceIoDebounce = 103; // T1, value 0~250
// next 103

// Offset starting at address ModbusRegisterNetwork
constexpr uint16_t ModbusRegisterNetworkIp       = 0;  // T5
constexpr uint16_t ModbusRegisterNetworkGateway  = 4;  // T5
constexpr uint16_t ModbusRegisterNetworkSubnet   = 8;  // T5
constexpr uint16_t ModbusRegisterNetworkDns      = 12; // T5
constexpr uint16_t ModbusRegisterNetworkDhcp     = 16; // T1, value 0~1
constexpr uint16_t ModbusRegisterNetworkWifi     = 17; // T1, value 0~1
constexpr uint16_t ModbusRegisterNetworkSsid     = 18; // T4
constexpr uint16_t ModbusRegisterNetworkPassword = 68; // T4
// next 118

// Offset starting at address ModbusRegisterRs485
constexpr uint16_t ModbusRegisterRs485Type     = 0; // T1, see Rs485Type
constexpr uint16_t ModbusRegisterRs485Baudrate = 1; // T2
constexpr uint16_t ModbusRegisterRs485ToMqtt   = 3; // T1, value 0~1
constexpr uint16_t ModbusRegisterRs485EndChar  = 4; // T1, value 0~255
// next 5

// Offset starting at address ModbusRegisterModbus
constexpr uint16_t ModbusRegisterModbusType = 0; // T1, see ModbusType
constexpr uint16_t ModbusRegisterModbusIp   = 1; // T5
constexpr uint16_t ModbusRegisterModbusPort = 5; // T1
constexpr uint16_t ModbusRegisterModbusFrame = 6; // T1, see ModbusFrame
// next 7

// Offset starting at address ModbusRegisterMqtt
constexpr uint16_t ModbusRegisterMqttIp       = 0;   // T5
constexpr uint16_t ModbusRegisterMqttPort     = 4;   // T1
constexpr uint16_t ModbusRegisterMqttInterval = 5;   // T2
constexpr uint16_t ModbusRegisterMqttUser     = 7;   // T4
constexpr uint16_t ModbusRegisterMqttPassword = 57;  // T4
constexpr uint16_t ModbusRegisterMqttBase     = 107; // T4
// next 157

// Offset starting at address ModbusRegisterExpansion + (expension number * ModbusRegisterExpansionLength)
constexpr uint16_t ModbusRegisterExpansionExists = 0; // T1
constexpr uint16_t ModbusRegisterExpansionId     = 1; // T1
constexpr uint16_t ModbusRegisterExpansionType   = 2; // T1, See ExpansionType
constexpr uint16_t ModbusRegisterExpansionName   = 3; // T4
// next 53

// Offset starting at address ModbusRegisterInput + ((expansion number * ModbusRegisterInputsPerExpansion) + input number) * ModbusRegisterIoLength
// Offset starting at address ModbusRegisterOutput + ((expansion number * ModbusRegisterOutputsPerExpansion) + output number) * ModbusRegisterIoLength
constexpr uint16_t ModbusRegisterIoExists       = 0;  // T1, value 0~1
constexpr uint16_t ModbusRegisterIoUid          = 1;  // T1, value 0~516
constexpr uint16_t ModbusRegisterIoId           = 2;  // T1, value 0~16
constexpr uint16_t ModbusRegisterIoType         = 3;  // T1, see IoType
constexpr uint16_t ModbusRegisterIoState        = 4;  // T1, value 0~1
constexpr uint16_t ModbusRegisterIoVoltage      = 5;  // T1, value 0~24000 (env)
constexpr uint16_t ModbusRegisterIoUpdate       = 6;  // T2
constexpr uint16_t ModbusRegisterIoReset        = 8;  // T2
constexpr uint16_t ModbusRegisterIoPulse        = 10; // T2
constexpr uint16_t ModbusRegisterIoPartialPulse = 12; // T2
constexpr uint16_t ModbusRegisterIoHigh         = 14; // T2
constexpr uint16_t ModbusRegisterIoPartialHigh  = 16; // T2
constexpr uint16_t ModbusRegisterIoPartialReset = 18; // T1, value 0~1, for holding register only, Expension e input i reset partial counters
// next 19


/**
 * Serial monitor messages.
 */

// Main class
constexpr char LabelOptaLinkerLoop[]             = "Setup completed for firmware ";
constexpr char LabelOptaLinkerThread[]           = "Starting threaded loop";
constexpr char LabelOptaLinkerApply[]            = "You must reboot device";
constexpr char LabelOptaLinkerUpdate[]           = "Processing OTA update, this may take a while...";
constexpr char LabelOptaLinkerBenchmarkStart[]   = "Getting loop time";
constexpr char LabelOptaLinkerBenchmarkLine[]    = "Loops per second: ";
constexpr char LabelOptaLinkerBenchmarkAverage[] = "Average of loops per second: ";

// Monitor
constexpr char LabelMonitorSetup[]     = "\n+—————————————————————————————————————+\n| Arduino Opta Industrial IoT gateway |\n+—————————————————————————————————————+\n";
constexpr char LabelMonitorReceive[]   = "Receiving message from serial monitor: ";
constexpr char LabelMonitorHeartbeat[] = "I'm alive";

// Board
constexpr char LabelBoardSetup[]          = "Configuring board";
constexpr char LabelBoardReboot[]         = "Rebooting device";
constexpr char LabelBoardStop[]           = "Opta process failed and stopped";
constexpr char LabelBoardTimeout[]        = "Set watchdog timeout to: ";
constexpr char LabelBoardFreeze[]         = "Entering freeze mode";
constexpr char LabelBoardUnfreeze[]       = "Exiting freeze mode, duration: ";
constexpr char LabelBoardName[]           = "Board name: ";
constexpr char LabelBoardNameNone[]       = "Unknown board name ";
constexpr char LabelBoardNameLite[]       = "Arduino OPTA Lite -- AFX00003";
constexpr char LabelBoardNameRs485[]      = "Arduino OPTA RS485 - AFX00001";
constexpr char LabelBoardNameWifi[]       = "Arduino OPTA Wifi -- AFX00002";
constexpr char LabelBoardButtonDuration[] = "Button was activated: ";

// Store
constexpr char LabelStoreSetup[]           = "Configuring flash memory";
constexpr char LabelStoreReadFail[]        = "Failed to read stored file";
constexpr char LabelStoreInitFail[]        = "QSPI initialization failed";
constexpr char LabelStoreErase[]           = "Erasing partitions, please wait...";
constexpr char LabelStoreExisting[]        = "Existing partition: ";
constexpr char LabelStoreFormat[]          = "Formatting partition: ";
constexpr char LabelStoreFormatFail[]      = "Error formatting partition: ";
constexpr char LabelStoreFirmware[]        = "Flashing firmware";
constexpr char LabelStoreFirmwareFail[]    = "Error writing firmware data";
constexpr char LabelStoreCertificate[]     = "Flashing certificate";
constexpr char LabelStoreCertificateFail[] = "Error writing certificates";
constexpr char LabelStorehMapped[]         = "Flashing memory mapped WiFi firmware";
constexpr char LabelStoreMappedFail[]      = "Error writing memory mapped firmware";

// Config
constexpr char LabelConfigSetup[]              = "Configuring parameters";
constexpr char LabelConfigHold[]               = "Hold for 5 seconds the user button to fully reset device. Waiting...";
constexpr char LabelConfigReset[]              = "Resetting device configuration";
constexpr char LabelConfigJsonRead[]           = "Reading configuration from JSON";
constexpr char LabelConfigJsonReadFail[]       = "Failed to parse JSON";
constexpr char LabelConfigJsonReadUncomplete[] = "Missing required keys in JSON";
constexpr char LabelConfigDefaultRead[]        = "Loading default configuration";
constexpr char LabelConfigFileWrite[]          = "Writing configuration to flash memory";
constexpr char LabelConfigFileRead[]           = "Reading configuration from flash memory";
constexpr char LabelConfigFileFail[]           = "Configuration file not found";
constexpr char LabelConfigSetDeviceId[]        = "Set device id to: ";
constexpr char LabelConfigSetDeviceUser[]      = "Set device user to: ";
constexpr char LabelConfigSetIoDebounce[]      = "Set inputs debounce to: ";
constexpr char LabelConfigSetDevicePassword[]  = "Set device password to: ";
constexpr char LabelConfigSetTimeOffset[]      = "Set time offset to: ";
constexpr char LabelConfigSetTimeServer[]      = "Set time server to: ";
constexpr char LabelConfigSetRs485Type[]       = "Set RS485 mode: ";
constexpr char LabelConfigSetRs485Baudrate[]   = "Set RS485 baudrate to: ";
constexpr char LabelConfigSetRs485ToMqtt[]     = "Set RS485 to MQTT to: ";
constexpr char LabelConfigSetRs485EndChar[]    = "Set RS485 end of message character to: ";
constexpr char LabelConfigSetNetworkIp[]       = "Set network IP to: ";
constexpr char LabelConfigSetNetworkGateway[]  = "Set network Gateway to: ";
constexpr char LabelConfigSetNetworkSubnet[]   = "Set network Subnet to: ";
constexpr char LabelConfigSetNetworkDns[]      = "Set network DNS to: ";
constexpr char LabelConfigSetNetworkDhcp[]     = "Set network DHCP to: ";
constexpr char LabelConfigSetNetworkWifi[]     = "Set network Wifi to: ";
constexpr char LabelConfigSetNetworkSsid[]     = "Set network SSID to: ";
constexpr char LabelConfigSetNetworkPassword[] = "Set network password to: ";
constexpr char LabelConfigSetMqttIp[]          = "Set MQTT server IP: ";
constexpr char LabelConfigSetMqttPort[]        = "Set MQTT server port: ";
constexpr char LabelConfigSetMqttUser[]        = "Set MQTT user: ";
constexpr char LabelConfigSetMqttPassword[]    = "Set MQTT password: ";
constexpr char LabelConfigSetMqttBase[]        = "Set MQTT base topic: ";
constexpr char LabelConfigSetMqttInterval[]    = "Set MQTT interval: ";
constexpr char LabelConfigSetModbusType[]      = "Set Modbus mode: ";
constexpr char LabelConfigSetModbusFrame[]     = "Set Modbus RTU frame format: ";
constexpr char LabelConfigSetModbusIp[]        = "Set distant Modbus TCP server IP: ";
constexpr char LabelConfigSetModbusPort[]      = "Set distant Modbus TCP server port: ";
constexpr char LabelConfigSetUpdateUrl[]       = "Set OTA update URL: ";

// Io
constexpr char LabelIoSetup[]           = "Configuring IO";
constexpr char LabelIoPoll[]            = "Set inputs poll delay to: ";
constexpr char LabelIoThread[]          = "Starting board inputs thread";
constexpr char LabelIoNames[]           = "Storing inputs and outputs names to flash memory";
constexpr char LabelIoNamesFail[]       = "Failed to load inputs and outputs names";
constexpr char LabelIoSample[]          = "Board inputs reading: ";
constexpr char LabelIoExpansionNum[]    = "Number of expansions found: ";
constexpr char LabelIoExpansionName[]   = "Expansion ";
constexpr char LabelIoExpansionNone[]   = "Unknown expansion name ";
constexpr char LabelIoExpansionDmec[]   = "Arduino Pro Opta Ext D16O8E - AFX00005 ";
constexpr char LabelIoExpansionDsts[]   = "Arduino Pro Opta Ext D16O8S - AFX00006";
constexpr char LabelIoExpansionAnalog[] = "Arduino Pro Opta Ext A06O2 - AFX00007 ";
constexpr char LabelIoClear[]           = "Resetting all IO counters";
constexpr char LabelIoStore[]           = "Storing inputs and outputs values to flash memory";

// Network
constexpr char LabelNetworkSetup[]              = "Configuring network";
constexpr char LabelNetworkTimeout[]            = "Set network connection timeout to: ";
constexpr char LabelNetworkPoll[]               = "Set network poll delay to: ";
constexpr char LabelNetworkMode[]               = "Set network mode as: ";
constexpr char LabelNetworkHostname[]           = "Network host name: ";
constexpr char LabelNetworkFail[]               = "Communication with network module failed";
constexpr char LabelNetworkDhcpIp[]             = "DHCP attributed IP is: ";
constexpr char LabelNetworkStaticIp[]           = "Using static IP: ";
constexpr char LabelNetworkSsid[]               = "Using SSID and password: ";
constexpr char LabelNetworkApFail[]             = "Failed to create Wifi Access Point";
constexpr char LabelNetworkApSuccess[]          = "Wifi access point listening";
constexpr char LabelNetworkApConnect[]          = "Device connected to Access Point";
constexpr char LabelNetworkApDisconnect[]       = "Device disconnected from Access Point";
constexpr char LabelNetworkEthernetFail[]       = "Network connection failed";
constexpr char LabelNetworkEthernetSuccess[]    = "Network connected with IP: ";
constexpr char LabelNetworkEthernet[]           = "Connecting Ethernet network";
constexpr char LabelNetworkEthernetConnect[]    = "Ethernet cable connected";
constexpr char LabelNetworkEthernetDisconnect[] = "Ethernet cable disconnected";
constexpr char LabelNetworkSta[]                = "Connecting Wifi Standard network";
constexpr char LabelNetworkStaFail[]            = "Failed to connect Wifi";
constexpr char LabelNetworkStaSuccess[]         = "Wifi connected";
constexpr char LabelNetworkStaDisconnect[]      = "Wifi disconnected";

// Clock
constexpr char LabelClockServer[]        = "Using NTP server: ";
constexpr char LabelClockUpdate[]        = "Configuring local time from NTP server: ";
constexpr char LabelClockUpdateFail[]    = "Failed to update local time";
constexpr char LabelClockUpdateSuccess[] = "Time set to: ";


// RS485
constexpr char LabelRs485Setup[] = "Configuring RS485 at baudrate: ";

// Modbus
constexpr char LabelModbusSetup[]             = "Configuring Modbus";
constexpr char LabelModbusNone[]              = "Modbus is disabled";
constexpr char LabelModbusTcpClient[]         = "Modbus set as TCP client";
constexpr char LabelModbusTcpServer[]         = "Modbus set as TCP server";
constexpr char LabelModbusClientFail[]        = "Modbus TCP Client failed to connect";
constexpr char LabelModbusRtuClient[]         = "Modbus set as RTU client";
constexpr char LabelModbusRtuServer[]         = "Modbus set as RTU server";
constexpr char LabelModbusEthernetServer[]    = "Creating Modbus Ethernet server";
constexpr char LabelModbusWifiServer[]        = "Creating Modbus Wifi server";
constexpr char LabelModbusBeginFail[]         = "Failed to start Modbus";
constexpr char LabelModbusRegisterParse[]     = "Parsing Modbus HoldingRegisters";
constexpr char LabelModbusRegisterMissmatch[] = "Modbus HoldingRegisters password missmatch";
constexpr char LabelModbusRegisterLocked[]    = "Modbus configuration locked for 1 minute after 3 wrong passwords";
constexpr char LabelModbusOtaRequest[]     = "OTA update requested, new configuration will be applied on next boot";
constexpr char LabelModbusClientConnect[]     = "Modbus client connected for request";
constexpr char LabelModbusClientKick[]        = "Modbus server kicks client";

// MQTT
constexpr char LabelMqttSetup[]         = "Configuring MQTT client for server: ";
constexpr char LabelMqttBroker[]        = "Connecting to MQTT broker";
constexpr char LabelMqttBrokerFail[]    = "Failed to connect to MQTT broker";
constexpr char LabelMqttBrokerSuccess[] = "MQTT broker found";
constexpr char LabelMqttSubscribe[]     = "Subcribed to MQTT topic: ";
constexpr char LabelMqttReceive[]       = "Receiving MQTT command: ";
constexpr char LabelMqttPublishDevice[] = "Publishing device informations to MQTT";
constexpr char LabelMqttPublishInputs[]  = "Publishing inputs informations to MQTT";
constexpr char LabelMqttPublishInput[]  = "Publishing an input informations to MQTT";
constexpr char LabelMqttPublishOutput[]  = "Publishing an output informations to MQTT";

// Web server
constexpr char LabelWebSetup[]            = "Configuring web server";
constexpr char LabelWebStart[]            = "Starting Web server";
constexpr char LabelWebStop[]             = "Stopping Web server";
constexpr char LabelWebRandomFail[]       = "Failed to get random numbers, web server is not started";
constexpr char LabelWebAuthFail[]         = "Wrong web login or password";
constexpr char LabelWebAuthLocked[]       = "Too many wrong web passwords, locked for 1 minute";
constexpr char LabelWebOrigin[]           = "Web request from another site refused";
constexpr char LabelWebConfig[]           = "Parsing received configuration";
constexpr char LabelWebConfigFail[]       = "Failed to load configuration from response";
constexpr char LabelWebConfigFailUser[]   = "Missing device user";
constexpr char LabelWebConfigKeepDevice[] = "Get previous device password";
constexpr char LabelWebConfigKeepWifi[]   = "Get previous Wifi password";
constexpr char LabelWebConfigKeepMqtt[]   = "Get previous MQTT password";

// OTA update
constexpr char LabelUpdateCheck[]          = "Checking OTA update";
constexpr char LabelUpdateUpgrade[]        = "Higher version bootloader required to perform OTA.\nPlease update the bootloader.\nFile -> Examples -> STM32H747_System -> STM32H747_manageBootloader";
constexpr char LabelUpdateVersionFile[]     = "Firmware version from version file: ";
constexpr char LabelUpdateVersionFileFail[] = "No firmware version file: ";
constexpr char LabelUpdateFileConnection[]  = "no connection to the server, check protocol, address and port, error ";
constexpr char LabelUpdateFileStatus[]      = "server answers HTTP error ";
constexpr char LabelUpdateFileEmpty[]       = "empty answer";
constexpr char LabelUpdateFileInvalid[]     = "answer is not a version file";
constexpr char LabelUpdateHashOk[]          = "Firmware fingerprint verified: ";
constexpr char LabelUpdateHashNone[]        = "No firmware fingerprint to verify, SHA-256: ";
constexpr char LabelUpdateHashFail[]        = "Wrong firmware fingerprint, update canceled. SHA-256: ";
constexpr char LabelUpdateNone[]           = "No new OTA firmware version";
constexpr char LabelUpdateBeginFail[]      = "Failed to begin OTA firmware ";
constexpr char LabelUpdateDownload[]       = "Starting OTA download ";
constexpr char LabelUpdateDownloadFail[]   = "Failed to download OTA firmware ";
constexpr char LabelUpdateProgress[]       = "OTA download: ";
constexpr char LabelUpdateStalled[]        = "OTA download stalled, no data received for 60s";
constexpr char LabelUpdateResume[]         = "OTA download interrupted, resume at byte ";
constexpr char LabelUpdateRestart[]        = "Server does not resume downloads, restart from the beginning";
constexpr char LabelUpdateHttpStatus[]     = "OTA download, unexpected HTTP status ";
constexpr char LabelUpdateUncompress[]     = "Decompressing LZSS compressed file";
constexpr char LabelUpdateUncompressFail[] = "Failed to uncompress OTA firmware ";
constexpr char LabelUpdateBootloader[]     = "Storing parameters for firmware update in bootloader";
constexpr char LabelUpdateBootloaderFail[] = "Failed to set up bootlader ";
constexpr char LabelUpdateSuccess[]        = "Performing a reset after which the bootloader will update the firmware";
constexpr char LabelUpdateRevision[]       = "OTA firmware revision: ";
constexpr char LabelUpdateState[]          = "OTA firwmare update status: ";

} // namespace optalinker

#endif // #ifndef OPTALINKER_ENUM_H
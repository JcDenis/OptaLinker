/*
 * OptaLinker
 *
 * Author: Jean-Christian Paul Denis
 * Source: https://github.com/JcDenis/OptaLinker
 *
 * @see OptaLinker.h
 * @see README.md file
 */

#ifndef OPTALINKER_IO_H
#define OPTALINKER_IO_H

#include <OptaBlue.h>

#include "OptaLinkerModule.h"

namespace optalinker {

class OptaLinkerState;
class OptaLinkerMonitor;
class OptaLinkerBoard;
class OptaLinkerConfig;

/**
 * OptaLinker Library inputs/outputs module.
 *
 * Manage board and expansions inputs and outputs.
 */
class OptaLinkerIo : public OptaLinkerModule {

private:
  OptaLinkerState &state;
  OptaLinkerMonitor &monitor;
  OptaLinkerBoard &board;
  OptaLinkerStore &store;
  OptaLinkerConfig &config;

  /*const*/ uint32_t BoardInputs[8] = { A0, A1, A2, A3, A4, A5, A6, A7 };      // I1, I2, I3, I4, I5, I6, I7, I8
  /*const*/ uint32_t BoardOutputs[4] = { D0, D1, D2, D3 };                     // O1, O2, O3, O4
  /*const*/ uint32_t BoardOutputsLeds[4] = { LED_D0, LED_D1, LED_D2, LED_D3 }; // O1, O2, O3, O4

  /**
   * Memorized if it is time to poll io.
   */
  uint8_t _isPoll = 0;

  /**
   * io poll delay: expansions reading, and display of changes. Board inputs are read faster, see SamplePeriod.
   */
  uint32_t _pollDelay = 25;

  /**
   * Last poll time.
   */
  uint32_t _pollLast = 0;

  /**
   * Last store time.
   */
  uint32_t _storeLast = 0;

  /**
   * Number of expansion (including main board).
   */
  uint8_t _expansionsNum = 0;

  /**
   * Expansions stack with their IO (including main baord).
   */
  ExpansionStruct _expansion[OPTA_CONTROLLER_MAX_EXPANSION_NUM + 1];

  /**
   * Delay between two readings of the board inputs, in milliseconds.
   */
  static const uint32_t SamplePeriod = 2;

  /**
   * Board inputs thread is started.
   */
  uint8_t _sampleStarted = 0;

  /**
   * Time of the last board inputs reading (us).
   */
  uint32_t _sampleLast = 0;

  /**
   * Longest duration of a board inputs reading (us), since last display.
   */
  uint32_t _sampleMax = 0;

  /**
   * Longest delay between two board inputs readings (us), since last display.
   */
  uint32_t _sampleGap = 0;

  /**
   * Last displayed state of inputs.
   */
  uint8_t _displayedState[OPTA_CONTROLLER_MAX_EXPANSION_NUM + 1][16] = {};

  /**
   * Last displayed total of pulses of inputs.
   */
  uint32_t _displayedPulse[OPTA_CONTROLLER_MAX_EXPANSION_NUM + 1][16] = {};

  /**
   * Names given to inputs (0 to 15) then outputs (16 to 23) of each expansion, empty if not set.
   *
   * Not in IoStruct: names are not used by the board inputs thread.
   */
  String _names[OPTA_CONTROLLER_MAX_EXPANSION_NUM + 1][24];

  /**
   * Maximum length of a name, in bytes (an accented letter is 2 bytes in UTF-8).
   */
  static const uint8_t MaxNameLength = 48;

  /**
   * Remove control characters of a name and limit its length, without cutting an UTF-8 character.
   *
   * @param   name  The name
   *
   * @return  The clean name
   */
  String cleanName(const String &name) {
    String clean;
    for (size_t i = 0; i < name.length(); i++) {
      if ((uint8_t)name[i] >= 0x20 && name[i] != 0x7F) {
        clean += name[i];
      }
    }
    clean.trim();
    if (clean.length() > MaxNameLength) {
      size_t length = MaxNameLength;
      while (length > 0 && ((uint8_t)clean[length] & 0xC0) == 0x80) {
        length--;
      }
      clean = clean.substring(0, length);
    }

    return clean;
  }

  /**
   * Lock of OptaController: expansions are used by library loop and sketch loop, and it is not thread safe.
   *
   * Not the same lock as the io values: an expansion can take a long time to answer, board inputs must not wait for it.
   * When both are required, this one must be locked first.
   */
  rtos::Mutex _controllerMutex;

  /**
   * Update an io high and low timers in second.
   *
   * Elapsed real time since previous update is added to the timer of the current io state,
   * so timers stay accurate even if loop is slowed down (network, web, modbus...).
   * Must be called BEFORE changing io state.
   *
   * @param   ios   The expansion io
   * @param   now   The current time (ms)
   */
  void tick(IoStruct &ios, uint32_t now) {
    if (!ios.exists) {

      return;
    }

    // First update: only start counting
    if (ios.lastTick == 0) {
      ios.lastTick = now;

      return;
    }

    uint32_t elapsed = now - ios.lastTick;
    ios.lastTick = now;

    if (ios.state) {
      ios.tickHigh += elapsed;
      uint32_t seconds = ios.tickHigh / 1000;
      if (seconds > 0) {
        ios.tickHigh -= seconds * 1000;
        ios.high += seconds;
        ios.partialHigh += seconds;
      }
    } else {
      ios.tickLow += elapsed;
      uint32_t seconds = ios.tickLow / 1000;
      if (seconds > 0) {
        ios.tickLow -= seconds * 1000;
        ios.low += seconds;
        ios.partialLow += seconds;
      }
    }
  }

  /**
   * Update an input from its measured voltage: timers, state and pulses.
   *
   * Io values must be locked.
   *
   * @param   ios       The input
   * @param   voltage   The measured voltage (mV)
   * @param   high      The voltage to go to high state (mV)
   * @param   low       The voltage to stay in high state (mV)
   * @param   now       The current time (ms)
   * @param   debounce  Time to keep a new state before accepting it (ms)
   */
  void updateInput(IoStruct &ios, uint16_t voltage, uint16_t high, uint16_t low, uint32_t now, uint32_t debounce) {
    ios.voltage = voltage;

    // state, take into account module voltage and previous state
    uint8_t value = voltage > (ios.state ? low : high) ? 1 : 0;

    // high/low timers (before state change)
    tick(ios, now);

    if (value == ios.state) {
      ios.pending = 0;

      return;
    }

    // debounce
    if (!ios.pending) {
      ios.pending = 1;
      ios.pendingTime = now;
    }
    if (now - ios.pendingTime < debounce) {

      return;
    }
    ios.pending = 0;

    // pulse
    if (value) {
      ios.pulse++;
      ios.partialPulse++;
    }

    // state
    ios.state = value;
    ios.update = now;
  }

  /**
   * Read the board inputs.
   *
   * Called by the board inputs thread. It interrupts the library loop, so it must stay short:
   * no message, no network, no expansion here.
   */
  void sampleBoard() {
    const uint32_t start = micros();
    uint16_t voltage[8];
    for (uint8_t i = 0; i < 8; i++) {
      // analog, convert input state into mV
      voltage[i] = (int)(analogRead(BoardInputs[i]) * 10.0 / 4095.0 * 1000);
    }

    const uint32_t now = millis();
    lock();
    for (uint8_t i = 0; i < 8; i++) {
      if (_expansion[0].input[i].exists) {
        // main board is 0~10V
        updateInput(_expansion[0].input[i], voltage[i], 6500, 3500, now, config.getIoDebounce());
      }
    }

    // statistics
    const uint32_t end = micros();
    if (end - start > _sampleMax) {
      _sampleMax = end - start;
    }
    if (_sampleLast != 0 && start - _sampleLast > _sampleGap) {
      _sampleGap = start - _sampleLast;
    }
    _sampleLast = start;
    unlock();
  }

  /**
   * Start the board inputs thread.
   *
   * With a higher priority than other threads, inputs are read even if network, web or MQTT slow down the library loop.
   */
  void startSample() {
    if (!_sampleStarted) {
      _sampleStarted = 1;
      monitor.setMessage(LabelIoThread, MonitorAction);

      static OptaLinkerIo *instance = this; // rtos::Thread.start() requires a static callback
      static rtos::Thread sampleThread(osPriorityHigh, OS_STACK_SIZE, nullptr, "inputs");
      sampleThread.start([]() {
        while (true) {
          if (instance->_pollDelay > 0) {
            instance->sampleBoard();
          }
          rtos::ThisThread::sleep_for(std::chrono::milliseconds(SamplePeriod));
        }
      });
    }
  }

  /**
   * Read inputs of an expansion.
   *
   * @param   n     The expansion number for OptaController (from 0, without main board)
   * @param   now   The current time (ms)
   */
  void readExpansion(uint8_t n, uint32_t now) {
    uint8_t e = n + 1;
    uint16_t voltage[OPTA_DIGITAL_IN_NUM] = {};

    _controllerMutex.lock();
    DigitalMechExpansion expDmec = OptaController.getExpansion(n);
    DigitalStSolidExpansion expDsts = OptaController.getExpansion(n);

    // Update all inputs in one step
    if (expDmec) {
      expDmec.updateAnalogInputs();
    } else if (expDsts) {
      expDsts.updateAnalogInputs();
    }
    for (uint8_t i = 0; i < OPTA_DIGITAL_IN_NUM; i++) {
      // analog (pinVoltage() arg to false as we update all inputs previously)
      if (expDmec) {
        voltage[i] = (uint16_t)(expDmec.pinVoltage(i, false) * 1000);
      } else if (expDsts) {
        voltage[i] = (uint16_t)(expDsts.pinVoltage(i, false) * 1000);
      }
    }
    _controllerMutex.unlock();

    // Expansions are read slowly: a debounce shorter than the poll delay would only lose short pulses
    const uint32_t debounce = config.getIoDebounce() > _pollDelay ? config.getIoDebounce() : 0;
    lock();
    for (uint8_t i = 0; i < OPTA_DIGITAL_IN_NUM; i++) {
      if (_expansion[e].input[i].exists) {
        // expansions are 0~24V
        updateInput(_expansion[e].input[i], voltage[i], 16000, 8000, now, debounce);
      }
    }
    unlock();
  }

  /**
   * Display inputs changes on serial monitor.
   *
   * @param   quiet   Only remember current values
   */
  void displayInputs(bool quiet = false) {
    for (uint8_t e = 0; e < _expansionsNum; e++) {
      for (uint8_t i = 0; i < getMaxInputNum(); i++) {
        IoStruct ios = copyIo(_expansion[e].input[i]);
        if (!quiet && ios.exists && (ios.state != _displayedState[e][i] || ios.pulse > _displayedPulse[e][i])) {
          monitor.setMessage(String("[I") + e + "." + i + "] => " + ios.state + ", " + ios.voltage + "mV, " + ios.pulse + " pulses, " + ios.high + "s high", MonitorInfo);
        }
        _displayedState[e][i] = ios.state;
        _displayedPulse[e][i] = ios.pulse;
      }
    }
  }

public:
  OptaLinkerIo(OptaLinkerState &_state, OptaLinkerMonitor &_monitor, OptaLinkerBoard &_board, OptaLinkerStore &_store, OptaLinkerConfig &_config) : state(_state), monitor(_monitor), board(_board), store(_store), config(_config) {}

  uint8_t setup() {

    monitor.setMessage(LabelIoSetup, MonitorAction);

    analogReadResolution(12);

    // Start Opta controler (expansions)
    board.setFreeze();
    OptaController.begin();

    // add main board to expansions count
    _expansionsNum = OptaController.getExpansionNum() + 1;

    // Display number of expansions
    monitor.setMessage(LabelIoExpansionNum + String(_expansionsNum -1), _expansionsNum > 1 ? MonitorSuccess : MonitorFail);
    board.unsetFreeze();

    // init then read values from storage
    initializeIo();
    readFromFile();
    writeToFile();
    readNamesFromFile();
    displayInputs(true);

    // read board inputs in background
    startSample();

    return 1;
  }

  uint8_t loop() {
    _isPoll = 0;
    if ((_pollDelay > 0) && ((_pollLast == 0) || ((state.getTime() - _pollLast) > _pollDelay))) {
      _pollLast = state.getTime();
      _isPoll = 1;
    }

    if (_isPoll) {
      const uint32_t now = state.getTime();

      // board inputs are read by their own thread, see sampleBoard()

      // read board ouput
      for (uint8_t i = 0; i < 4; i++) {
        // allways increment "high" on output
        lock();
        tick(_expansion[0].output[i], now);
        unlock();
      }

      // read expansion
      for (uint8_t n = 0; n < OptaController.getExpansionNum(); n++) {
        uint8_t e = n + 1;
        if (_expansion[e].exists && _expansion[e].type != ExpansionAnalog) { // Analog expansion not yet implemented
          readExpansion(n, now);

          // read ouput
          for (uint8_t i = 0; i < OPTA_DIGITAL_OUT_NUM; i++) {
            // allways increment "high" on output
            lock();
            tick(_expansion[e].output[i], now);
            unlock();
          }
        }
      }

      displayInputs();
    }

    // Do not write expansion values to file on startup
    if (_storeLast == 0) {
      _storeLast = state.getTime();
    }

    // write expansion values into file every minute
    if (state.getTime() - _storeLast > 60000) {
      _storeLast = state.getTime();
      uint8_t ret = writeToFile();

      monitor.setMessage(LabelIoStore, ret ? MonitorSuccess : MonitorFail);
    }

    return 1;
  }

  /**
   * Convert IO pin to uniq ID.
   *
   * Ex: if expansion = 1 and input = 2: uid = 102
   * Ex: if expansion = 0 and input = 3: uid = 3
   *
   * @param   expansion The expansion id
   * @param   pin       The expansion io id
   *
   * @return The io uid.
   */
  uint16_t toPinId(uint8_t expansion, uint8_t pin) {
    if (expansion < _expansionsNum && pin < getMaxInputNum()) {
      char buffer[4];
      sprintf(buffer, "%01d%02d", expansion, pin);

      return atoi(buffer);
    }

    return 0;
  }

  /**
   * Initialize expansion stack.
   */
  void initializeIo() {
    lock();
    // initialize io by filling in full array with default values
    for(uint8_t e = 0; e < OPTA_CONTROLLER_MAX_EXPANSION_NUM + 1; e++) {
      _expansion[e].exists = 0;
      for (uint8_t i = 0; i < getMaxInputNum(); i++) {
        _expansion[e].input[i] = { 0, toPinId(e, i), i, IoNone, 0, 0, state.getTime(), 0, 0, 0, 0, 0 };
      }
      for (uint8_t i = 0; i < getMaxOutputNum(); i++) {
        _expansion[e].output[i] = { 0, toPinId(e, i), i, IoNone, 0, 0, state.getTime(), 0, 0, 0, 0, 0 };
      }
    }

    // initialize main board io
    _expansion[0].exists = 1;
    _expansion[0].id = 0;
    _expansion[0].name = board.getName();
    _expansion[0].type = ExpansionNone;
    for (uint8_t i = 0; i < 8; i++) {
      _expansion[0].input[i].exists = 1;
      _expansion[0].input[i].type = IoDigital;
    }
    for (uint8_t i = 0; i < 4; i++) {
      _expansion[0].output[i].exists = 1;
      _expansion[0].output[i].type = IoRelay;
    }

    unlock();

    // initialize expansions io
    for (uint8_t n = 0; n < OptaController.getExpansionNum(); n++) {
      uint8_t e = n + 1;
      _expansion[e].exists = 1;
      _expansion[e].id = e;

      uint8_t expType = OptaController.getExpansionType(n);
      switch (expType) {
        case EXPANSION_OPTA_DIGITAL_MEC:
          _expansion[e].type = ExpansionDmec;
          for (uint8_t i = 0; i < OPTA_DIGITAL_IN_NUM; i++) {
            _expansion[e].input[i].exists = 1;
            _expansion[e].input[i].type = IoDigital;
          }
          for (uint8_t i = 0; i < OPTA_DIGITAL_OUT_NUM; i++) {
            _expansion[e].output[i].exists = 1;
            _expansion[e].output[i].type = IoRelay;
          }
          break;

        case EXPANSION_OPTA_DIGITAL_STS:
          _expansion[e].type = ExpansionDsts;
          for (uint8_t i = 0; i < OPTA_DIGITAL_IN_NUM; i++) {
            _expansion[e].input[i].exists = 1;
            _expansion[e].input[i].type = IoDigital;
          }
          for (uint8_t i = 0; i < OPTA_DIGITAL_OUT_NUM; i++) {
            _expansion[e].output[i].exists = 1;
            _expansion[e].output[i].type = IoDigital; // solid state output
          }
          break;

        case EXPANSION_OPTA_ANALOG:
          _expansion[e].type = ExpansionAnalog;
          for (uint8_t i = 0; i < OA_AN_CHANNELS_NUM; i++) {
            _expansion[e].input[i].exists = 1;
            _expansion[e].input[i].type = IoAnalog;
          }
          // output not implemented
          break;

        default:
          _expansion[e].exists = 0;
          _expansion[e].type = ExpansionNone;
      }
      _expansion[e].name = getName(e);

      // Display expansion name
      monitor.setMessage(LabelIoExpansionName + String(e) + ": " + _expansion[e].name, _expansion[e].type == ExpansionNone ? MonitorFail : MonitorSuccess);
    }
  }

  /**
   * Write an expansion stack io to JSON document instance.
   *
   * @param   ios   An io instance
   *
   * @return  A JSon document of this io
   */
  JsonDocument writeToJsonIo(IoStruct ios) {
    // note: can not pass by reference JsonDocument
    JsonDocument doc;
    if (ios.exists) {
      doc["exists"]       = 1;
      doc["uid"]          = ios.uid;
      doc["id"]           = ios.id;
      doc["type"]         = ios.type;
      doc["state"]        = ios.state;
      doc["voltage"]      = ios.voltage;
      doc["update"]       = ios.update;
      doc["reset"]        = ios.reset;
      doc["pulse"]        = ios.pulse;
      doc["partialPulse"] = ios.partialPulse;
      doc["high"]         = ios.high;
      doc["partialHigh"]  = ios.partialHigh;
      doc["low"]          = ios.low;
      doc["partialLow"]   = ios.partialLow;
    } else {
      doc["exists"] = 0;
    }

    return doc;
  }

  /**
   * Write expansion stack to JSON document string.
   *
   * @param   names   Add names of inputs and outputs
   *
   * @return  The JSON String
   */
  String writeToJson(const bool names = false) {
    JsonDocument doc;
    for(uint8_t e = 0; e < _expansionsNum; e++) {
      if (_expansion[e].exists) {
        String de = "e" + String(e);
        doc[de]["type"] = _expansion[e].type;
        doc[de]["id"] = _expansion[e].id;
        doc[de]["name"] = _expansion[e].name;
        for (uint8_t i = 0; i < getMaxInputNum(); i++) {
          doc[de]["input"][String("i" + String(i))] = writeToJsonIo(copyIo(_expansion[e].input[i]));
          if (names && _expansion[e].input[i].exists && _names[e][i].length() > 0) {
            doc[de]["input"][String("i" + String(i))]["name"] = _names[e][i];
          }
        }
        for (uint8_t i = 0; i < getMaxOutputNum(); i++) {
          doc[de]["output"][String("o" + String(i))] = writeToJsonIo(copyIo(_expansion[e].output[i]));
          if (names && _expansion[e].output[i].exists && _names[e][16 + i].length() > 0) {
            doc[de]["output"][String("o" + String(i))]["name"] = _names[e][16 + i];
          }
        }
      }
    }

    String jsonString;
    serializeJson(doc, jsonString);

    return jsonString;
  }

  /**
   * Read an io from an io JSON document.
   *
   * @param   ios   An io instance
   * @param   doc   An io JSON document
   */
  void readFromJsonIo(IoStruct &ios, JsonDocument doc) {
    if (ios.exists && !doc.isNull()) {
      //ios.update       = doc["update"].isNull() ? state.getTime() : doc["update"].as<uint32_t>();
      ios.reset        = doc["reset"].isNull() ? 0 : doc["reset"].as<uint32_t>();
      ios.pulse        = doc["pulse"].isNull() ? 0 : doc["pulse"].as<uint32_t>();
      ios.partialPulse = doc["partialPulse"].isNull() ? 0 : doc["partialPulse"].as<uint32_t>();
      ios.high         = doc["high"].isNull() ? 0 : doc["high"].as<uint32_t>();
      ios.partialHigh  = doc["partialHigh"].isNull() ? 0 : doc["partialHigh"].as<uint32_t>();
      ios.low          = doc["low"].isNull() ? 0 : doc["low"].as<uint32_t>();
      ios.partialLow   = doc["partialLow"].isNull() ? 0 : doc["partialLow"].as<uint32_t>();
    }
  }

  /**
   * Read expansion stack from a JSON document string.
   *
   * @param   buffer  The JSON document buffer
   * @param   length  The JSON document length
   *
   * @return  1 on succes, else 0
   */
  uint8_t readFromJson(const char *buffer, size_t length) {

    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, buffer, length);

    if (error) {
      monitor.setMessage(LabelConfigJsonReadFail, MonitorWarning);

      return 0;
    }

    for(uint8_t e = 0; e < _expansionsNum; e++) {
      if (_expansion[e].exists) {
        String de = "e" + String(e);
        // Check if expansion has been changed physicaly
        if (!doc[de]["type"].isNull() && _expansion[e].type == doc[de]["type"].as<int>()) {
          for (uint8_t i = 0; i < getMaxInputNum(); i++) {
            readFromJsonIo(_expansion[e].input[i], doc[de]["input"][String("i" + String(i))]);
          }
          for (uint8_t i = 0; i < getMaxOutputNum(); i++) {
            readFromJsonIo(_expansion[e].output[i], doc[de]["output"][String("o" + String(i))]);
          }
        }
      }
    }

    return 1;
  }

  /**
   * Write expansion stack to flash memory.
   *
   * @return  1 on success, else 0
   */
  uint8_t writeToFile() {
    String str = writeToJson();

    return store.writeKey("io", str.c_str());
  }

  /**
   * Read expansion stack from flash memory.
   *
   * @return 1 on success, else 0
   */
  uint8_t readFromFile() {
    String str = store.readKey("io");

    return readFromJson(str.c_str(), str.length());
  }

  /**
   * Get the name given to an input.
   *
   * @param   expansion The expansion num
   * @param   input     The input num
   *
   * @return  The name, empty if not set
   */
  String getInputName(uint8_t expansion, uint8_t input) {

    return expansion < getMaxExpansionsNum() && input < getMaxInputNum() ? _names[expansion][input] : String("");
  }

  /**
   * Get the name given to an output.
   *
   * @param   expansion The expansion num
   * @param   output    The output num
   *
   * @return  The name, empty if not set
   */
  String getOutputName(uint8_t expansion, uint8_t output) {

    return expansion < getMaxExpansionsNum() && output < getMaxOutputNum() ? _names[expansion][16 + output] : String("");
  }

  /**
   * Write names to JSON document string, on form {"I0.0":"Press","O1.3":"Fan"}.
   *
   * Names of unplugged expansions are kept.
   *
   * @return  The JSON String
   */
  String writeNamesToJson() {
    JsonDocument doc;
    doc.to<JsonObject>();
    for (uint8_t e = 0; e < getMaxExpansionsNum(); e++) {
      for (uint8_t i = 0; i < 24; i++) {
        if (_names[e][i].length() > 0) {
          doc[String(i < 16 ? "I" : "O") + e + "." + (i < 16 ? i : i - 16)] = _names[e][i];
        }
      }
    }

    String jsonString;
    serializeJson(doc, jsonString);

    return jsonString;
  }

  /**
   * Read names from a JSON document string, see writeNamesToJson().
   *
   * Names that are not in the document do not change, an empty name removes it.
   *
   * @param   buffer  The JSON document buffer
   * @param   length  The JSON document length
   *
   * @return  1 on succes, else 0
   */
  uint8_t readNamesFromJson(const char *buffer, size_t length) {
    JsonDocument doc;
    if (deserializeJson(doc, buffer, length) || !doc.is<JsonObject>()) {
      monitor.setMessage(LabelIoNamesFail, MonitorWarning);

      return 0;
    }

    for (uint8_t e = 0; e < getMaxExpansionsNum(); e++) {
      for (uint8_t i = 0; i < 24; i++) {
        JsonVariant name = doc[String(i < 16 ? "I" : "O") + e + "." + (i < 16 ? i : i - 16)];
        if (name.is<const char *>()) {
          _names[e][i] = cleanName(name.as<String>());
        }
      }
    }

    return 1;
  }

  /**
   * Write names to flash memory.
   *
   * @return  1 on success, else 0
   */
  uint8_t writeNamesToFile() {
    uint8_t ret = store.writeKey("names", writeNamesToJson().c_str());
    monitor.setMessage(LabelIoNames, ret ? MonitorSuccess : MonitorFail);

    return ret;
  }

  /**
   * Read names from flash memory.
   *
   * @return  1 on success or if there are no names, else 0
   */
  uint8_t readNamesFromFile() {
    String str = store.readKey("names");

    return str.length() == 0 ? 1 : readNamesFromJson(str.c_str(), str.length());
  }

  /**
   * Get number of expansions (including main board).
   *
   * @return The number of expansions
   */
  uint8_t getExpansionsNum() {

    return _expansionsNum;
  }

  /**
   * Get maximum number of expansions (including main board).
   *
   * @return The maximum number of expansions
   */
  uint8_t getMaxExpansionsNum() {

    return OPTA_CONTROLLER_MAX_EXPANSION_NUM + 1;
  }

  /**
   * Get expansions stack instance.
   *
   * @return The expansion stack
   */
  ExpansionStruct *getExpansions() {

    return _expansion;
  }

  /**
   * Get a copy of an io, with all its values of the same time.
   *
   * Board inputs can change at any time, use this to read several values of an io.
   *
   * @param   ios   An io instance
   *
   * @return  The copy
   */
  IoStruct copyIo(IoStruct &ios) {
    lock();
    IoStruct copy = ios;
    unlock();

    return copy;
  }

  /**
   * Get statistics of the board inputs reading since previous call.
   *
   * @return  Longest reading and longest delay between two readings
   */
  String getSampleStats() {
    lock();
    const uint32_t max = _sampleMax;
    const uint32_t gap = _sampleGap;
    _sampleMax = 0;
    _sampleGap = 0;
    unlock();

    return String("max ") + max + "us, every " + String(gap / 1000.0, 1) + "ms at most";
  }

  /**
   * Get an io field value.
   *
   * @param   ios   An io instance
   * @param   query The field to get
   *
   * @return  The field value, else -1 on error
   */
  int getIo(IoStruct ios, uint8_t query) {
    int rsp = -1;
    switch (query) {
      case IoFieldExists:
        rsp = ios.exists;
        break;

      case IoFieldType:
        rsp = ios.type;
        break;

      case IoFieldState:
        rsp = ios.state;
        break;

      case IoFieldVoltage:
        rsp = ios.voltage;
        break;

      case IoFieldUpdate:
        rsp = ios.update;
        break;

      case IoFieldReset:
        rsp = ios.reset;
        break;

      case IoFieldPulse:
        rsp = ios.pulse;
        break;

      case IoFieldPartialPulse:
        rsp = ios.partialPulse;
        break;

      case IoFieldHigh:
        rsp = ios.high;
        break;

      case IoFieldPartialHigh:
        rsp = ios.partialHigh;
        break;

      case IoFieldTickHigh:
        rsp = ios.tickHigh;
        break;

      case IoFieldLow:
        rsp = ios.low;
        break;

      case IoFieldPartialLow:
        rsp = ios.partialLow;
        break;

      case IoFieldTickLow:
        rsp = ios.tickLow;
        break;
    }

    return rsp;
  }

  /**
   * Get maximum number of input.
   *
   * @return the maximum number of input
   */
  uint8_t getMaxInputNum() {
    return 16;
  }

  /**
   * Get maximum number of output.
   *
   * @return the maximum number of output
   */
  uint8_t getMaxOutputNum() {
    return 8;
  }

  /**
   * Get an input value.
   *
   * @param   expansion The expension um
   * @param   input     The input num
   * @param   query     The input field
   *
   * @return  The value, else -1
   */
  int getInput(uint8_t expansion, uint8_t input, uint8_t query) {
    if (expansion < _expansionsNum && input < getMaxInputNum() && _expansion[expansion].exists && _expansion[expansion].input[input].exists) {

      return getIo(copyIo(_expansion[expansion].input[input]), query);
    }

    return -1;
  }

  /**
   * Get an output value.
   *
   * @param   expansion   The expension um
   * @param   output      The output num
   * @param   query       The output field
   *
   * @return  The value, else -1
   */
  int getOutput(uint8_t expansion, uint8_t output, uint8_t query) {
    if (expansion < _expansionsNum && output < getMaxOutputNum() && _expansion[expansion].exists && _expansion[expansion].output[output].exists) {

      return getIo(copyIo(_expansion[expansion].output[output]), query);
    }

    return -1;
  }

  /**
   * Reset all IO counters (partial and total).
   */
  void clearIo() {
    monitor.setMessage(LabelIoClear, MonitorInfo);
    // main board inputs
    for (uint8_t i = 0; i < getMaxInputNum(); i++) {
      resetIo(_expansion[0].input[i], 1);
    }
    // main board outputs
    for (uint8_t i = 0; i < getMaxOutputNum(); i++) {
      resetIo(_expansion[0].output[i], 1);
    }
    // expansions
    for (uint8_t n = 0; n < OptaController.getExpansionNum(); n++) {
      uint8_t e = n + 1;
      if (_expansion[e].exists && _expansion[e].type != ExpansionAnalog) { // Analog expansion not yet implemented
        // expansion inputs
        for (uint8_t i = 0; i < OPTA_DIGITAL_IN_NUM; i++) {
          resetIo(_expansion[e].input[i], 1);
        }
        // expansion ouputs
        for (uint8_t i = 0; i < OPTA_DIGITAL_OUT_NUM; i++) {
          resetIo(_expansion[e].output[i], 1);
        }
      }
    }
    writeToFile();
  }

  /**
   * Reset all counters (partial and total) of one input or output, and store them.
   *
   * @param   expansion   The expansion num
   * @param   num         The input or output num
   * @param   output      True for an output
   *
   * @return  1 on success, else 0
   */
  uint8_t clearOne(uint8_t expansion, uint8_t num, uint8_t output) {
    if (expansion >= _expansionsNum || !_expansion[expansion].exists || num >= (output ? getMaxOutputNum() : getMaxInputNum())) {

      return 0;
    }
    IoStruct &ios = output ? _expansion[expansion].output[num] : _expansion[expansion].input[num];
    if (!ios.exists) {

      return 0;
    }
    monitor.setMessage(LabelIoClearOne + String(output ? "O" : "I") + expansion + "." + num, MonitorInfo);
    resetIo(ios, 1);
    writeToFile();

    return 1;
  }

  /**
   * Reset an io partial or full counters.
   *
   * @param   ios   An io instance
   */
  void resetIo(IoStruct &ios, uint8_t full = 0) {
    if (ios.exists) {
      lock();
      if (full > 0) {
        ios.pulse = 0;
        ios.high = 0;
        ios.low = 0;
      }
      ios.partialPulse = 0;
      ios.partialHigh = 0;
      ios.tickHigh = 0;
      ios.partialLow = 0;
      ios.tickLow = 0;
      ios.reset = state.getTime();
      ios.update = state.getTime();
      unlock();
    }
  }

  /**
   * Reset an input partial counters.
   *
   * @param   expansion   The expansion um
   * @param   input       The input num
   */
  void resetInput(uint8_t expansion, uint8_t input) {
    if (_expansion[expansion].exists) {
      resetIo(_expansion[expansion].input[input]);
    }
  }

  /**
   * Reset an output partial counters.
   *
   * @param   expansion   The expansion um
   * @param   output      The output num
   */
  void resetOutput(uint8_t expansion, uint8_t output) {
    if (_expansion[expansion].exists) {
      resetIo(_expansion[expansion].output[output]);
    }
  }

  /**
   * Set an output value.
   *
   * Only digital output is implemented
   *
   * @param   expansion   The expansion num
   * @param   output      The output num
   * @param   value       The output value
   */
  void setOutput(uint8_t expansion, uint8_t output, uint8_t value) {
    value = value > 0 ? 1 : 0;
    if (expansion < _expansionsNum && output < 8 && _expansion[expansion].exists && _expansion[expansion].output[output].exists) {
      // only if state change
      if (value != _expansion[expansion].output[output].state) {
        // main board
        if (expansion == 0) {
          digitalWrite(BoardOutputs[output], value);
          digitalWrite(BoardOutputsLeds[output], value);
        // Digital mech expansion
        // Note: OptaController numbers expansions from 0 (without main board), so OptaLinker expansion 1 is OptaController expansion 0.
        // Expansion output pin is the OptaLinker output number as is (both start at 0).
        } else if (_expansion[expansion].type == ExpansionDmec) {
          _controllerMutex.lock();
          DigitalMechExpansion expDmec = OptaController.getExpansion(expansion - 1);
          expDmec.digitalWrite(output, value ? HIGH : LOW, true);
          expDmec.updateDigitalOutputs();
          _controllerMutex.unlock();
        // Digital sts expansion
        } else if (_expansion[expansion].type == ExpansionDsts) {
          _controllerMutex.lock();
          DigitalStSolidExpansion expDsts = OptaController.getExpansion(expansion - 1);
          expDsts.digitalWrite(output, value ? HIGH : LOW, true);
          expDsts.updateDigitalOutputs();
          _controllerMutex.unlock();
        }

        // high/low timers (before state change)
        lock();
        tick(_expansion[expansion].output[output], state.getTime());

        // pulse
        if (value && !_expansion[expansion].output[output].state) {
          _expansion[expansion].output[output].pulse++;
          _expansion[expansion].output[output].partialPulse++;
        }

        _expansion[expansion].output[output].state = value;
        _expansion[expansion].output[output].update = state.getTime();
        unlock();

        monitor.setMessage(String("[O") + expansion + "." + output+ "] => " + value + ", " + _expansion[expansion].output[output].pulse + " pulses, " + _expansion[expansion].output[output].high + "s high", MonitorInfo);
      }
    }
  }

  /**
   * Get human readable expansion name.
   *
   * @param   expansion   The expansion slot
   *
   * @return  The huma readable expension name
   */
  String getName(uint8_t expansion) {
    String name;
    // get main board name
    if (expansion == 0) {
      name = board.getName();
    } else {
      switch (_expansion[expansion].type) {
        case ExpansionDmec:
          name = LabelIoExpansionDmec;
          break;

        case ExpansionDsts:
          name = LabelIoExpansionDsts;
          break;

        case ExpansionAnalog:
          name = LabelIoExpansionAnalog;
          break;

        default:
          name = LabelIoExpansionNone;
      }
    }

    return name;
  }

  /**
   * Set io poll delay.
   *
   * @param   delay  The io poll delay in ms
   */
  void setPollDelay(uint32_t delay) {
    _pollDelay = delay;
    monitor.setMessage(LabelIoPoll + String(delay), MonitorSuccess);
  }

  /**
   * Check if it is itme to poll io
   *
   * @return  1 on time, else 0
   */
  uint8_t isPoll() {

    return _isPoll;
  }

}; // class OptaLinkerIo

} // namespace optalinker

#endif // #ifndef OPTALINKER_IO_H
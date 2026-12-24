/*
 * OptaLinker
 *
 * Author: Jean-Christian Paul Denis
 * Source: https://github.com/JcDenis/OptaLinker
 *
 * @see OptaLinker.h
 * @see README.md file
 */

#ifndef OPTALINKER_MONITOR_H
#define OPTALINKER_MONITOR_H

#include <ArduinoJson.h>
#include "OptaLinkerModule.h"

namespace optalinker {

class OptaLinkerState;

/**
 * OptaLinker Library serial monitor module.
 *
 * Manage serial monitor messages. (in and out)
 */
class OptaLinkerMonitor : public OptaLinkerModule {

private:
  OptaLinkerState &state;

  /**
   * Heartbeat timer.
   */
	uint32_t _heartbeat = 0;

	/**
	 * Progress percent.
	 */
  uint8_t _progress = 0;

  /**
   * Received message.
   */
  char _incoming[50]; // max length of 50

  /**
   * A message is available.
   */
  uint8_t _hasIncoming = 0;

  /**
   * Log entry for the web page: kept in memory, lost on reboot.
   */
  struct LogEntry {
    uint32_t seq;     // message number since boot, 0 for empty entry
    uint32_t uptime;  // ms since boot
    uint32_t epoch;   // RTC time, can be wrong before time synchronization
    uint8_t type;     // MonitorType
    char text[OPTALINKER_LOG_TEXT];
  };

  /**
   * Last messages, and last important messages (failures, warnings, successes, locks, stops)
   * so they are not pushed out by frequent ones.
   */
  LogEntry _logAll[OPTALINKER_LOG_ALL];
  LogEntry _logImportant[OPTALINKER_LOG_IMPORTANT];
  uint8_t _logAllNext = 0;
  uint8_t _logImportantNext = 0;
  uint32_t _logSeq = 0;

  /**
   * Store a message in the log.
   */
  void addLog(const char *str, MonitorType type) {
    // heartbeat says nothing new
    if (strcmp(str, LabelMonitorHeartbeat) == 0) {

      return;
    }

    _logSeq++;
    LogEntry entry;
    entry.seq = _logSeq;
    entry.uptime = state.getTime();
    entry.epoch = (uint32_t)time(NULL);
    entry.type = (uint8_t)type;
    strncpy(entry.text, str, OPTALINKER_LOG_TEXT - 1);
    entry.text[OPTALINKER_LOG_TEXT - 1] = '\0';

    _logAll[_logAllNext] = entry;
    _logAllNext = (_logAllNext + 1) % OPTALINKER_LOG_ALL;

    if (type == MonitorSuccess || type == MonitorFail || type == MonitorWarning || type == MonitorLock || type == MonitorStop) {
      _logImportant[_logImportantNext] = entry;
      _logImportantNext = (_logImportantNext + 1) % OPTALINKER_LOG_IMPORTANT;
    }
  }


public:
	OptaLinkerMonitor(OptaLinkerState &_state) : state(_state) {
	  memset(_logAll, 0, sizeof(_logAll));
	  memset(_logImportant, 0, sizeof(_logImportant));
	}

  uint8_t setup() {
    // Prepare serial monitor (USB)
    Serial.begin(115200);

    // Wait for Serial a maximum of 5 seconds
    for (size_t i = 0; i < 5000; i++) {
      delay(1);
      if (Serial) {
        break;
      }
    }

    // Display "welcome" message
    Serial.println(LabelMonitorSetup);

    return 1;
  }

  uint8_t loop() {
  	// reset incoming mesasge
  	_incoming[0] = '\0';
  	_hasIncoming = 0;

  	// Heartbeat
  	if (state.getTime() - _heartbeat > 10000) {
        setMessage(LabelMonitorHeartbeat, MonitorInfo);
        _heartbeat = state.getTime();
  	}

  	// receive message
	  uint8_t index = 0;
	  uint8_t ended = 0;

	  while (Serial.available() && !ended) {
	    int c = Serial.read();
	    if (c != -1) {
	      switch (c) {
	        case '\n':
	          _incoming[index] = '\0';
	          setMessage(String(LabelMonitorReceive) + _incoming, MonitorAction);
	          index = 0;
	          ended = 1;
	          break;
	        default:
	          if (index < 50) {  // max length of 50
	            _incoming[index++] = (char)c;
	            _hasIncoming = 1;
	          }
	          break;
	      }
	    }
	  }

    return 1;
  }

  /**
   * Print to serial monitor icons for test.
   */
  void testIcons() {
  	Serial.println("🔗➡️✅❌⚠️⚙️⛔🔒🔍🚀📝➕➖🔶🛑🌐⚪️📶🔄");
  }

  /**
   * Print a message.
   *
   * @param 	str 	The message.
   * @param 	type 	The MonitorType (this prepend an icon to the message)
   */
	void setMessage(String str, MonitorType type = MonitorNone) {
	  setMessage(str.c_str(), type);
	}
	void setMessage(const char *str, MonitorType type = MonitorNone) {
		lock();
	  Serial.println(MonitorTypeIcons[type] + " " + str);
	  addLog(str, type);
	  unlock();
	}

	/**
	 * Write the log to JSON, oldest message first.
	 *
	 * Both lists are merged by message number.
	 *
	 * @return 	The JSON String
	 */
	String writeLogToJson() {
	  // copy under lock, then build JSON without blocking other threads
	  static LogEntry list[OPTALINKER_LOG_ALL + OPTALINKER_LOG_IMPORTANT];
	  uint16_t count = 0;
	  lock();
	  for (uint8_t i = 0; i < OPTALINKER_LOG_ALL; i++) {
	    if (_logAll[i].seq > 0) {
	      list[count++] = _logAll[i];
	    }
	  }
	  for (uint8_t i = 0; i < OPTALINKER_LOG_IMPORTANT; i++) {
	    if (_logImportant[i].seq == 0) {
	      continue;
	    }
	    bool found = false;
	    for (uint16_t j = 0; j < count; j++) {
	      if (list[j].seq == _logImportant[i].seq) {
	        found = true;
	        break;
	      }
	    }
	    if (!found) {
	      list[count++] = _logImportant[i];
	    }
	  }
	  const uint32_t uptime = state.getTime();
	  unlock();

	  // sort by message number (small list)
	  for (uint16_t i = 1; i < count; i++) {
	    LogEntry entry = list[i];
	    int16_t j = i - 1;
	    while (j >= 0 && list[j].seq > entry.seq) {
	      list[j + 1] = list[j];
	      j--;
	    }
	    list[j + 1] = entry;
	  }

	  JsonDocument doc;
	  doc["uptime"] = uptime;
	  doc["epoch"] = (uint32_t)time(NULL);
	  JsonArray entries = doc["log"].to<JsonArray>();
	  for (uint16_t i = 0; i < count; i++) {
	    JsonObject e = entries.add<JsonObject>();
	    e["n"] = list[i].seq;
	    e["u"] = list[i].uptime;
	    e["e"] = list[i].epoch;
	    e["t"] = list[i].type;
	    e["m"] = list[i].text;
	  }

	  String jsonString;
	  serializeJson(doc, jsonString);

	  return jsonString;
	}

	/**
	 * Print a progress percent.
	 *
   * @param 	offset			The current position
   * @param 	size 				The total size
   * @param 	threshold 	The thresold
   * @param 	reset 			Reset progress
   */
	void setProgress(uint32_t offset, uint32_t size, uint32_t threshold, uint8_t reset) {
	  if (reset == 1) {
	    _progress = 0;
	    setMessage(String(_progress) + "%", MonitorReceive);
	  } else {
	    uint8_t percent_done_new = offset * 100 / size;
	    if (percent_done_new >= _progress + threshold) {
	      _progress = percent_done_new;
	      setMessage(String(_progress) + "%", MonitorReceive);
	    }
	  }
	}

	/**
	 * Check if a message arrives.
	 *
	 * @return 	1 if there is a incoming mesage, else 0
	 */
	uint8_t hasIncoming() {

	  return _hasIncoming;
	}

	/**
	 * Get the last received message.
	 *
	 * A received message is available only for the current loop and is reseted on each loop.
	 *
	 * @return 	The message
	 */
	String getIncoming() {
	  String ret = String(_incoming);
	  ret.toLowerCase();

	  return ret;
	}

}; // class OptaLinkerConfig

} // namespace optalinker

#endif // #ifndef OPTALINKER_MONITOR_H
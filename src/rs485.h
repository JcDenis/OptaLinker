/*
 * OptaLinker
 *
 * Author: Jean-Christian Paul Denis
 * Source: https://github.com/JcDenis/OptaLinker
 *
 * @see OptaLinker.h
 * @see README.md file
 */

#ifndef OPTALINKER_RS485_H
#define OPTALINKER_RS485_H

#include <ArduinoRS485.h>

#include "OptaLinkerModule.h"

namespace optalinker {

class OptaLinkerMonitor;
class OptaLinkerBoard;
class OptaLinkerConfig;

/**
 * OptaLinker Library RS485 module.
 *
 * Manage RS485 transmissions.
 */
class OptaLinkerRs485 : public OptaLinkerModule {

private:
  OptaLinkerMonitor &monitor;
  OptaLinkerBoard &board;
  OptaLinkerConfig &config;

  uint8_t _sleep = 1;
  String _received = "";

  /**
   * Prepare RS485 transmission.
   */
  void prepare() {
     float  bitduration = 1.0f / config.getRs485Baudrate();
     uint32_t preDelay = bitduration * 10.0f * 1e6;
     uint32_t postDelay = bitduration * 10.0f * 1e6;
     RS485.setDelays(preDelay, postDelay);
  }

  /**
   * Check if a character ends a message.
   *
   * @param   c   The character
   *
   * @return  1 if end of message, else 0
   */
  uint8_t isEndChar(char c) {
    uint8_t end = config.getRs485EndChar();

    return (end == 0 ? (c == '\n' || c == '\r') : ((uint8_t) c == end)) ? 1 : 0;
  }

public:
  /**
   * Get end of message character added by sender.
   *
   * @return  The configured character, or \n for end of line (0)
   */
  char getEndChar() {
    uint8_t end = config.getRs485EndChar();

    return end == 0 ? '\n' : (char) end;
  }

  OptaLinkerRs485(OptaLinkerMonitor &_monitor, OptaLinkerBoard &_board, OptaLinkerConfig &_config) : monitor(_monitor), board(_board), config(_config) {}

  uint8_t setup() {
    // Disable RS485 feature
    if (board.isLite() || board.isNone() || config.getRs485Type() == Rs485None) {
      disable();

      return 1;
    }

    monitor.setMessage(LabelRs485Setup + String(config.getRs485Baudrate()), MonitorAction);

    RS485.begin(config.getRs485Baudrate());
    prepare();
    //RS485.receive();

    board.pingTimeout();

    return 1;
  }

  /**
   * Check if board is setup as RS485 receiver.
   *
   * @return  1 if receiver, else 0
   */
  uint8_t isReceiver() {

    return isEnabled() && config.getRs485Type() == Rs485Receiver ? 1 : 0;
  }

  /**
   * Check if board is setup as RS485 sender.
   *
   * @return  1 if sender, else 0
   */
  uint8_t isSender() {

    return isEnabled() && config.getRs485Type() == Rs485Sender ? 1 : 0;
  }

  /**
   * Check if RS port is not used.
   *
   * @return  1 if sleeping, else 0
   */
  uint8_t isSleeping() {

    return _sleep;
  }

  /**
   * Grab incoming message.
   *
   * @return  1 if a message arrives, else 0
   */
  uint8_t incoming() {
    if (isReceiver() && isSleeping()) {

      _sleep = 0;
      RS485.receive();
      if (RS485.available() > 0) {
        char r_message[40]; // Max message size is 40 (39 characters + end of string)
        int r_index = 0;
        uint32_t last = millis();
        while (1) {
          int r_int = RS485.read();

          if (r_int != -1) {
            last = millis();
            char r_char = (char) (byte) r_int;

            // End of message character is not kept, skip leading ones (second character of \r\n)
            if (isEndChar(r_char)) {
              if (r_index == 0) {

                continue;
              }

              break;
            }

            r_message[r_index] = r_char;
            r_index++;

            // Buffer full: truncate message
            if (r_index >= (int)sizeof(r_message) - 1) {

              break;
            }
          } else {
            // No end of message character: stop after 1 second without data
            if (millis() - last > 1000) {

              break;
            }
            delay(1); // Wait for more incoming data
          }
        }
        r_message[r_index] = '\0';
        board.pingTimeout();
        RS485.noReceive();

        if (r_index) {
          _received = String(r_message);
          _sleep = 1;

          return 1;
        }
      }
      _sleep = 1;
    }

    return 0;
  }

  /**
   * Get received message.
   *
   * @return  The received message as String
   */
  String received() {
    String ret = "";
    if (_received.length()) {
      ret = _received;
      _received = "";
    }

    return ret;
  }

  /**
   * Send a message.
   *
   * @param   The message to send as string
   *
   * @return  1 if message send, else 0 (and you must retry)
   */
  uint8_t send(String msg) {
    if (isSender() && isSleeping()) {
      //monitor.setMessage("Sending RS485 message", MonitorInfo);

      _sleep = 0;

      RS485.beginTransmission();
      RS485.print(msg);
      // Add end of message character if message does not already end with it
      if (msg.length() == 0 || !isEndChar(msg.charAt(msg.length() - 1))) {
        RS485.write((uint8_t) getEndChar());
      }
      RS485.endTransmission();

      _sleep = 1;

      return 1;
    }

    return 0;
  }

}; // class OptaLinkerRs485

} // namespace optalinker

#endif // #ifndef OPTALINKER_RS485_H
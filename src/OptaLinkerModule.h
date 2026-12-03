/*
 * OptaLinker
 *
 * Author: Jean-Christian Paul Denis
 * Source: https://github.com/JcDenis/OptaLinker
 *
 * @see OptaLinker.h
 * @see README.md file
 */

#ifndef OPTALINKER_MODULE_H
#define OPTALINKER_MODULE_H

#include <Arduino.h>
#include <mbed.h>

#include "define.h"
#include "common.h"

namespace optalinker {

/**
 * OptaLinker base modules class.
 *
 * All library modules extend this class
 */
class OptaLinkerModule {

private:

  /**
   * Memorized if this OptaLinker library module is enabled.
   */
  uint8_t _isEnabled = 1;

protected:

  /**
   * Internal lock feature.
   *
   * Library modules are used from several threads (library loop, OTA, sketch loop).
   * rtos::Mutex is atomic and recursive (the same thread can lock several times).
   */
  rtos::Mutex _mutex;

  /**
   * Active lock feature.
   */
  void lock() {
    _mutex.lock();
  }

  /**
   * Deactive lock feature.
   */
  void unlock() {
    _mutex.unlock();
  }

public:
	virtual ~OptaLinkerModule() {}

  /**
   * OptaLinker library module setup.
   *
   * This is called in the main OptaLinker class.
   */
  uint8_t setup() {

    return 1;
  }

  /**
   * OptaLinker library module loop.
   *
   * This is called in the main OptaLinker class.
   */
  uint8_t loop() {

    return 1;
  }

  /**
   * Disable class features.
   *
   * By default, class is enabled.
   * Once disbaled, a class can NOT be re-enabled.
   */
  void disable() {
    _isEnabled = 0;
  }

  /**
   * Check if a class is enabled.
   *
   * @return  1 if it is enabled, else 0
   */
  uint8_t isEnabled() {

    return _isEnabled;
  }

}; // class OptaLinkerModule

} // namespace optalinker

#endif // #ifndef OPTALINKER_MODULE_H
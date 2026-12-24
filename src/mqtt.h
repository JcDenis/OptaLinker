/*
 * OptaLinker
 *
 * Author: Jean-Christian Paul Denis
 * Source: https://github.com/JcDenis/OptaLinker
 *
 * @see OptaLinker.h
 * @see README.md file
 */

#ifndef OPTALINKER_MQTT_H
#define OPTALINKER_MQTT_H

#include <MQTTClient.h>
#include <Ethernet.h>
#include <WiFi.h>

#include "OptaLinker.h"
#include "OptaLinkerModule.h"

namespace optalinker {

/**
 * Forward declarations.
 */

class OptaLinkerVersion;
class OptaLinkerState;
class OptaLinkerMonitor;
class OptaLinkerBoard;
class OptaLinkerConfig;
class OptaLinkerIo;
class OptaLinkerNetwork;
class OptaLinkerRs485;

class OptaLinkerMqtt;
static OptaLinkerMqtt* instance = nullptr;

/**
 * OptaLinker Library MQTT module.
 */
class OptaLinkerMqtt : public OptaLinkerModule {

private:
  OptaLinkerVersion &version;
  OptaLinkerState &state;
  OptaLinkerMonitor &monitor;
  OptaLinkerBoard &board;
  OptaLinkerConfig &config;
  OptaLinkerIo &io;
  OptaLinkerNetwork &network;
  OptaLinkerRs485 &rs485;

  /**
   * The MQTT base topic.
   */
  String _baseTopic = "undefined";

  /**
   * Last connection retry time.
   */
  uint32_t _lastRetry = 0;

  /**
   * Last periodical update time.
   */
  uint32_t _lastUpdate = 0;

  /**
   * Last publish time.
   */
  uint32_t _lastPublish = 0;

  /**
   * Last published update time of each io (16 inputs then 8 outputs by expansion).
   */
  uint32_t _published[OPTA_CONTROLLER_MAX_EXPANSION_NUM + 1][24] = {};

  /**
   * Last published total of pulses of each io (same order).
   */
  uint32_t _publishedPulse[OPTA_CONTROLLER_MAX_EXPANSION_NUM + 1][24] = {};

  /**
   * Last statictics topics update time.
   */
  uint32_t _lastStatistic = 0;

  /**
   * MQTT poll delay.
   *
   * Used to adjust stability.
   */
  uint32_t _pollDelay = 20;

  /**
   * Last MQTT poll time.
   */
  uint32_t _pollLast = 0;

  /**
   * MQTT connection status.
   */
  uint8_t _isConnected = 0;
  
  /**
   * Ethernet client for MQTT.
   */
  EthernetClient _ethernetClient;

  /**
   * Wifi client for MQTT.
   */
  WiFiClient _wifiClient;

  /**
   * Generic client for MQTT.
   */
  MQTTClient _genericClient = MQTTClient(512); // default 128 bytes buffer silently drops longer messages (topic + payload)

  /**
   * Publish QoS (0 or 1).
   *
   * QoS 1 waits for broker acknowledgment on each publish.
   */
  uint8_t _publishQos = 1;

  /**
   * Last LED change time.
   */
  uint32_t _ledLast = 0;

  /**
   * Last LED state.
   */
  uint8_t _ledState = 0;

  /**
   * Distant server last received message.
   */
  uint32_t _watchdogLast = 0;

  /**
   * Statistics for the web info page.
   */
  uint32_t _connectCount = 0;
  uint32_t _connectFailCount = 0;
  uint32_t _connectLast = 0;  // RTC time
  int _connectError = 0;      // last MQTT library error
  uint32_t _publishCount = 0;
  uint32_t _publishLast = 0;  // RTC time

  /**
   * Connect to MQTT server.
   */
  void connect() {
    // Do not try to connect if nonetwork or under Wifi Access point
    if (!network.isConnected() || network.isAccessPoint()) {

      return;
    }

    if (_genericClient.connected()) {
      _isConnected = 1;
      _lastRetry = 0;

      return;
    }

    // Connection lost: stop publishing until reconnection
    _isConnected = 0;

    if (!network.isPoll(_lastRetry)) {  // retry every x seconds

      return;
    }

    _isConnected = 0;
    _lastRetry = millis();
    monitor.setMessage(LabelMqttBroker, MonitorAction);

    board.setFreeze();
    if (!_genericClient.connect((String("opta") + config.getDeviceId()).c_str(), config.getMqttUser().c_str(), config.getMqttPassword().c_str())) {
      _connectFailCount++;
      _connectError = (int)_genericClient.lastError();
      monitor.setMessage(LabelMqttBrokerFail + String(" (error ") + _connectError + ", return code " + (int)_genericClient.returnCode() + ")", MonitorFail);
      board.unsetFreeze();

      return;
    }
    board.unsetFreeze();

    monitor.setMessage(LabelMqttBrokerSuccess, MonitorSuccess);
    _isConnected = 1;
    _connectCount++;
    _connectLast = (uint32_t)time(NULL);

    // Presence: replaces retained "offline" of last will
    _genericClient.publish((_baseTopic + "device/status").c_str(), "online", true, 1);

    // subscribe to OTA update firmware version
    _genericClient.subscribe(config.getMqttBase() + "distant/ota/version");
    monitor.setMessage(LabelMqttSubscribe + config.getMqttBase() + "distant/ota/version", MonitorInfo);

    // subscribe to distant server watchdog
    _genericClient.subscribe(config.getMqttBase() + "distant/watchdog");
    monitor.setMessage(LabelMqttSubscribe + config.getMqttBase() + "distant/watchdog", MonitorInfo);

    // subscribe to command for device information
    _genericClient.subscribe(_baseTopic + "device/get");
    monitor.setMessage(LabelMqttSubscribe + _baseTopic + "device/get", MonitorInfo);

    // subscribe to commands for outputs
    _genericClient.subscribe(_baseTopic + "output/set/#");
    monitor.setMessage(LabelMqttSubscribe + _baseTopic + "output/set/#", MonitorInfo);

    // subscribe to commands for outputs get (update) value
    _genericClient.subscribe(_baseTopic + "output/get");
    monitor.setMessage(LabelMqttSubscribe + _baseTopic + "output/get", MonitorInfo);

    // subscribe to commands for outputs reset high
    _genericClient.subscribe(_baseTopic + "output/reset");
    monitor.setMessage(LabelMqttSubscribe + _baseTopic + "output/reset", MonitorInfo);

    // subscribe to commands for inputs get (update) value
    _genericClient.subscribe(_baseTopic + "input/get");
    monitor.setMessage(LabelMqttSubscribe + _baseTopic + "input/get", MonitorInfo);

    // subscribe to commands for inputs reset high
    _genericClient.subscribe(_baseTopic + "input/reset");
    monitor.setMessage(LabelMqttSubscribe + _baseTopic + "input/reset", MonitorInfo);

    publishDevice();
  }

  /**
   * Static callback for received message.
   *
   * MQTT library required a static method for callback.
   *
   * @param   topic     The MQTT topic
   * @param   payload   The MQTT payload
   */
  static void staticReceiveMessage(String &topic, String &payload) {
    if (instance) {
      instance->receiveMessage(topic, payload);
    }
  }

  /**
   * Parse received message.
   *
   * @param   topic     The MQTT topic
   * @param   payload   The MQTT payload
   */
  void receiveMessage(String topic, String payload) {
    monitor.setMessage(LabelMqttReceive + topic + " = " + payload, MonitorInfo);

    // Get OTA update version
    String matchVersion = config.getMqttBase() + "distant/ota/version";
    if (topic == matchVersion) {
      version.setOtaVersion((uint32_t)payload.toInt());
      // Do not interrupt an update in progress, nor retry after a failure (OTA can not begin twice)
      if (version.getOtaState() != OtaOngoing && version.getOtaState() != OtaFail) {
        version.setOtaState(OtaRequest);
      }
    }

    // Get distant server watchdog ping
    String matchWatchdog = config.getMqttBase() + "distant/watchdog";
    if (topic == matchWatchdog) {
      _watchdogLast = state.getTime();
    }

    // Get order to publish device info
    String matchDevice = _baseTopic + "device/get";
    if (topic == matchDevice) {
      publishDevice();
    }

    // Get IO order
    ExpansionStruct *expansion = io.getExpansions();
    for (uint8_t e = 0; e < io.getExpansionsNum(); e++) {
      if (expansion[e].exists) {
        for (uint8_t i = 0; i < io.getMaxInputNum(); i++) {
          if (expansion[e].input[i].exists) {
            // reset input state
            if (topic.equals(_baseTopic + "input/reset") && payload.equals(String(expansion[e].input[i].uid))) {
              monitor.setMessage("Resetting from MQTT input " + String(expansion[e].input[i].uid), MonitorSuccess);

              io.resetInput(e, i);
            }
            // get input state
            if (topic.equals(_baseTopic + "input/get") && payload.equals(String(expansion[e].input[i].uid))) {
              monitor.setMessage("Updating MQTT input " + String(expansion[e].input[i].uid), MonitorSuccess);

              publishInput(e, i);
            }
          }
        }
        for (uint8_t i = 0; i < io.getMaxOutputNum(); i++) {
          if (expansion[e].output[i].exists) {
            // reset output state
            if (topic.equals(_baseTopic + "output/reset") && payload.equals(String(expansion[e].output[i].uid))) {
              monitor.setMessage("Resetting from MQTT output " + String(expansion[e].output[i].uid), MonitorSuccess);

              io.resetOutput(e, i);
            }
            // get output state
            if (topic.equals(_baseTopic + "output/get") && payload.equals(String(expansion[e].output[i].uid))) {
              monitor.setMessage("Updating MQTT output " + String(expansion[e].output[i].uid), MonitorSuccess);

              publishOutput(e, i);
            }

            // set output state
            if (topic.equals(_baseTopic + "output/set/" + String(expansion[e].output[i].uid))) {
              monitor.setMessage("Setting from MQTT output " + String(expansion[e].output[i].uid) + " to " + payload, MonitorSuccess);

              io.setOutput(e, i, payload.toInt());
            }
          }
        }
      }
    }
  }

  /**
   * Publish to MQTT io topics.
   *
   * An io changed in the loop of the previous publish can have an update time after this publish:
   * the last published update time prevents to publish it twice.
   *
   * @param   ios         An io instance
   * @param   published   The last published update time of this io
   * @param   pulse       The last published total of pulses of this io
   * @param   force       Force publish even if value did not changed
   */
  void publishIo(String topic, IoStruct ios, uint32_t &published, uint32_t &pulse, uint8_t force = false) {
    if (ios.exists) {
      String idTopic = String(ios.uid);

      if (force || (ios.update >= _lastPublish && ios.update != published)) {
        published = ios.update;

        // Always publish state
        publishMessage(topic + "state/" + idTopic, String(ios.state));
        publishMessage(topic + "voltage/" + idTopic, String(ios.voltage));
        if (ios.state || ios.pulse != pulse) {
          // Publish pulse on high state, or if whole pulses have been counted since last publish (network or web slowed down the loop)
          pulse = ios.pulse;
          publishMessage(topic + "pulse/" + idTopic, String(ios.pulse));
          publishMessage(topic + "partialPulse/" + idTopic, String(ios.partialPulse));
        }
        if (!ios.state) {
          // Pubish timer only on low state
          publishMessage(topic + "high/" + idTopic, String(ios.high));
          publishMessage(topic + "partialHigh/" + idTopic, String(ios.partialHigh));
          publishMessage(topic + "low/" + idTopic, String(ios.low));
          publishMessage(topic + "partialLow/" + idTopic, String(ios.partialLow));
        }

      } else if (state.getTime() - _lastStatistic > 60000) {
        // Refresh timer every minutes
        publishMessage(topic + "high/" + idTopic, String(ios.high));
        publishMessage(topic + "partialHigh/" + idTopic, String(ios.partialHigh));
        publishMessage(topic + "low/" + idTopic, String(ios.low));
        publishMessage(topic + "partialLow/" + idTopic, String(ios.partialLow));
      }
    }
  }


public:
  OptaLinkerMqtt(OptaLinkerVersion &_version, OptaLinkerState &_state, OptaLinkerMonitor &_monitor, OptaLinkerBoard &_board, OptaLinkerConfig &_config, OptaLinkerIo &_io, OptaLinkerNetwork &_network, OptaLinkerRs485 &_rs485) : version(_version), state(_state), monitor(_monitor), board(_board), config(_config), io(_io), network(_network), rs485(_rs485) {
    // Required for static callback.
    instance = this;
  }

  uint8_t setup() {
    // Disable MQTT feature
    if (config.getMqttIp().toString().equals("0.0.0.0")) {
      disable();

      return 1;
    }

    monitor.setMessage(LabelMqttSetup + config.getMqttIp().toString() + ":" + String(config.getMqttPort()), MonitorAction);

    _baseTopic = config.getMqttBase() + config.getDeviceId() + "/";

    board.setFreeze();
    if (network.isEthernet()) {
      _genericClient.begin(config.getMqttIp().toString().c_str(), config.getMqttPort(), _ethernetClient);
    } else {
      _genericClient.begin(config.getMqttIp().toString().c_str(), config.getMqttPort(), _wifiClient);
    }
    _genericClient.onMessage(staticReceiveMessage);
    // Last will: broker publishes "offline" (retained) if device disappears without disconnecting
    _genericClient.setWill((_baseTopic + "device/status").c_str(), "offline", true, 1);
    board.unsetFreeze();

    connect();

    return 1;
  }

  uint8_t loop() {
    connect();
    if (isConnected()) {

      // Write periodically all inputs values to MQTT
      if (config.getMqttInterval() > 0 && ((state.getTime() - _lastUpdate) > (config.getMqttInterval() * 1000))) {
        _lastUpdate = state.getTime();
        publishDevice();
        publishInputs();
      }

      // Write changed inputs values to MQTT
      if (io.isPoll()) {
        ExpansionStruct *expansion = io.getExpansions();
        for (uint8_t e = 0; e < io.getExpansionsNum(); e++) {
          if (expansion[e].exists) {
            for (uint8_t i = 0; i < 16; i++) {
              publishIo(_baseTopic + "input/", io.copyIo(expansion[e].input[i]), _published[e][i], _publishedPulse[e][i]);
            }
            for (uint8_t i = 0; i < 8; i++) {
              publishIo(_baseTopic + "output/", io.copyIo(expansion[e].output[i]), _published[e][16 + i], _publishedPulse[e][16 + i]);
            }
          }
        }
        _lastPublish = state.getTime();
        // every minute publish "high" stats
        if (state.getTime() - _lastStatistic > 60000) {
          _lastStatistic = state.getTime();

          // publish watchdog time
          publishMessage(_baseTopic + "watchdog", String(_lastStatistic));
        }
      }

      // Read output command from MQTT
      if (state.getTime() - _pollLast > _pollDelay) { // try to fix stability
        _pollLast = state.getTime();
        _genericClient.loop();
      }

      // Write rs485 incoming message to MQTT
      if (config.getRs485ToMqtt() && rs485.incoming()) {
        publishMessage(_baseTopic + "rs485", rs485.received());
      }

    }

    // Fix LED if MQTT is connected
    if (isConnected()) {
      board.setGreen(1);
    // Blink LEDs if MQTT is notconnected
    } else if (state.getTime() - _ledLast > 750) {
      _ledLast = state.getTime();
      _ledState = _ledState ? 0 : 1;

      board.setGreen(network.isConnected() ? _ledState : 0);
    }

    // Check button to publish inputs to MQTT
    if (isConnected() && board.isPushDuration(0, 1000)) {
      publishDevice();
      publishInputs();
    }

    return 1;
  }

  /**
   * Set publish QoS.
   *
   * Default is 1. QoS 0 does not wait for broker acknowledgment,
   * it is faster with lots of io (publishInputs()) but messages can be lost.
   *
   * @param   qos   The QoS (0 or 1)
   */
  void setPublishQos(uint8_t qos) {
    _publishQos = qos > 0 ? 1 : 0;
  }

  /**
   * Check if it is conected to MQTT server.
   */
  uint8_t isConnected() {

    return _isConnected;
  }

  /**
   * Subscribe to a topic.
   *
   * @param   topic   The topic to subscribe to
   *
   * @return  1 on success, else 0
   */
  uint8_t subscribeTopic(String topic) {
    if(isConnected()) {
      _genericClient.subscribe(topic);

      return 1;
    }

    return 0;
  }

  /**
   * Publish a message.
   *
   * @param   topic     The topic to publish to
   * @param   message   The message (payload) to publish
   *
   * @return  1 on success, else 0
   */
  uint8_t publishMessage(String topic, String message) {
    if(isConnected()) {
      if (_genericClient.publish(topic.c_str(), message.c_str(), true, _publishQos)) {
        _publishCount++;
        _publishLast = (uint32_t)time(NULL);
      }

      return 1;
    }

    return 0;
  }

  /**
   * Write MQTT statistics to a JSON object.
   *
   * @param   doc   The JSON object to fill
   */
  void writeStatsToJson(JsonObject doc) {
    doc["connected"] = isConnected();
    doc["connections"] = _connectCount;
    doc["failures"] = _connectFailCount;
    doc["lastConnection"] = _connectLast;
    doc["lastError"] = _connectError;
    doc["publications"] = _publishCount;
    doc["lastPublication"] = _publishLast;
  }

  /**
   * Publish all device informations.
   */
  void publishDevice() {
    if (network.isConnected() && isConnected()) {
      monitor.setMessage(LabelMqttPublishDevice, MonitorAction);

      publishMessage(_baseTopic + "device/type", board.getName());
      publishMessage(_baseTopic + "device/ip", network.getLocalIp().toString());
      publishMessage(_baseTopic + "device/revision", String(version.toInt()));
      publishMessage(_baseTopic + "device/ota", String(version.getOtaState()));
    }
  }

  /**
   * Publish one input on demand.
   * 
   * @param   e   The expension number
   * @param   i   The input number
   */
  void publishInput(uint8_t e, uint8_t i) {
      monitor.setMessage(LabelMqttPublishInput, MonitorAction);

      ExpansionStruct *expansion = io.getExpansions();
      if (expansion[e].exists) {
        publishIo(_baseTopic + "input/", io.copyIo(expansion[e].input[i]), _published[e][i], _publishedPulse[e][i], true);
      }
  }

  /**
   * Publish one output on demand.
   * 
   * @param   e   The expension number
   * @param   i   The input number
   */
  void publishOutput(uint8_t e, uint8_t i) {
      monitor.setMessage(LabelMqttPublishOutput, MonitorAction);

      ExpansionStruct *expansion = io.getExpansions();
      if (expansion[e].exists) {
        publishIo(_baseTopic + "output/", io.copyIo(expansion[e].output[i]), _published[e][16 + i], _publishedPulse[e][16 + i], true);
      }
  }

  /**
   * Publish all inputs values.
   */
  void publishInputs() {
    if (network.isConnected() && isConnected()) {
      monitor.setMessage(LabelMqttPublishInputs, MonitorAction);

      ExpansionStruct *expansion = io.getExpansions();
      for (uint8_t e = 0; e < io.getExpansionsNum(); e++) {
        if (expansion[e].exists) {
          for (uint8_t i = 0; i < 16; i++) {
            publishIo(_baseTopic + "input/", io.copyIo(expansion[e].input[i]), _published[e][i], _publishedPulse[e][i], true);
          }
          for (uint8_t o = 0; o < 8; o++) {
            publishIo(_baseTopic + "output/", io.copyIo(expansion[e].output[o]), _published[e][16 + o], _publishedPulse[e][16 + o], true);
          }
        }
      }
    }
  }

  /**
   * Check if distant server is alive.
   *
   * @return  1 if distant server is alive, else 0
   */
  uint8_t isWatched() {
    // Return true if there are no distant watchdog
    if (_watchdogLast == 0) {
      return 1;
    }

    // Check if last received message is more than 5 minutes
    return (state.getTime() - _watchdogLast) < 300000 ? 1 : 0;
  }

}; // class OptaLinkerMqtt

} // namespace optalinker

#endif // #ifndef OPTALINKER_MQTT_H

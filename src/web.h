/*
 * OptaLinker
 *
 * Author: Jean-Christian Paul Denis
 * Source: https://github.com/JcDenis/OptaLinker
 *
 * @see OptaLinker.h
 * @see README.md file
 */

#ifndef OPTALINKER_WEB_H
#define OPTALINKER_WEB_H

#include <Ethernet.h>
#include <WiFi.h>

#include "OptaLinkerModule.h"
#include "digest.h"
#include "html.h"

namespace optalinker {

class OptaLinkerVersion;
class OptaLinkerState;
class OptaLinkerMonitor;
class OptaLinkerBoard;
class OptaLinkerConfig;
class OptaLinkerIo;
class OptaLinkerNetwork;
class OptaLinkerClock;
class OptaLinkerMqtt;

/**
 * OptaLinker Library web server module.
 *
 * Manage web server interface.
 */
class OptaLinkerWeb : public OptaLinkerModule {

private:
  OptaLinkerVersion &version;
  OptaLinkerState &state;
  OptaLinkerMonitor &monitor;
  OptaLinkerBoard &board;
  OptaLinkerConfig &config;
  OptaLinkerIo &io;
  OptaLinkerNetwork &network;
  OptaLinkerClock &clock;
  OptaLinkerMqtt &mqtt;

  /**
   * Web ethernet server.
   */
  EthernetServer _ethernetServer;

  /**
   * Web Wifi server.
   */
  WiFiServer _wifiServer;

  /**
   * Web server is started.
   */
  uint8_t _isStarted = 0;

  /**
   * Login of the clients.
   */
  OptaLinkerDigest _digest;

  /**
   * Received header line.
   *
   * Large enough for a digest Authorization header (about 400 characters, 500 with a long user name).
   * Not a local variable: library loop thread has a small stack.
   */
  char _line[640];

  /**
   * Handle client.
   *
   * @param   client  The web server client
   */
  void handleClient(Client *&client) {
    client->setTimeout(5000);
    String webConnectRequest = "";
    String webConnectAuthorization = "";
    String webConnectOrigin = "";
    String webConnectHost = "";
    uint32_t webConnectLength = 0;
    uint32_t webConnectContentLength = 0;
    uint8_t webConnectBlank = 1;
    _line[0] = '\0';

    while (client->connected()) {
      if (!client->available()) { // Try to kill Wifi waiting client
        for (uint8_t i = 0; i < 250; i++) {
          delay(1);
          if (client->available()) {
            break;
          }
        }
        if (!client->available()) {
          client->stop();
          break;
        }
      }

      if (client->available()) {  // Wifi server client "available" sometimes freeze too long for the loop.
        char webChar = client->read(); // Read client request

        // End of headers (blank line)
        if (webChar == '\n' && webConnectBlank) {
          if (isAllowed(client, webConnectRequest, webConnectAuthorization, webConnectOrigin, webConnectHost, webConnectContentLength)) {
            if (webConnectRequest.startsWith("POST /form ")) {
              receiveConfig(client, webConnectContentLength);
            } else if (webConnectRequest.startsWith("POST /names ")) {
              receiveNames(client, webConnectContentLength);
            } else if (webConnectRequest.startsWith("GET /names ")) {
              sendNames(client);
            } else if (webConnectRequest.startsWith("GET /publish ")) {
              receivePublish(client);
            } else if (webConnectRequest.startsWith("GET /config ")) {
              sendConfig(client);
            } else if (webConnectRequest.startsWith("GET /data ")) {
              sendData(client);
            } else if (webConnectRequest.startsWith("GET /io ")) {
              sendIo(client);
            } else if (webConnectRequest.startsWith("GET /device ")) {
              sendDevice(client);
            } else if (webConnectRequest.startsWith("GET /info ")) {
              sendPage(client, web_info_html);
            } else if (webConnectRequest.startsWith("GET /log ")) {
              sendPage(client, web_log_html);
            } else if (webConnectRequest.startsWith("GET /system ")) {
              sendSystem(client);
            } else if (webConnectRequest.startsWith("GET /events ")) {
              sendEvents(client);
            } else if (webConnectRequest.startsWith("POST /reset ")) {
              receiveReset(client, webConnectContentLength);
            } else if (webConnectRequest.startsWith("GET / ")) {
              sendHome(client);
            } else if (webConnectRequest.startsWith("GET /favicon.ico")) {
              sendFavicon(client);
            } else {
              sendError(client);
            }
          }
          client->stop();
          break;
        }

        // End of a header line: parse it
        if (webChar == '\n') {
          webConnectBlank = 1;
          _line[webConnectLength] = '\0';
          String line = String(_line);
          line.trim(); // remove trailing \r

          // First line is the request
          if (webConnectRequest.length() == 0) {
            if (line.startsWith("GET /") || line.startsWith("POST /")) {
              webConnectRequest = line;
            }
          } else {
            readHeader(line, "Authorization:", webConnectAuthorization);
            readHeader(line, "Origin:", webConnectOrigin);
            readHeader(line, "Host:", webConnectHost);
            // Body length (for POST)
            String length = "";
            if (readHeader(line, "Content-Length:", length)) {
              webConnectContentLength = (uint32_t)length.toInt();
            }
          }

          webConnectLength = 0;
          _line[0] = '\0';

        // Store header char (truncate too long lines)
        } else if (webChar != '\r') {
          webConnectBlank = 0;
          if (webConnectLength < sizeof(_line) - 1) {
            _line[webConnectLength++] = webChar;
          }
        }
      }
    }
    client->stop();
  }

  /**
   * Read the value of a header line, if it has the given name.
   *
   * @param   line    The header line
   * @param   name    The header name, with colon
   * @param   value   The value to set
   *
   * @return  True if the line is this header
   */
  bool readHeader(const String &line, const char *name, String &value) {
    const size_t length = strlen(name);
    if (!line.substring(0, length).equalsIgnoreCase(name)) {
      return false;
    }
    value = line.substring(length);
    value.trim();

    return true;
  }

  /**
   * Check if a request can be served, else send the answer.
   *
   * @param   client          The client
   * @param   request         The request line
   * @param   authorization   The Authorization header
   * @param   origin          The Origin header
   * @param   host            The Host header
   * @param   contentLength   The body length
   *
   * @return  True if allowed
   */
  bool isAllowed(Client *&client, const String &request, const String &authorization, const String &origin, const String &host, uint32_t contentLength) {
    // A page of another site must not use the login memorized by the browser.
    // Origin is sent by browsers only: http://<host>. Scripts do not send it.
    if (origin.length() > 0) {
      int start = origin.indexOf("://");
      if (start < 0 || !origin.substring(start + 3).equalsIgnoreCase(host)) {
        monitor.setMessage(LabelWebOrigin, MonitorWarning);
        skipBody(client, contentLength);
        sendRefused(client, "403 Forbidden", "Request from another site refused.");

        return false;
      }
    }

    int space = request.indexOf(' ');
    String method = request.substring(0, space);
    String uri = request.substring(space + 1);
    uri = uri.substring(0, uri.indexOf(' '));

    DigestResult result = _digest.check(authorization, method, uri, config.getDeviceUser(), config.getDevicePassword());
    if (result == DigestValid) {
      if (method.equals("POST")) {
        _digest.renew();  // a signed POST can be used only once
      }

      return true;
    }

    skipBody(client, contentLength);
    if (result == DigestLocked) {
      monitor.setMessage(LabelWebAuthLocked, MonitorWarning);
      sendRefused(client, "429 Too Many Requests", "Too many wrong passwords. Try again in one minute.");
    } else {
      if (result == DigestWrong) {
        monitor.setMessage(LabelWebAuthFail, MonitorWarning);
      }
      sendAuth(client, result == DigestStale);
    }

    return false;
  }

  /**
   * Read and forget the body of a refused request.
   *
   * If connection is closed before, the browser can lose the answer.
   *
   * @param   client          The client
   * @param   contentLength   The body length
   */
  void skipBody(Client *&client, uint32_t contentLength) {
    uint32_t start = millis();
    uint32_t count = 0;
    while (count < contentLength && count < 4096 && client->connected() && (millis() - start) < 1000) {
      if (client->available()) {
        client->read();
        count++;
      } else {
        delay(1);
      }
    }
  }

  /**
   * Read the body of a request.
   *
   * @param   client          The client
   * @param   contentLength   The body length
   * @param   maxLength       The maximum body length
   * @param   body            The body to fill
   *
   * @return  True if the whole body is received
   */
  bool readBody(Client *&client, uint32_t contentLength, uint32_t maxLength, String &body) {
    // Missing or unexpected body length
    if (contentLength == 0 || contentLength > maxLength) {
      return false;
    }

    // Read exactly Content-Length bytes, body can arrive in several network packets
    body.reserve(contentLength);
    uint32_t start = millis();
    while (body.length() < contentLength && client->connected() && (millis() - start) < 5000) {
      if (client->available()) {
        body += (char)client->read();
      } else {
        delay(1);
      }
    }

    return body.length() >= contentLength;
  }

  /**
   * Send a short refusal message.
   *
   * @param   client    The client
   * @param   status    The HTTP status
   * @param   message   The message
   */
  void sendRefused(Client *&client, const char *status, const char *message) {
    client->print("HTTP/1.1 ");
    client->println(status);
    client->println("Content-Type: text/plain");
    client->println("Connection: close");
    client->println();
    client->println(message);
  }

  /**
   * Send favicon.
   *
   * @param   client  The client
   */
  void sendFavicon(Client *&client) {
    client->println("HTTP/1.1 200 OK");
    client->println("Content-Type: image/x-icon");
    client->println("Connection: close");
    client->println();

    const size_t bufferSize = 48;
    uint8_t buffer[bufferSize];
    const size_t total = sizeof web_favicon_hex;
    for (size_t i = 0; i < total; i += bufferSize) {
      const size_t len = (total - i) < bufferSize ? (total - i) : bufferSize;
      memcpy_P(buffer, web_favicon_hex + i, len);
      client->write(buffer, len);
    }
  }


  /**
   * Send digest authentication request.
   *
   * @param   client  The client
   * @param   stale   True if only the nonce must be changed
   */
  void sendAuth(Client *&client, bool stale) {
    client->println("HTTP/1.1 401 Unauthorized");
    client->print("WWW-Authenticate: ");
    client->println(_digest.getChallenge(stale));
    client->println("Content-Type: text/html");
    client->println("Connection: close");
    client->println();
    client->println(web_begin_html);
    client->println(web_auth_html);
    client->println(web_end_html);
  }


  /**
   * Send error page.
   *
   * @param   client  The client
   */
  void sendError(Client *&client) {
    client->println("HTTP/1.1 404 Not Found");
    client->println("Content-Type: text/html");
    client->println("Connection: close");
    client->println();
    client->println(web_begin_html);
    client->println(web_error_html);
    client->println(web_end_html);
  }


  /**
   * Send home page (io list).
   *
   * @param   client  The client
   */
  void sendHome(Client *&client) {
    client->println("HTTP/1.1 200 OK");
    client->println("Content-Type: text/html");
    client->println("Connection: close");
    client->println();
    client->println(web_begin_html);
    client->println(web_home_html);
    client->println(web_end_html);
  }


  /**
   * Send device page (configuration).
   *
   * @param   client  The client
   */
  void sendDevice(Client *&client) {
    client->println("HTTP/1.1 200 OK");
    client->println("Content-Type: text/html");
    client->println("Connection: close");
    client->println();
    client->println(web_begin_html);
    client->println(web_device_html);
    client->println(web_end_html);
  }


  /**
   * Send names page (names of inputs and outputs).
   *
   * @param   client  The client
   */
  void sendNames(Client *&client) {
    client->println("HTTP/1.1 200 OK");
    client->println("Content-Type: text/html");
    client->println("Connection: close");
    client->println();
    client->println(web_begin_html);
    client->println(web_names_html);
    client->println(web_end_html);
  }


  /**
   * Send config JSON contents.
   *
   * @param   client  The client
   */
  void sendPage(Client *&client, const char *html) {
    client->println("HTTP/1.1 200 OK");
    client->println("Content-Type: text/html");
    client->println("Connection: close");
    client->println();
    client->println(web_begin_html);
    client->println(html);
    client->println(web_end_html);
  }


  void sendJson(Client *&client, const String &json) {
    client->println("HTTP/1.1 200 OK");
    client->println("Content-Type: application/json");
    client->println("Connection: close");
    client->println();
    client->println(json);
  }


  /**
   * Send device, network, time and MQTT state for the info page.
   *
   * @param   client  The client
   */
  void sendSystem(Client *&client) {
    JsonDocument doc;
    doc["deviceId"] = config.getDeviceId();
    doc["version"] = version.toString();
    doc["name"] = board.getName();
    doc["hostname"] = network.getHostname();
    doc["otaState"] = version.getOtaState();
    doc["otaVersion"] = version.getOtaVersion();
    doc["uptime"] = board.getUptime();
    doc["resetReason"] = board.getResetReason();
    doc["expansions"] = io.getExpansionsNum() - 1;

    doc["time"] = clock.toString();
    doc["epoch"] = (uint32_t)time(NULL);
    doc["gmt"] = config.getTimeOffset();
    doc["timeServer"] = config.getTimeServer();

    JsonObject net = doc["network"].to<JsonObject>();
    net["type"] = network.isEthernet() ? "Ethernet" : (network.isAccessPoint() ? "WiFi access point" : "WiFi");
    net["connected"] = network.isConnected();
    net["dhcp"] = config.getNetworkDhcp();
    net["ip"] = network.getLocalIp().toString();
    net["subnet"] = network.getSubnetMask().toString();
    net["gateway"] = network.getGatewayIp().toString();
    net["dns"] = network.getDnsIp().toString();
    net["mac"] = network.getMacAddress();
    if (!network.isEthernet()) {
      net["ssid"] = config.getNetworkSsid();
      net["rssi"] = network.getRssi();
    }

    JsonObject mq = doc["mqtt"].to<JsonObject>();
    mq["server"] = config.getMqttIp().toString();
    mq["port"] = config.getMqttPort();
    mq["user"] = config.getMqttUser();
    mq["base"] = config.getMqttBase();
    mq["interval"] = config.getMqttInterval();
    mqtt.writeStatsToJson(mq);

    String jsonString;
    serializeJson(doc, jsonString);
    sendJson(client, jsonString);
  }


  /**
   * Send the last messages of the monitor.
   *
   * @param   client  The client
   */
  void sendEvents(Client *&client) {
    sendJson(client, monitor.writeLogToJson());
  }


  /**
   * Handle a request to reset counters, without reboot.
   *
   * Body: {"io":"all"} for all inputs and outputs, {"io":"I1.3"} for input 3 of expansion 1, {"io":"O0.2"} for output 2 of the main board.
   *
   * @param   client          The client
   * @param   contentLength   The body length
   */
  void receiveReset(Client *&client, uint32_t contentLength) {
    String body = "";
    bool isDone = false;
    JsonDocument doc;
    if (readBody(client, contentLength, 64, body) && !deserializeJson(doc, body.c_str(), body.length())) {
      const String target = doc["io"] | "";
      if (target == "all") {
        io.clearIo();
        isDone = true;
      } else if (target.length() > 3 && (target[0] == 'I' || target[0] == 'O') && target.indexOf('.') > 1) {
        const int dot = target.indexOf('.');
        const long e = target.substring(1, dot).toInt();
        const long n = target.substring(dot + 1).toInt();
        if (e >= 0 && e < 256 && n >= 0 && n < 256) {
          isDone = io.clearOne((uint8_t)e, (uint8_t)n, target[0] == 'O') > 0;
        }
      }
    }

    client->println(isDone ? "HTTP/1.1 200 OK" : "HTTP/1.1 400 Bad Request");
    client->println("Content-Type: application/json");
    client->println("Connection: close");
    client->println();
    client->println(isDone ? "{\"status\":\"success\",\"message\":\"Counters reset\"}" : "{\"status\":\"error\",\"message\":\"Counters not reset\"}");
  }


  void sendConfig(Client *&client) {
    client->println("HTTP/1.1 200 OK");
    client->println("Content-Type: application/json");
    client->println("Connection: close");
    client->println();
    client->println(config.writeToJson(true));
  }


  /**
   * Send io JSON contents.
   *
   * @param   client  The client
   */
  void sendIo(Client *&client) {
    client->println("HTTP/1.1 200 OK");
    client->println("Content-Type: application/json");
    client->println("Connection: close");
    client->println();
    client->println(io.writeToJson(true));
  }


  /**
   * Send device JSON contents.
   *
   * @param   client  The client
   */
  void sendData(Client *&client) {
    JsonDocument doc;
    doc["deviceId"] = config.getDeviceId();
    doc["version"] = version.toString();
    doc["name"] = board.getName();
    doc["hostname"] = network.getHostname();
    doc["defaultLogin"] = config.getDeviceUser().equals(OPTALINKER_DEVICE_USER) && config.getDevicePassword().equals(OPTALINKER_DEVICE_PASSWORD) ? 1 : 0;
    doc["mqttConnected"] = mqtt.isConnected();
    doc["time"] = clock.toString();
    doc["gmt"] = config.getTimeOffset();
    doc["otaState"] = String(version.getOtaState());
    doc["otaVersion"] = String(version.getOtaVersion());

    // io
    JsonDocument exp;
    String stringExp = io.writeToJson(true);
    DeserializationError error = deserializeJson(exp, stringExp.c_str(), stringExp.length());
    if (!error) {
      doc["expansion"] = exp;
    }

    String jsonString;
    serializeJson(doc, jsonString);

    client->println("HTTP/1.1 200 OK");
    client->println("Content-Type: application/json");
    client->println("Connection: close");
    client->println();
    client->println(jsonString);
  }


  /**
   * Handle received configuration.
   *
   * @param   client  The client
   */
  void receiveConfig(Client *&client, uint32_t contentLength) {
    monitor.setMessage(LabelWebConfig, MonitorAction);

    bool isValid = true;
    String jsonString = "";

    String oldDevicePassword = config.getDevicePassword();
    String oldNetPassword = config.getNetworkPassword();
    String oldMqttPassword = config.getMqttPassword();

    board.setFreeze();
    if (!readBody(client, contentLength, 4096, jsonString)) {
      isValid = false;
    }
    board.pingTimeout();

    if (!isValid || config.readFromJson(jsonString.c_str(), jsonString.length()) < 1) {
      monitor.setMessage(LabelWebConfigFail, MonitorWarning);
      isValid = false;
    } else {
      if (config.getDeviceUser() == "") {  // device user must be set
        monitor.setMessage(LabelWebConfigFailUser, MonitorWarning);
        isValid = false;
      }
      if (config.getDevicePassword() == "") {  // get old device password if none set
        monitor.setMessage(LabelWebConfigKeepDevice, MonitorInfo);
        config.setDevicePassword(oldDevicePassword);
      }
      if (config.getNetworkPassword() == "" && config.getNetworkSsid() != "") {  // get old wifi password if none set
        monitor.setMessage(LabelWebConfigKeepWifi, MonitorInfo);
        config.setNetworkPassword(oldNetPassword);
      }

      if (config.getMqttPassword() == "" && config.getMqttUser() != "") {  // get old mqtt password if none set
        monitor.setMessage(LabelWebConfigKeepMqtt, MonitorInfo);
        config.setMqttPassword(oldMqttPassword);
      }
    }
    board.pingTimeout();

    if (isValid) {
      if (config.getClearIo() > 0) {
        io.clearIo();
        config.setClearIo(0);
      }
      config.writeToFile();

      client->println("HTTP/1.1 200 OK");
      client->println("Content-Type: application/json");
      client->println("Connection: close");
      client->println();
      client->println("{\"status\":\"success\",\"message\":\"Configuration updated\"}");
      client->stop();

      board.reboot();
    } else {
      // Received values may have been partially applied, restore stored configuration
      config.readFromFile();
      config.setClearIo(0);

      client->println("HTTP/1.1 403 FORBIDDEN");
      client->println("Content-Type: application/json");
      client->println("Connection: close");
      client->println();
      client->println("{\"status\":\"error\",\"message\":\"Configuration not updated\"}");
    }
    board.unsetFreeze();
  }


  /**
   * Handle received names of inputs and outputs.
   *
   * No reboot is required: outputs do not change.
   *
   * @param   client          The client
   * @param   contentLength   The body length
   */
  void receiveNames(Client *&client, uint32_t contentLength) {
    String body = "";
    const bool isValid = readBody(client, contentLength, 8192, body) && io.readNamesFromJson(body.c_str(), body.length());
    const bool isStored = isValid && io.writeNamesToFile();

    client->println(isStored ? "HTTP/1.1 200 OK" : (isValid ? "HTTP/1.1 500 Internal Server Error" : "HTTP/1.1 400 Bad Request"));
    client->println("Content-Type: application/json");
    client->println("Connection: close");
    client->println();
    client->println(isStored ? "{\"status\":\"success\",\"message\":\"Names updated\"}" : "{\"status\":\"error\",\"message\":\"Names not updated\"}");
  }


  /**
   * Handle receive MQTT publish commnand.
   *
   * @param   client  The client
   */
  void receivePublish(Client *&client) {
    mqtt.publishDevice();
    mqtt.publishInputs();

    client->println("HTTP/1.1 200 OK");
    client->println("Content-Type: application/json");
    client->println("Connection: close");
    client->println();
    client->println("{\"status\":\"success\",\"message\":\"Informations published\"}");
  }

public:
  OptaLinkerWeb(OptaLinkerVersion &_version, OptaLinkerState &_state, OptaLinkerMonitor &_monitor, OptaLinkerBoard &_board, OptaLinkerConfig &_config, OptaLinkerIo &_io, OptaLinkerNetwork &_network, OptaLinkerClock &_clock, OptaLinkerMqtt &_mqtt) : version(_version), state(_state), monitor(_monitor), board(_board), config(_config), io(_io), network(_network), clock(_clock), mqtt(_mqtt) {}

  uint8_t setup() {
    monitor.setMessage(LabelWebSetup, MonitorAction);

    if (!_digest.setup()) {
      // Without random secret, login can not be trusted. Other modules must keep working.
      monitor.setMessage(LabelWebRandomFail, MonitorFail);
      disable();

      return 1;
    }

    _ethernetServer = EthernetServer(80);
    _wifiServer = WiFiServer(80);

    startServer();

    return 1;
  }

  uint8_t loop() {
    // Lock: OTA thread can stop/start server while a client is handled
    lock();
    if (isStarted() && network.isConnected() && state.isOdd()) {  // state.isOdd() leave place for other things
      // generic client
      Client *webClient = nullptr;
      if (network.isEthernet()) {
        EthernetClient webEthernetClient = _ethernetServer.accept();
        if (webEthernetClient) {
          webClient = &webEthernetClient;
          handleClient(webClient);
        }
      } else {
        WiFiClient webWifiClient = _wifiServer.accept();
        if (webWifiClient) {
          webClient = &webWifiClient;
          handleClient(webClient);
        }
      }
    }
    unlock();

    return 1;
  }

  uint8_t startServer() {
    lock();
    if (!_isStarted) {
      monitor.setMessage(LabelWebStart, MonitorInfo);
      if (network.isEthernet()) {
        _ethernetServer.begin();
        _isStarted = 1;
      } else {
        _wifiServer.begin();
        _isStarted = 1;
      }
    }

    unlock();

    return _isStarted;
  }

  uint8_t stopServer() {
    lock();
    if (_isStarted) {
      monitor.setMessage(LabelWebStop, MonitorWarning);
      if (network.isEthernet()) {
        _ethernetServer.end();
        _isStarted = 0;
      } else {
        _wifiServer.end();
        _isStarted = 0;
      }
    }

    unlock();

    return _isStarted;
  }

  uint8_t isStarted() {

    return _isStarted;
  }


}; // class OptaLinkerWeb

} // namespace optalinker

#endif // #ifndef OPTALINKER_WEB_H
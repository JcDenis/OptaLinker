/*
 * OptaLinker
 *
 * Author: Jean-Christian Paul Denis
 * Source: https://github.com/JcDenis/OptaLinker
 *
 * see README.md file
 */

#ifndef OPTALINKER_H
#define OPTALINKER_H

#include <Arduino.h>
#include <mbed.h>
#include <Arduino_Portenta_OTA.h>
#include <ArduinoHttpClient.h>
#include "mbedtls/sha256.h"

#ifdef CORE_CM7

#include "version.h"
#include "state.h"
#include "monitor.h"
#include "board.h"
#include "store.h"
#include "config.h"
#include "io.h"
#include "network.h"
#include "clock.h"
#include "rs485.h"
#include "modbus.h"
#include "mqtt.h"
#include "web.h"

namespace optalinker {

/**
 * Main OptaLinker library class.
 *
 * * Call OptaLinker::getInstance() to use it.
 * * Library modules are share through threads.
 * * Library modules are pointers, call them like instance->board()->getName();
 */
class OptaLinker {

public:

  /**
   * OptaLinker library modules.
   */

  OptaLinkerVersion *version;
  OptaLinkerState *state;
  OptaLinkerMonitor *monitor;
  OptaLinkerBoard *board;
  OptaLinkerStore *store;
  OptaLinkerConfig *config;
  OptaLinkerNetwork *network;
  OptaLinkerClock *clock;
  OptaLinkerIo *io;
  OptaLinkerRs485 *rs485;
  OptaLinkerModbus *modbus;
  OptaLinkerMqtt *mqtt;
  OptaLinkerWeb *web;

  /**
   * Singleton OptaLinker caller.
   *
   * @return  OptaLinker uniq instance
   */
  static OptaLinker &getInstance() {
    static OptaLinker instance;

    return instance;
  }

  /**
   * Execute the setup process.
   *
   * @return StateType::StateRun on success
   */
  uint8_t setup() {

    // Setup OptaLinker library modules
    if (!version->setup()
      || !state->setup()
      || !monitor->setup()
      || !board->setup()
      || !store->setup()
      || !config->setup() // Even if disabled, we need to read #define
      || !io->setup()
      || !network->setup()
      || (clock->isEnabled() && !clock->setup())
      || (rs485->isEnabled() && !rs485->setup())
      || (modbus->isEnabled() && !modbus->setup())
      || (mqtt->isEnabled() && !mqtt->setup())
      || (web->isEnabled() && !web->setup())
    ) {

      // If an error occured, stop library execution
      return board->stop();
    }

    // Start OTA updater
    ota();

    // Display end of setup
    monitor->setMessage(LabelOptaLinkerLoop + version->toString(), MonitorSuccess);

    // Switch to RUN state
    return state->setType(StateRun);
  }

  /**
   * Execute the loop process.
   *
   * @return  StateType::StateRun on success
   */
  uint8_t loop() {

    // Loop through OptaLinker library modules
    if (!version->loop()
      || !state->loop()
      || !monitor->loop()
      || !board->loop()
      || !store->loop()
      || (config->isEnabled() && !config->loop())
      || !network->loop()
      || (clock->isEnabled() && !clock->loop())
      || !io->loop()
      || (rs485->isEnabled() && !rs485->loop())
      || (modbus->isEnabled() && !modbus->loop())
      || (mqtt->isEnabled() && !mqtt->loop())
      || (web->isEnabled() && !web->loop())
    ) {

      // If an error occured, stop library execution
      return board->stop();
    }

    // Move to main loop OTA state
    if (version->getOtaState() == OtaOngoing && (_otaLast == 0 || (state->getTime() - _otaLast > 10000))) { // 10s
      _otaLast = state->getTime();
      monitor->setMessage(LabelOptaLinkerUpdate, MonitorLock);
    }

    // OTA download stalled: main loop still feeds watchdog, so blocking socket would wait forever
    if (_otaDownloading && (millis() - _otaProgressTime > 60000)) { // 60s without data
      _otaDownloading = 0;
      monitor->setMessage(LabelUpdateStalled, MonitorFail);
      board->reboot();
    }

    uint8_t loopBenchmarkStart = 0;

    // Check if a known serial message arrives
    if (monitor->hasIncoming()) {

      String message = monitor->getIncoming();
      if (message.equals("print version")) {
        monitor->setMessage(version->toString());
      }

      if (message.equals("print config")) {
        monitor->setMessage(config->writeToJson(false));
      }

      if (message.equals("print io")) {
        monitor->setMessage(io->writeToJson());
      }

      if (message.equals("print store")) {
        store->printKeys();
      }

      if (message.equals("print boot")) {
        monitor->setMessage(String(store->getBootCount()));
      }

      if (message.equals("print loop")) {
        loopBenchmarkStart = 1;
      }

      if (message.equals("print ip")) {
        monitor->setMessage(network->getLocalIp().toString());
      }

      if (message.equals("switch dhcp")) {
        config->setNetworkDhcp(config->getNetworkDhcp() ? false : true);
        config->writeToFile();
        monitor->setMessage(LabelOptaLinkerApply, MonitorWarning);
      }

      if (message.equals("switch wifi")) {
        config->setNetworkWifi(config->getNetworkWifi() ? false : true);
        config->writeToFile();
        monitor->setMessage(LabelOptaLinkerApply, MonitorWarning);
      }

      if (message.equals("print time")) {
        monitor->setMessage(clock->toString());
      }

      if (message.equals("update time")) {
        clock->synchronizeRtc();
      }

      if (message.equals("flash memory")) {
        if (store->formatMemory(1)) {
          board->reboot();
        }
      }

      if (message.equals("reset config")) {
        config->reset();
        board->reboot();
      }

      if (message.equals("reset io")) {
        io->initializeIo();
        io->clearIo();
      }

      if (message.equals("check ota")) {
        monitor->setMessage(LabelUpdateRevision + String(version->getOtaVersion()), MonitorInfo);
        monitor->setMessage(LabelUpdateState + String(version->getOtaState()), MonitorInfo);

        if (version->getOtaState() != OtaFail) {
          version->setOtaState(OtaRequest);
        }
      }

      if (message.equals("publish mqtt")) {
        mqtt->publishDevice();
        mqtt->publishInputs();
      }

      if (message.equals("reboot")) {
        board->reboot();
      }
    }

    // Start a loop benchmark
    if (loopBenchmarkStart && _benchmarkTime == 0) {
      monitor->setMessage(LabelOptaLinkerBenchmarkStart, MonitorAction);

      _benchmarkTime = state->getTime();
      _benchmarkCount = _benchmarkRepeat = _benchmarkSum = 0;

    // Count loops for benchmark
    } else if (_benchmarkTime > 0) {
      _benchmarkCount++;
      if (state->getTime() - _benchmarkTime > 1000) {
        monitor->setMessage(LabelOptaLinkerBenchmarkLine + String(_benchmarkCount));
        monitor->setMessage(LabelIoSample + io->getSampleStats());

        if (_benchmarkRepeat < 10) {
          _benchmarkTime = state->getTime();
          _benchmarkSum += _benchmarkCount;
          _benchmarkCount = 0;
          _benchmarkRepeat++;
        } else {
          _benchmarkTime = 0;

          monitor->setMessage(LabelOptaLinkerBenchmarkAverage + String(_benchmarkSum / 10));
        }
      }
    }

    return state->getType();
  }

  /**
   * Execute the OptaLinker library loop process in a dedicated thread.
   */
  void thread() {
    // Prevent start twice thread
    if (!_loopStarted) {
      monitor->setMessage(LabelOptaLinkerThread, MonitorAction);

      _loopStarted = 1;

      static rtos::Thread loopThread;
      loopThread.start([]() {
        // rtos::Thread.start() requires a static callback
        while(getInstance().loop()){
          // Because of thread, library loop and ino loop MUST use yield
          yield();
        }
      });
    }
  }

private:

  /**
   * Construct OptaLinker instance and construct library modules.
   */
  OptaLinker() {
    version  = new OptaLinkerVersion(1, 4, 7);
    state    = new OptaLinkerState();
    monitor  = new OptaLinkerMonitor(*state);
    board    = new OptaLinkerBoard(*state, *monitor);
    store    = new OptaLinkerStore(*monitor, *board);
    config   = new OptaLinkerConfig(*version, *monitor, *board, *store);
    network  = new OptaLinkerNetwork(*state, *monitor, *board, *config);
    clock    = new OptaLinkerClock(*state, *monitor, *board, *config, *network);
    io       = new OptaLinkerIo(*state, *monitor, *board, *store, *config);
    rs485    = new OptaLinkerRs485(*monitor, *board, *config);
    modbus   = new OptaLinkerModbus(*version, *state, *monitor, *board, *config, *network, *io, *rs485);
    mqtt     = new OptaLinkerMqtt(*version, *state, *monitor, *board, *config, *io, *network, *rs485);
    web      = new OptaLinkerWeb(*version, *state, *monitor, *board, *config, *io, *network, *clock, *mqtt);
  }

  /**
   * OptaLinker is a singleton: no copy.
   *
   * Use a reference: OptaLinker &linker = OptaLinker::getInstance();
   */
  OptaLinker(const OptaLinker&) = delete;
  OptaLinker& operator=(const OptaLinker&) = delete;

  uint32_t _benchmarkTime  = 0;
  uint32_t _benchmarkCount = 0;
  uint32_t _benchmarkSum   = 0;
  uint8_t _benchmarkRepeat = 0;
  uint8_t _loopStarted     = 0;

  uint8_t _otaStarted = 0;
  uint32_t _otaLast   = 0;

  /**
   * OTA download progress.
   *
   * Written by OTA thread, read by main loop for stall detection.
   */
  FILE *_otaFile                       = nullptr;
  uint32_t _otaBytes                   = 0;
  uint32_t _otaTotal                   = 0;
  uint32_t _otaStartTime               = 0;
  uint32_t _otaReportTime              = 0;
  volatile uint32_t _otaProgressTime   = 0;
  volatile uint8_t _otaDownloading     = 0;

  /**
   * OTA firmware fingerprint.
   *
   * Expected SHA-256 of the .ota file (from version file, lowercase hex, empty if none)
   * and SHA-256 computed while downloading.
   */
  String _otaSha256 = "";
  mbedtls_sha256_context _otaShaContext;

  /**
   * OTA version file (JSON) download buffer.
   */
  char _otaJson[512]   = {0};
  uint32_t _otaJsonLen = 0;

  /**
   * OTA version file download body callback.
   */
  static void otaJsonChunk(const char *data, uint32_t length) {
    OptaLinker &ol = getInstance();

    otaFeedWatchdog();
    for (uint32_t i = 0; i < length && ol._otaJsonLen < sizeof(ol._otaJson) - 1; i++) {
      ol._otaJson[ol._otaJsonLen++] = data[i];
    }
    ol._otaJson[ol._otaJsonLen] = '\0';
  }

  /**
   * Report why the firmware version file can not be read.
   *
   * @param   url     The version file URL
   * @param   file    The reason
   * @param   detail  The displayed reason
   *
   * @return  0, no version
   */
  uint32_t otaVersionFail(const String &url, OtaFileType file, const String &detail) {
    monitor->setMessage(LabelUpdateVersionFileFail + url + " (" + detail + ")", MonitorWarning);
    version->setOtaFile(file);

    return 0;
  }

  /**
   * Get HTTP status of an URL.
   *
   * Only used to explain an error: MbedSocketClass does not give the status.
   *
   * @param   url  The URL (http only)
   *
   * @return  The HTTP status, 0 if unknown
   */
  int otaHttpStatus(const String &url) {
    String host, path;
    uint16_t port = 80;
    if (!otaParseHttpUrl(url, host, port, path)) {

      return 0;
    }

    EthernetClient ethernetClient;
    WiFiClient wifiClient;
    Client *client = network->isEthernet() ? static_cast<Client*>(&ethernetClient) : static_cast<Client*>(&wifiClient);
    HttpClient http(*client, host.c_str(), port);
    http.setHttpResponseTimeout(5000);
    otaFeedWatchdog();
    int status = http.get(path) == HTTP_SUCCESS ? http.responseStatusCode() : 0;
    http.stop();
    otaFeedWatchdog();

    return status > 0 ? status : 0;
  }

  /**
   * Get firmware version from the version file next to the firmware file.
   *
   * For update URL "http://server/path/firmware.ota", version file is "http://server/path/firmware.json",
   * with content like {"version":10401}. This links a firmware URL to its version:
   * a device configured with another URL (a test firmware for example) gets the version of this other firmware.
   *
   * Must be called from OTA thread, with web server stopped.
   *
   * @param   url     The firmware update URL
   * @param   socket  The network socket to use
   *
   * @return  The firmware version, 0 if there is no version file or on error
   */
  uint32_t otaVersionFromUrl(String url, MbedSocketClass *socket) {
    // Remove query and replace .ota extension by .json
    int query = url.indexOf('?');
    if (query >= 0) {
      url = url.substring(0, query);
    }
    if (!url.endsWith(".ota")) {
      version->setOtaFile(OtaFileOk);

      return 0;
    }
    url = url.substring(0, url.length() - 4) + ".json";

    _otaJsonLen = 0;
    _otaJson[0] = '\0';
    int length = socket->download(url.c_str(), url.startsWith("https://"), mbed::callback(otaJsonChunk));
    if (length < 0) {
      return otaVersionFail(url, OtaFileConnection, LabelUpdateFileConnection + String(length));
    }

    JsonDocument doc;
    // Length is 0 if server does not send it: only the content counts
    if (_otaJsonLen == 0 || deserializeJson(doc, _otaJson) != DeserializationError::Ok || doc["version"].isNull()) {
      int status = otaHttpStatus(url);
      if (status >= 300) {
        return otaVersionFail(url, OtaFileStatus, LabelUpdateFileStatus + String(status));
      }

      return _otaJsonLen == 0
        ? otaVersionFail(url, OtaFileEmpty, LabelUpdateFileEmpty)
        : otaVersionFail(url, OtaFileInvalid, LabelUpdateFileInvalid);
    }

    // Firmware fingerprint (optional)
    if (!doc["sha256"].isNull()) {
      _otaSha256 = doc["sha256"].as<String>();
      _otaSha256.trim();
      _otaSha256.toLowerCase();
    }

    version->setOtaFile(OtaFileOk);
    uint32_t value = doc["version"].as<uint32_t>();
    monitor->setMessage(LabelUpdateVersionFile + String(value), MonitorInfo);

    return value;
  }

  /**
   * Feed board watchdog during OTA download and decompress.
   */
  static void otaFeedWatchdog() {
    getInstance().board->pingTimeout();
  }

  /**
   * OTA download body callback.
   *
   * Replace MbedSocketClass default callback to write file AND report progress.
   * File path is the one used by Arduino_Portenta_OTA::decompress() (UPDATE_FILE_NAME_LZSS).
   * Total size comes from OTA header: first 4 bytes are payload length (without len and crc32 fields).
   */
  static void otaDownloadChunk(const char *data, uint32_t length) {
    OptaLinker &ol = getInstance();

    otaFeedWatchdog();
    ol._otaProgressTime = millis();

    if (ol._otaFile) {
      fwrite(data, 1, length, ol._otaFile);
    }
    mbedtls_sha256_update_ret(&ol._otaShaContext, (const unsigned char *)data, length);

    // Read total size from OTA header
    if (ol._otaBytes < 4) {
      for (uint32_t i = 0; i < length && ol._otaBytes + i < 4; i++) {
        ol._otaTotal |= ((uint32_t)(uint8_t)data[i]) << (8 * (ol._otaBytes + i));
      }
      if (ol._otaBytes + length >= 4) {
        ol._otaTotal += 8; // + len + crc32 fields
      }
    }
    ol._otaBytes += length;

    // Report every 5s
    if (millis() - ol._otaReportTime > 5000) {
      ol._otaReportTime = millis();
      ol.otaReport();
    }
  }

  /**
   * Display OTA download progress on monitor.
   */
  void otaReport() {
    uint32_t elapsed = (millis() - _otaStartTime) / 1000;
    String msg = String(LabelUpdateProgress) + String(_otaBytes);
    if (_otaTotal > 8) {
      msg += " / " + String(_otaTotal) + " bytes (" + String((uint32_t)((uint64_t)_otaBytes * 100 / _otaTotal)) + "%)";
    } else {
      msg += " bytes";
    }
    msg += " in " + String(elapsed) + "s";
    if (elapsed > 0) {
      msg += " (" + String(_otaBytes / 1024 / elapsed) + " KB/s)";
    }
    monitor->setMessage(msg, MonitorInfo);
  }

  /**
   * OTA http download: max connections for one download (first one and resumes).
   */
  static constexpr uint8_t OtaHttpAttempts = 30;

  /**
   * OTA http download: give up after this number of connections in a row without new data.
   */
  static constexpr uint8_t OtaHttpIdleAttempts = 5;

  /**
   * OTA http download: a connection without data for this time (ms) is closed and resumed.
   * Must stay well below the 60s stall reboot of the main loop.
   */
  static constexpr uint32_t OtaHttpStallTimeout = 15000;

  /**
   * Check if the whole OTA file is downloaded.
   *
   * Total size comes from the OTA file header (see otaDownloadChunk()).
   */
  bool otaComplete() {

    return _otaTotal > 8 && _otaBytes >= _otaTotal;
  }

  /**
   * Restart OTA download from the beginning (empty file, counters and fingerprint).
   */
  void otaRestartFile() {
    if (_otaFile) {
      fclose(_otaFile);
    }
    _otaFile = fopen("/fs/UPDATE.BIN.LZSS", "wb");
    _otaBytes = _otaTotal = 0;
    mbedtls_sha256_free(&_otaShaContext);
    mbedtls_sha256_init(&_otaShaContext);
    mbedtls_sha256_starts_ret(&_otaShaContext, 0);
  }

  /**
   * Parse an http URL "http://host[:port]/path".
   *
   * @return  True if the URL is a valid http URL
   */
  static bool otaParseHttpUrl(const String &url, String &host, uint16_t &port, String &path) {
    if (!url.startsWith("http://")) {

      return false;
    }
    String rest = url.substring(7);
    int slash = rest.indexOf('/');
    String hostPort = slash < 0 ? rest : rest.substring(0, slash);
    path = slash < 0 ? String("/") : rest.substring(slash);
    port = 80;
    int colon = hostPort.indexOf(':');
    if (colon >= 0) {
      port = (uint16_t)hostPort.substring(colon + 1).toInt();
      hostPort = hostPort.substring(0, colon);
    }
    host = hostPort;

    return host.length() > 0 && port > 0;
  }

  /**
   * Download OTA file over http, resuming an interrupted download.
   *
   * Some networks (proxy, firewall) cut or freeze long downloads of slow clients.
   * Instead of waiting forever on a blocking socket (then rebooting), the connection is read
   * without blocking: a connection without data for OtaHttpStallTimeout is closed, and the download
   * goes on from the last received byte with a "Range" request. A server that does not support
   * ranges sends the whole file again (status 200): the download restarts from the beginning.
   *
   * Must be called from OTA thread, with web server stopped, _otaFile opened and fingerprint started.
   *
   * @param   url  The firmware update URL (http only)
   *
   * @return  The number of bytes downloaded, 0 or negative on error
   */
  int otaHttpDownload(const String &url) {
    String host, path;
    uint16_t port = 80;
    if (!otaParseHttpUrl(url, host, port, path)) {

      return -1;
    }

    EthernetClient ethernetClient;
    WiFiClient wifiClient;
    Client *client = network->isEthernet() ? static_cast<Client*>(&ethernetClient) : static_cast<Client*>(&wifiClient);

    uint8_t idle = 0;
    for (uint8_t attempt = 0; attempt < OtaHttpAttempts && idle < OtaHttpIdleAttempts && !otaComplete(); attempt++) {
      if (attempt > 0) {
        monitor->setMessage(LabelUpdateResume + String(_otaBytes), MonitorWarning);
        // Let the network breathe before a new connection
        for (uint8_t i = 0; i < 20; i++) {
          otaFeedWatchdog();
          delay(100);
        }
      }

      // A new connection is an activity for the main loop stall detection
      _otaProgressTime = millis();
      otaFeedWatchdog();
      uint32_t before = _otaBytes;

      HttpClient http(*client, host.c_str(), port);
      http.setHttpResponseTimeout(OtaHttpStallTimeout);
      http.beginRequest();
      if (http.get(path) == HTTP_SUCCESS) {
        if (_otaBytes > 0) {
          http.sendHeader("Range", String("bytes=") + String(_otaBytes) + "-");
        }
        http.endRequest();

        int status = http.responseStatusCode();
        _otaProgressTime = millis();
        if (status == 200 && _otaBytes > 0) {
          // Server ignores range: whole file again
          monitor->setMessage(LabelUpdateRestart, MonitorWarning);
          otaRestartFile();
        }

        if ((status == 200 || status == 206) && _otaFile && http.skipResponseHeaders() == HTTP_SUCCESS) {
          uint8_t buffer[512];
          uint8_t chunked = http.isResponseChunked();
          uint32_t lastData = millis();
          while (!otaComplete() && !http.endOfBodyReached() && millis() - lastData < OtaHttpStallTimeout) {
            int length = 0;
            if (chunked) {
              // Chunked body must be read byte by byte (chunk sizes are removed by read())
              while (length < (int)sizeof(buffer) && http.available()) {
                int c = http.read();
                if (c < 0) {
                  break;
                }
                buffer[length++] = (uint8_t)c;
              }
            } else if (http.available() > 0) {
              length = http.read(buffer, sizeof(buffer));
            }

            if (length > 0) {
              otaDownloadChunk((const char *)buffer, (uint32_t)length);
              lastData = millis();
            } else if (!http.connected()) {
              // Connection closed by server or network
              break;
            } else {
              otaFeedWatchdog();
              delay(5);
            }
          }
        } else if (status == 416 && otaComplete()) {
          // Range after the end: file already complete
        } else if (status != 200 && status != 206) {
          monitor->setMessage(LabelUpdateHttpStatus + String(status), MonitorWarning);
        }
      }
      http.stop();

      idle = _otaBytes > before ? 0 : idle + 1;
    }

    return otaComplete() ? (int)_otaBytes : -2;
  }

  /**
   * Execute OTA updater process in a dedicated thread.
   * 
   * Download and uncompress large OTA file take lots of time.
   * So we use dedicated thread not to freeze main thread and loop.
   *
   * Since Arduino Mbed OS Opta Boards 4.6.0, WiFi.getNetwork() returns nullptr
   * on Opta boards without WiFi module (Lite, RS485). Arduino_Portenta_OTA::download()
   * uses WiFi socket by default, so download dereferenced a null interface,
   * the board hard faulted (no auto reboot) and the watchdog reset it 30s later.
   * We now pass the socket of the network really in use (Ethernet or WiFi).
   *
   * The OTA thread has its own large stack: HTTP(S) download (mbedTLS) and
   * decompress overflow the default 4KB rtos thread stack.
   * 
   * TODO: Manage fatal error on ota class because we can not do ota.begin() twice
   * see https://github.com/arduino-libraries/Arduino_Portenta_OTA/issues/55
   */
  void ota() {
    // Prevent start twice thread
    if (!_otaStarted) {
      _otaStarted = 1;

      // OTA download (TLS) and decompress need more than default 4KB stack
      static rtos::Thread otaThread(osPriorityNormal, 16 * 1024, nullptr, "ota");
      otaThread.start([]() {
        uint32_t otaLast = 0;
        uint32_t otaDelay = 3600000; // 1h
        OptaLinker &ol = getInstance(); // reference, not a copy of the singleton

        // Infinite loop
        while(1) {
          // Check every hour
          // Check 1 minute after boot, then every hour, or on request (MQTT, Modbus, serial)
          uint8_t otaTime = otaLast == 0 ? ol.state->getTime() > 60000 : ol.state->getTime() - otaLast > otaDelay;
          if (ol.version->getOtaState() < OtaOngoing && (ol.version->getOtaState() == OtaRequest || otaTime)) {
            otaLast = ol.state->getTime();
            String otaUrl = ol.config->getUpdateUrl();

            // Firmware version from version file next to firmware file (takes precedence over announced version)
            ol._otaSha256 = "";
            if (ol.network->isConnected() && otaUrl.length()) {
              MbedSocketClass *jsonSocket = ol.network->isEthernet() ? static_cast<MbedSocketClass*>(&Ethernet) : static_cast<MbedSocketClass*>(&WiFi);
              // Stop web server as download fails if web server is running!
              uint8_t webStarted = ol.web->isStarted();
              if (webStarted) {
                ol.web->stopServer();
              }
              uint32_t urlVersion = ol.otaVersionFromUrl(otaUrl, jsonSocket);
              if (webStarted) {
                ol.web->startServer();
              }
              if (urlVersion > 0) {
                ol.version->setOtaVersion(urlVersion);
              }
            } else {
              ol.version->setOtaFile(OtaFileOk);
            }

            if (!ol.network->isConnected() || !otaUrl.length() || !ol.version->getOtaVersion()) {
              // Requirements missing
              ol.version->setOtaState(OtaNone);
            } else if (ol.version->getOtaVersion() <= ol.version->toInt()) {
              // No new version
              ol.monitor->setMessage(LabelUpdateNone, MonitorSuccess);
              ol.version->setOtaState(OtaSkip);
            } else {
              // processing update
              ol.monitor->setMessage(LabelUpdateCheck, MonitorAction);
              ol.version->setOtaState(OtaOngoing);

              // Stop web server as OTA download fails if web server is running!
              ol.web->stopServer();

              // Prepare OTA
              Arduino_Portenta_OTA_QSPI aota(QSPI_FLASH_FATFS_MBR, 2);
              Arduino_Portenta_OTA::Error otaError = Arduino_Portenta_OTA::Error::None;

              // Use socket of the network in use (default OTA socket is WiFi, which is null on non WiFi Opta since core 4.6.0)
              MbedSocketClass *otaSocket = ol.network->isEthernet() ? static_cast<MbedSocketClass*>(&Ethernet) : static_cast<MbedSocketClass*>(&WiFi);

              // Feed watchdog while decompressing (download feeds it through otaDownloadChunk)
              aota.setFeedWatchdogFunc(otaFeedWatchdog);

              // Check board
              if (!aota.isOtaCapable()) {
                ol.monitor->setMessage(LabelUpdateUpgrade, MonitorWarning);
                ol.version->setOtaState(OtaFail);

              // Begin OTA
              } else if ((otaError = aota.begin()) != Arduino_Portenta_OTA::Error::None) {
                ol.monitor->setMessage(LabelUpdateBeginFail + String((int)otaError), MonitorWarning);
                ol.version->setOtaState(OtaFail);

              } else {
                // Check if we use ssl
                bool ssl = otaUrl.startsWith("https://");

                // Download
                ol.monitor->setMessage(LabelUpdateDownload + otaUrl, MonitorInfo);
                // Custom download (instead of aota.download()) to display progress
                ol._otaBytes = ol._otaTotal = 0;
                ol._otaStartTime = ol._otaReportTime = ol._otaProgressTime = millis();
                ol._otaFile = fopen("/fs/UPDATE.BIN.LZSS", "wb");
                int ota_download = 0;
                mbedtls_sha256_init(&ol._otaShaContext);
                mbedtls_sha256_starts_ret(&ol._otaShaContext, 0);
                if (!ol._otaFile) {
                  ota_download = -1;
                } else {
                  ol._otaDownloading = 1;
                  if (ssl) {
                    ota_download = otaSocket->download(otaUrl.c_str(), ssl, mbed::callback(otaDownloadChunk));
                  } else {
                    // http: resume interrupted downloads instead of rebooting
                    ota_download = ol.otaHttpDownload(otaUrl);
                  }
                  ol._otaDownloading = 0;
                  if (ol._otaFile) {
                    fclose(ol._otaFile);
                  }
                  ol._otaFile = nullptr;
                  ol.otaReport();
                }
                // Firmware fingerprint
                unsigned char otaHash[32];
                mbedtls_sha256_finish_ret(&ol._otaShaContext, otaHash);
                mbedtls_sha256_free(&ol._otaShaContext);
                char otaHashHex[65];
                for (uint8_t i = 0; i < 32; i++) {
                  sprintf(otaHashHex + (i * 2), "%02x", otaHash[i]);
                }
                otaHashHex[64] = '\0';

                if (ota_download <= 0) {
                  ol.monitor->setMessage(LabelUpdateDownloadFail + String(ota_download), MonitorWarning);
                  ol.version->setOtaState(OtaFail);

                } else if (ol._otaSha256.length() && !ol._otaSha256.equals(otaHashHex)) {
                  // Downloaded file is not the expected one: do not install it
                  ol.monitor->setMessage(LabelUpdateHashFail + String(otaHashHex), MonitorWarning);
                  ol.version->setOtaState(OtaFail);

                } else {
                  ol.monitor->setMessage(String(ol._otaSha256.length() ? LabelUpdateHashOk : LabelUpdateHashNone) + String(otaHashHex), MonitorInfo);

                  ol.monitor->setMessage(String(ota_download) + " bytes stored.", MonitorInfo);

                  // Uncompress
                  ol.monitor->setMessage(LabelUpdateUncompress, MonitorInfo);
                  int const ota_decompress = aota.decompress();
                  if (ota_decompress < 0) {
                    ol.monitor->setMessage(LabelUpdateUncompressFail + String(ota_decompress), MonitorWarning);
                    ol.version->setOtaState(OtaFail);
                  } else {
                    ol.monitor->setMessage(String(ota_decompress) + " bytes decompressed.", MonitorInfo);

                    // Prepare bootloader
                    ol.monitor->setMessage(LabelUpdateBootloader, MonitorInfo);
                    if ((otaError = aota.update()) != Arduino_Portenta_OTA::Error::None) {
                      ol.monitor->setMessage(LabelUpdateBootloaderFail + String((int)otaError), MonitorWarning);
                      ol.version->setOtaState(OtaFail);
                    } else {
                      ol.monitor->setMessage(LabelUpdateSuccess, MonitorStop);
                      ol.version->setOtaState(OtaSuccess);

                      // Reboot
                      aota.reset();
                    }
                  }
                }
              }
              ol.web->startServer();
            }
          }
          // No need to spin: check state every 100ms and let other threads run
          delay(100);
        }
      });
    }
  }

}; // class OptaLinker

} // namespace optalinker

#endif // #ifdef CORE_CM7

#endif // #ifndef OPTALINKER_H

TODO
====
* Add full MQTT OTA update (missing binary)

OptaLinker 1.4.8 - 2026.12.24
======================
* Web: colors of the pages around the blue of SPI Group (light and dark mode)
* Web: new Info page: device (uptime, cause of the last reset), network (IP, mask, gateway, DNS, MAC, WiFi signal), time and MQTT (server, connections, last error, messages sent)
* Web: new Log page: last messages of the device kept in memory (80 messages and 40 failures, warnings and successes), filter, download
* Web: counters of one input or output, or of all, reset from the I/O page without reboot (`POST /reset`); the checkbox of the configuration page is removed
* Web: configuration backup (configuration and names, without passwords) and restore in the configuration page
* Web: `GET /system` and `GET /events` JSON entry points
* Web: menu with icons, full page names on hover
* Serial monitor: cause of the last reset at start, MQTT connection error codes

OptaLinker 1.4.7 - 2026.12.21
======================
* IO: Opta board inputs are read every 2 ms by a dedicated thread with a high priority (25 ms in the library loop before): no more pulse missed when network, web or MQTT slow down the loop
* IO: inputs debounce setting `ioDebounce` (10 ms by default), web page, JSON, Modbus register 10183
* IO: names of inputs and outputs: new web page "Names", displayed on home page, saved without reboot, `name` in `GET /data` and `GET /io`, `POST /names`
* IO: expansions are no longer used by library loop and sketch loop at the same time
* MQTT: publish `pulse` and `partialPulse` also when the input is already low again
* Serial command `print loop` displays the longest reading and delay between readings of the board inputs

OptaLinker 1.4.6 - 2026.12.21
======================
* Web: new design of the pages, readable on phones, with dark mode; inputs and outputs displayed as the terminal strips of each module
* Web: home page shows host name, OTA state as text, and tells when the device does not answer
* Web: configuration page only displays the settings in use, warns if serial RS485 and Modbus RTU are both enabled, accepts a pasted IP address
* Web: configuration page keeps the typed values if saving fails, and waits for the end of the reboot
* Web: digest authentication (SHA-256) instead of basic: the password is no longer sent on the network. Scripts must use it too (`curl --digest`)
* Web: locked for 1 minute after 5 wrong passwords
* Web: requests sent by a page of another site are refused
* Web: warning on home page while the default login and password are used (`defaultLogin` in `GET /data`)
* Web: current login and password are no longer asked to save the configuration, but a confirmation is asked before the reboot
* Monitor: passwords are no longer displayed when they are changed
* Config: fix uninitialized loop counter when writing IP addresses to JSON

OptaLinker 1.4.5 - 2026.12.16
======================
* Network: host name `OPTA-<end of MAC address>` (for example OPTA-4F2A1C), sent to the DHCP server, shown on serial monitor and web `GET /data`
* OTA: resume an interrupted http download from the last received byte (HTTP Range request) instead of rebooting, up to 30 connections; a connection without data for 15s is closed and resumed

OptaLinker 1.4.4 - 2026.12.10
======================
* RS485: end of message character setting `rs485EndChar` (web page, JSON, Modbus register 10314), default 0 = `\n` or `\r` as before
* RS485: sender adds the end of message character when missing (receiver no longer waits 1 second for messages without end of line)
* RS485: receiver no longer waits 50 ms after each character, and stops 1 second after the last character instead of 1 second after the first one
* Modbus RTU: frame format setting `modbusFrame` (8E1 default, 8N1, 8O1, 8N2, 8E2, 8O2) for server and client, web page, JSON, register 10326
* Modbus client: read standard values of other devices: signed 16 bits, signed and unsigned 32 bits, 32 bits float, with word and byte order
* Modbus client: new example `OptaLinkerModbusMeters`, read several energy meters on the RS485 bus
* Modbus server: configuration password registers cleared as soon as they are checked, configuration locked 1 minute after 3 wrong passwords
* Modbus: fix buffer overflow when reading a string with a wrong length from registers
* Modbus TCP client: fix double unfreeze on WiFi read error
* Web: fix "Serial RS485 to MQTT" saved from the RS485 type buttons instead of its own buttons
* MQTT: fix changed io published twice (io update time equal to last publish time), OptaEquipments counted each cycle twice

OptaLinker 1.4.3 - 2026.12.07
======================
* MQTT presence: `device/status` topic, `online` on connection, `offline` published by the broker as last will
* Compile all examples on each push and pull request (GitHub Actions)
* Remove former `lzss.py` and `bin2ota.py` scripts of `extra/unix` and `extra/windows`, replaced by the OTA tool
* Update libraries ArduinoHttpClient 0.6.2 and MQTT 2.6.0
* Add weekly workflow checking newer versions of Arduino libraries and Opta core (pull request with build check of all examples)
* OTA tool Windows executables delivered in a zip (one folder, no self-extracting single file, bootloader built from source, version information) to avoid antivirus false positives
* OTA tool tells if newer versions of the Opta core or of the libraries are available than the ones OptaLinker is tested with
* OTA tool uses Arduino IDE 2 (arduino-cli, board cores and libraries) when it is installed, instead of downloading its own environment

OptaLinker 1.4.2 - 2026.12.04
======================
* Verify firmware SHA-256 fingerprint of the version file before installing an OTA update
* OTA tool writes the version file (version and fingerprint) next to the .ota file

OptaLinker 1.4.1 - 2026.12.04
======================
* Fix expansion output command switching wrong output (O1.1 switched O1.0)
* Fix solid state expansion (D16O8S) outputs never switched
* Fix out of bounds memory write when resetting ALL IO counters with expansions
* Fix MQTT client ID (wrong or garbage client ID for device ID > 0)
* Change Modbus outputs registers start address to 12740 to fix inputs/outputs registers overlap with expansions (BC)
* Fix Modbus discrete inputs and coils range for expansions (addressed by IO UID)
* Fix MQTT "output/get" publishing input values
* Fix MQTT commands reading outputs out of bounds
* Fix OTA version announced through Modbus lost by the configuration reboot
* Fix RS485 receive buffer overflow on messages longer than 39 chars
* Fix nested freeze mode exiting too early
* Fix outputs type (relay or solid state)
* Fix Wifi STA reconnection when Wifi connection is lost
* Fix Wifi password truncated to 31 chars
* Fix web server request parsing and basic auth with long user/password
* Fix web configuration form body read (use Content-Length) and restore config on invalid form
* Fix favicon
* Fix high/low timers accuracy: count real elapsed time instead of loop polls
* Fix MQTT output state change from MQTT not published
* Add MQTT publish QoS setter (setPublishQos), increase MQTT buffer to 512 bytes
* Use rtos::Mutex for thread lock, lock web server against OTA thread
* Forbid OptaLinker singleton copy (use OptaLinker &linker = OptaLinker::getInstance();)
* Maintain Ethernet DHCP lease
* Fix library.properties version, fix release workflow, update README and Modbus documentation
* Update OTA examples to 1.4.1
* Read firmware version in a version file next to the firmware file (firmware.json for firmware.ota), first check 1 minute after boot, to link a firmware URL to its version (test firmware on a second URL)
* Do not restart an OTA update in progress, nor retry a failed one, on MQTT version announcement
* Add OptaLinker OTA tool to compile a sketch and create its OTA file in one step (Windows executables attached to releases)

OptaLinker 1.4.0 - 2026.11.04
=============================
* Add button to web interface to reset ALL IO counters
* Add low level timers
* Fix OTA update with Arduino Mbed OS Opta Boards 4.6.0 (use network socket in use, feed watchdog, larger OTA thread stack)
* Add OTA download progress on monitor and reboot if OTA download stalls for 60s

OptaLinker 1.3.0 - 2026.07.05
=============================
* Change MQTT library from ArduinoMQTTClient to MQTT (at https://github.com/256dpi/arduino-mqtt )
* Update OTA exemples to 1.3.0

OptaLinker 1.2.3 - 2026.06.11
=============================
* Add OTA helpers
* Update OTA exemples to 1.2.3

OptaLinker 1.2.2 - 2026.06.10
=============================
* Require board manager Arduino Mbed OS Board 4.5.0 (not 4.6.0 that break OTA)
* Change unit of timers partial high and high from lilliseconds to seconds
* Fix io ID to UID in MQTT (take care of expansions)

OptaLinker 1.2.0 - 2026.06.01
=============================
* Add MQTT bidirectional watchdog
* Change OTA firmware topic (BC)
* Update OTA exemples to 1.2.0

OptaLinker 1.1.3 - 2026.05.27
=============================
* Add MQTT topic to update one io MQTT topic
* Change MQTT io update to only relevant values
* Change "reset" MQTT topic to use value for io (BC)
* Update OTA exemples to 1.1.3

OptaLinker 1.1.0 - 2026.02.25
=============================
* Add OTA update support

OptaLinker 1.0.0 - 2026.02.17
=============================
* First public release

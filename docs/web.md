# Web interface

[Back to documentation](README.md)

The device runs a web server on port 80, in Ethernet and WiFi modes (including WiFi access point mode).
All pages require HTTP digest authentication (SHA-256, see [Security](#security)) with the device user and password (default `admin` / `admin`).

Only one client is served at a time, and the web server is stopped during an OTA update download.

## Pages

The menu shows an icon for each page, its name appears on hover.

| Entry point | Description |
| --- | --- |
| `GET /` | I/O page: states, pulses and high time of each input and output, refreshed automatically, and reset of their counters |
| `GET /info` | Info page: device, network, time and MQTT state |
| `GET /log` | Log page: last messages of the device |
| `GET /names` | Names of inputs and outputs page, saved without reboot |
| `GET /device` | Configuration page, with backup and restore |
| `GET /favicon.ico` | Icon |

![I/O page](images/web-informations.png)

If the device does not answer (reboot, OTA update download), the page tells it, keeps the last values greyed out and tries again.

Under the modules, **Reset counters** resets the pulses and hours on (partial and total, as also sent by MQTT and Modbus)
of one input or output, or of all of them. A confirmation is asked, the device does not reboot.

### Info

![Info page](images/web-info.png)

* Device: board, device id, host name, number of expansions, firmware and OTA update state, time since start, cause of the last reset.
* Network: interface, state, WiFi network and signal, DHCP or static, IP, subnet mask, gateway, DNS, MAC address.
* Time: device time, date, time server. The date is right once the time is synchronized from the time server.
* MQTT: state, server, user, base topic, publish interval, number of connections and failures, last connection,
  last connection error, number of messages sent and last message.

The page is refreshed every 5 seconds.

### Log

![Log page](images/web-log.png)

The device keeps its last messages in memory (the messages of the serial monitor, without the heartbeat),
newest first: the last 80 messages, and the last 40 failures, warnings and successes so that frequent messages
do not push them out. They are lost when the device reboots.

* **Failures and warnings only** hides the other messages.
* **Refresh** reloads the log every 5 seconds.
* **Download** saves the log as a text file.

Sizes can be changed with `OPTALINKER_LOG_ALL`, `OPTALINKER_LOG_IMPORTANT` and `OPTALINKER_LOG_TEXT` (message length) in `define.h`.

### Configuration

![Configuration page](images/web-configuration.png)

Only the settings in use are displayed, for example the static IP is hidden in DHCP mode. Hidden settings keep their value.
A confirmation is asked before saving, because the reboot switches the outputs off.
If saving fails, the typed values stay in the form. After saving, the home page opens when the device has rebooted.

The configuration page shows the current configuration (without passwords). Leave a password field empty to keep the current password.
Saving the form stores the configuration and reboots the device.

**Backup**:

* **Download backup** saves a JSON file with the configuration and the names of inputs and outputs, without passwords.
* Choosing a backup file fills the form with its values (and keeps its names). Check them, mainly device id and IP addresses
  when the backup comes from another device, then save: the names are saved first, then the configuration, and the device reboots.
  The saved passwords are kept.

## JSON entry points

| Entry point | Description |
| --- | --- |
| `GET /config` | Configuration, passwords are empty |
| `GET /data` | Device information and all inputs and outputs |
| `GET /io` | All inputs and outputs |
| `POST /form` | Update configuration (JSON body), then reboot |
| `POST /names` | Update names of inputs and outputs (JSON body) |
| `GET /publish` | Publish device information and all inputs and outputs to MQTT |
| `GET /system` | Device, network, time and MQTT state (info page) |
| `GET /events` | Last messages of the device (log page) |
| `POST /reset` | Reset counters of inputs and outputs (JSON body), no reboot |

### GET /data

```json
{
  "deviceId": 0,
  "version": "1.4.1",
  "name": "Arduino OPTA Wifi -- AFX00002",
  "hostname": "OPTA-4F2A1C",
  "defaultLogin": 0,
  "mqttConnected": 1,
  "time": "10:12:00",
  "gmt": 1,
  "otaState": "2",
  "otaVersion": "10401",
  "expansion": { ... }
}
```

`expansion` is the same content as `GET /io`.

### GET /io

```json
{
  "e0": {
    "type": 0,
    "id": 0,
    "name": "Arduino OPTA Wifi -- AFX00002",
    "input": {
      "i0": { "exists": 1, "uid": 0, "id": 0, "type": 2, "state": 0, "voltage": 120, "update": 5025, "reset": 0,
              "pulse": 12, "partialPulse": 3, "high": 360, "partialHigh": 60, "low": 7200, "partialLow": 600 },
      "i1": { ... },
      "i15": { "exists": 0 }
    },
    "output": {
      "o0": { ... }
    }
  },
  "e1": { ... }
}
```

One `e<expansion>` entry per detected expansion, with 16 inputs `i0`~`i15` and 8 outputs `o0`~`o7`
(`"exists": 0` for those the expansion does not have). Fields are described in [Inputs and outputs](io.md#values).

A `name` field is added to inputs and outputs that have a name.

### GET /system

```json
{
  "deviceId": 3, "version": "1.4.8", "name": "Arduino OPTA Wifi -- AFX00002", "hostname": "OPTA-4F2A1C",
  "otaState": 2, "otaVersion": 10407, "uptime": 273600, "resetReason": "software reboot", "expansions": 1,
  "time": " 7:25:12", "epoch": 1798096712, "gmt": 1, "timeServer": "pool.ntp.org",
  "network": { "type": "WiFi", "connected": 1, "dhcp": 1, "ip": "192.168.1.50", "subnet": "255.255.255.0",
               "gateway": "192.168.1.1", "dns": "192.168.1.1", "mac": "A8:61:0A:1A:2B:3C", "ssid": "Workshop", "rssi": -61 },
  "mqtt": { "server": "192.168.1.10", "port": 1883, "user": "opta", "base": "opta/", "interval": 60,
            "connected": 1, "connections": 2, "failures": 1, "lastConnection": 1798093112, "lastError": -3,
            "publications": 1542, "lastPublication": 1798096692 }
}
```

* `uptime`: seconds since start. `resetReason`: power on, reset button or power, low voltage, software reboot, watchdog...
* `epoch`, `lastConnection`, `lastPublication`: device clock, in its local time (time offset included), `0` if never.
* `ssid` and `rssi` (dBm) only with WiFi. `lastError`: error of the MQTT library at the last failed connection.

### GET /events

```json
{
  "uptime": 273600000, "epoch": 1798096712,
  "log": [ { "n": 41, "u": 273540000, "e": 1798096652, "t": 4, "m": "Web authentication failed" } ]
}
```

Oldest message first. `n`: message number since start, `u`: milliseconds since start, `e`: device clock,
`t`: type (1 info, 2 success, 3 failure, 4 warning, 5 action, 6 lock, 7 stop...), `m`: message (96 characters at most).

### POST /reset

* Body: `{"io":"all"}` for all inputs and outputs, `{"io":"I1.3"}` for input 3 of expansion 1, `{"io":"O0.2"}` for output 2 of the main board.
* Resets partial and total pulses and times. Answer `200` `{"status":"success",...}`, or `400`. The device does not reboot.

### POST /names

* Body: names to change, for example `{"I0.0":"Press 1","O0.2":""}`. Other names do not change, an empty name removes it.
* A name is limited to 48 bytes (an accented letter is 2 bytes), body to 8192 bytes.
* Answer `200` `{"status":"success",...}`, or `400` if the body is not valid. The device does not reboot.

### POST /form

* Body: the configuration JSON, with **all** the keys returned by `GET /config` (see [Configuration](configuration.md#settings)).
  The request is refused if a key is missing.
* Empty `devicePassword`, `networkPassword` (with a SSID) or `mqttPassword` (with a user) keep the current password.
* `deviceUser` can not be empty.
* `Content-Length` header is required, body is limited to 4096 bytes.
* Answer `200` `{"status":"success",...}` then the device reboots,
  or `403` `{"status":"error",...}` and the stored configuration is kept.

Example with curl:

```
curl --digest -u admin:admin http://192.168.1.231/config > config.json
# edit config.json
curl --digest -u admin:admin -H "Content-Type: application/json" --data @config.json http://192.168.1.231/form
```

## Security

The device has no HTTPS. Login uses HTTP digest authentication (RFC 7616, SHA-256): the browser signs each request,
the password itself is not sent on the network.

* After 5 wrong passwords, all requests are refused for 1 minute (`429`). Wrong passwords are forgotten 1 minute after the last one.
* A signed `POST` can be used only once. Signatures expire after 10 minutes and on reboot, browsers sign again without asking the password.
* Requests sent by a page of another site are refused (`403`): `Origin` header must be the address of the device.
  Scripts do not send this header and are not concerned.
* The home page displays a warning while the default login and password are used.

Limits: contents are not encrypted. States, configuration, and **new passwords typed in the configuration page** (device, WiFi, MQTT)
can be read on the network. A weak password can be guessed from a recorded request.
Change the default password, with the device connected directly to the computer if possible, and keep the device on a trusted network.

HTTP clients must support digest authentication with SHA-256 (basic authentication is refused).

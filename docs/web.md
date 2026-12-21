# Web interface

[Back to documentation](README.md)

The device runs a web server on port 80, in Ethernet and WiFi modes (including WiFi access point mode).
All pages require HTTP digest authentication (SHA-256, see [Security](#security)) with the device user and password (default `admin` / `admin`).

Only one client is served at a time, and the web server is stopped during an OTA update download.

## Pages

| Entry point | Description |
| --- | --- |
| `GET /` | Inputs and outputs page: states, pulses and high time of each input and output, refreshed automatically |
| `GET /names` | Names of inputs and outputs page, saved without reboot |
| `GET /device` | Configuration page |
| `GET /favicon.ico` | Icon |

![Informations page](images/web-informations.png)

If the device does not answer (reboot, OTA update download), the page tells it, keeps the last values greyed out and tries again.

![Configuration page](images/web-configuration.png)

Only the settings in use are displayed, for example the static IP is hidden in DHCP mode. Hidden settings keep their value.
A confirmation is asked before saving, because the reboot switches the outputs off.
If saving fails, the typed values stay in the form. After saving, the home page opens when the device has rebooted.

The configuration page shows the current configuration (without passwords). Leave a password field empty to keep the current password.
Saving the form stores the configuration and reboots the device.
The "Reset all inputs and outputs counters" checkbox also resets all inputs and outputs counters (see [Inputs and outputs](io.md#reset)).

## JSON entry points

| Entry point | Description |
| --- | --- |
| `GET /config` | Configuration, passwords are empty |
| `GET /data` | Device information and all inputs and outputs |
| `GET /io` | All inputs and outputs |
| `POST /form` | Update configuration (JSON body), then reboot |
| `POST /names` | Update names of inputs and outputs (JSON body) |
| `GET /publish` | Publish device information and all inputs and outputs to MQTT |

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
  "otaFile": 0,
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

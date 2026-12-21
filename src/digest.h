/*
 * OptaLinker
 *
 * Author: Jean-Christian Paul Denis
 * Source: https://github.com/JcDenis/OptaLinker
 *
 * @see OptaLinker.h
 * @see README.md file
 */

#ifndef OPTALINKER_DIGEST_H
#define OPTALINKER_DIGEST_H

#include <mbedtls/entropy_poll.h>
#include <mbedtls/sha256.h>

namespace optalinker {

/**
 * Result of the check of an Authorization header.
 */
enum DigestResult {
  DigestNone = 0,  // no digest authorization in the request
  DigestValid,     // good login and password
  DigestStale,     // good login and password, but nonce is too old: browser signs again without asking the user
  DigestWrong,     // wrong login or password
  DigestLocked     // too many wrong passwords
};

/**
 * HTTP digest authentication (RFC 7616, SHA-256, qop=auth).
 *
 * The password is never sent on the network, each request is signed with a nonce given by the device.
 * Nonces are not stored: a nonce is the time of its creation, signed with a secret known only by the device.
 */
class OptaLinkerDigest {

private:

  /**
   * Life time of a nonce, in milliseconds.
   */
  static const uint32_t NonceLife = 600000;

  /**
   * Number of wrong passwords before lock.
   */
  static const uint8_t MaxFails = 5;

  /**
   * Lock duration, also the time to forget wrong passwords, in milliseconds.
   */
  static const uint32_t LockTime = 60000;

  /**
   * Secret used to sign nonces, changed on each boot.
   */
  uint8_t _secret[32];

  /**
   * Wrong passwords counter.
   */
  uint8_t _fails = 0;

  /**
   * Time of the last wrong password.
   */
  uint32_t _failLast = 0;

  /**
   * Compute SHA-256 of a string.
   *
   * @param   input   The string
   *
   * @return  The hash, lower case hexadecimal
   */
  String hash(const String &input) {
    uint8_t out[32];
    mbedtls_sha256_ret((const unsigned char *)input.c_str(), input.length(), out, 0);

    return toHex(out, sizeof(out));
  }

  String toHex(const uint8_t *data, size_t length) {
    static const char digits[] = "0123456789abcdef";
    String hex;
    hex.reserve(length * 2);
    for (size_t i = 0; i < length; i++) {
      hex += digits[data[i] >> 4];
      hex += digits[data[i] & 0x0F];
    }

    return hex;
  }

  /**
   * Compare strings in a time that does not depend on their contents.
   */
  bool isSame(const String &a, const String &b) {
    if (a.length() != b.length()) {
      return false;
    }
    uint8_t diff = 0;
    for (size_t i = 0; i < a.length(); i++) {
      diff |= a[i] ^ b[i];
    }

    return diff == 0;
  }

  /**
   * Build the nonce of a given time: 8 characters of time + 32 characters of signature.
   */
  String buildNonce(uint32_t time) {
    const uint8_t bytes[4] = { (uint8_t)(time >> 24), (uint8_t)(time >> 16), (uint8_t)(time >> 8), (uint8_t)time };
    String hexTime = toHex(bytes, 4);

    return hexTime + hash(toHex(_secret, sizeof(_secret)) + hexTime).substring(0, 32);
  }

  /**
   * Check if a nonce comes from this device and is not too old.
   */
  bool isNonce(const String &nonce) {
    if (nonce.length() != 40) {
      return false;
    }
    uint32_t time = strtoul(nonce.substring(0, 8).c_str(), nullptr, 16);

    return isSame(nonce, buildNonce(time)) && (uint32_t)millis() - time < NonceLife;
  }

  /**
   * Read a parameter of an Authorization header.
   *
   * @param   header  The parameters, on form: a="x", b=y
   * @param   name    The parameter name
   *
   * @return  The value without quotes, empty if not found
   */
  String getParameter(const String &header, const char *name) {
    size_t i = 0;
    while (i < header.length()) {
      while (i < header.length() && (header[i] == ' ' || header[i] == ',')) {
        i++;
      }
      String key;
      while (i < header.length() && header[i] != '=') {
        key += header[i++];
      }
      i++;  // =
      String value;
      if (i < header.length() && header[i] == '"') {
        i++;
        while (i < header.length() && header[i] != '"') {
          if (header[i] == '\\' && i + 1 < header.length()) {
            i++;
          }
          value += header[i++];
        }
        i++;  // closing quote
      } else {
        while (i < header.length() && header[i] != ',' && header[i] != ' ') {
          value += header[i++];
        }
      }
      if (key.equalsIgnoreCase(name)) {
        return value;
      }
    }

    return String("");
  }

public:

  /**
   * Realm, part of the signature and displayed by some browsers.
   */
  static constexpr const char *Realm = "OptaLinker";

  /**
   * Create the secret from hardware random generator.
   *
   * @return  1 on success, else 0
   */
  uint8_t setup() {
    size_t length = 0;
    memset(_secret, 0, sizeof(_secret));

    return mbedtls_hardware_poll(nullptr, _secret, sizeof(_secret), &length) == 0 && length == sizeof(_secret) ? 1 : 0;
  }

  /**
   * Cancel all nonces, a signed request seen on the network can not be sent again.
   */
  void renew() {
    uint8_t out[32];
    mbedtls_sha256_ret(_secret, sizeof(_secret), out, 0);
    memcpy(_secret, out, sizeof(_secret));
  }

  /**
   * Get WWW-Authenticate header value.
   *
   * @param   stale   The login and password were good, only the nonce must be changed
   */
  String getChallenge(bool stale) {

    return String("Digest realm=\"") + Realm + "\", qop=\"auth\", algorithm=SHA-256, nonce=\"" + buildNonce(millis()) + "\"" + (stale ? ", stale=true" : "");
  }

  /**
   * Check if there are too many wrong passwords.
   */
  bool isLocked() {
    if (_fails > 0 && (uint32_t)millis() - _failLast >= LockTime) {
      _fails = 0;
    }

    return _fails >= MaxFails;
  }

  /**
   * Check an Authorization header.
   *
   * @param   authorization   The header value
   * @param   method          The request method
   * @param   uri             The request URI
   * @param   user            The expected user
   * @param   password        The expected password
   */
  DigestResult check(const String &authorization, const String &method, const String &uri, const String &user, const String &password) {
    if (isLocked()) {
      return DigestLocked;
    }
    if (!authorization.substring(0, 7).equalsIgnoreCase("Digest ")) {
      return DigestNone;
    }

    String params = authorization.substring(7);
    String nonce = getParameter(params, "nonce");
    String expected = hash(
      hash(user + ":" + Realm + ":" + password) + ":" + nonce + ":" + getParameter(params, "nc") + ":"
      + getParameter(params, "cnonce") + ":auth:" + hash(method + ":" + uri)
    );
    String response = getParameter(params, "response");
    response.toLowerCase();

    if (!getParameter(params, "username").equals(user)
      || !getParameter(params, "uri").equals(uri)
      || !getParameter(params, "qop").equalsIgnoreCase("auth")
      || !isSame(response, expected)
    ) {
      // Not reset by a good password: an opened page must not help someone who tries passwords
      _fails++;
      _failLast = millis();

      return _fails >= MaxFails ? DigestLocked : DigestWrong;
    }

    return isNonce(nonce) ? DigestValid : DigestStale;
  }

}; // class OptaLinkerDigest

} // namespace optalinker

#endif // #ifndef OPTALINKER_DIGEST_H

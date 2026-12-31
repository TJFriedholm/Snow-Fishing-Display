#include "net.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <WiFi.h>

#include "config.h"
#include "parse.h"
#include "secrets.h"

namespace net {

void begin() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(kWifiName, kWifiPassword);
  configTzTime(kTimeZone, "pool.ntp.org", "time.nist.gov");
}

bool clockIsSet() { return time(nullptr) > 1700000000; }

const char* fetch(core::Report& report) {
  if (WiFi.status() != WL_CONNECTED) return "No Wi-Fi connection";
  if (!clockIsSet()) return "Waiting for the time";  // certificates need a real date

  // These two clean up after themselves when the function returns (the C++
  // equivalent of try-with-resources or `using`, with no keyword needed).
  NetworkClientSecure client;
  client.useBuiltinCACertBundle();
  HTTPClient http;
  http.setConnectTimeout(10000);
  http.setTimeout(10000);
  if (!http.begin(client, kDataUrl)) return "Bad data address";
  const int status = http.GET();
  if (status != HTTP_CODE_OK) {
    Serial.printf("GET failed: %d\n", status);
    return "Could not download data";
  }
  const String body = http.getString();
  const char* error = core::parseReport(body.c_str(), body.length(), report);
  if (error) Serial.printf("Bad report: %s\n", error);
  return error ? "Data was not readable" : nullptr;
}

}  // namespace net

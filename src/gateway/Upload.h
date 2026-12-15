#pragma once
// Step 1g: sends one tournament file to the site repo over HTTPS (GitHub
// Contents API: one PUT writes one file and makes one commit). The site's
// GitHub Action then rebuilds the index and GitHub Pages shows it.
//
// Secrets (WiFi name and password, GitHub token) live in the gateway's NVS
// (non-volatile storage, namespace "gw_net"), set over serial with ":wifi",
// ":token" and ":repo" (see main.cpp). They are never in the code or in
// platformio.ini. Use a fine-grained token for the site repo only, with
// "Contents: read and write" and nothing else.
//
// ESP-NOW and the router share the one radio, so while connected to the
// router the radio sits on the router's channel. Players and the gateway
// then briefly lose each other; the gateway sets the radio back to
// GW_CHANNEL afterwards. Only called while nodes train (between tournaments).
#include <Arduino.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_arduino_version.h>
#include <esp_wifi.h>
#include <time.h>

#include <TournamentReport.h>

#if ESP_ARDUINO_VERSION_MAJOR < 3
// Arduino-ESP32 2.x: the certificate bundle (the list of root certificates
// that browsers also trust) is built into the firmware; this is its start address.
extern const uint8_t x509_crt_bundle_start[] asm("_binary_x509_crt_bundle_start");
#endif

// Optional local file src/gateway/Secrets.h (not committed, see .gitignore) can
// hold the WiFi name, so it never has to be typed on serial:
//     #define GW_WIFI_SSID "Your Network Name"
//     #define GW_WIFI_PASS "the password"       (optional)
//     #define GW_GITHUB_TOKEN "github_pat_..."  (optional)
// Anything not defined there still comes from serial (":wifi" / ":token").
#if __has_include("Secrets.h")
#include "Secrets.h"
#endif

namespace upload {

struct Config {
    String ssid, pass, token;
    String repo = "kajjeb/tic-tac-toe-stadium";   // owner/name of the site repo
    String branch = "main";
    bool ready() const { return ssid.length() && token.length(); }
};

inline bool hasBuiltInSsid() {
#ifdef GW_WIFI_SSID
    return true;
#else
    return false;
#endif
}

inline Config load() {
    Preferences p;
    Config c;
    p.begin("gw_net", true);
    c.ssid = p.getString("ssid", "");
    c.pass = p.getString("pass", "");
    c.token = p.getString("token", "");
    c.repo = p.getString("repo", c.repo);
    c.branch = p.getString("branch", c.branch);
    p.end();
    // Built-in values (Secrets.h) win over saved ones.
#ifdef GW_WIFI_SSID
    c.ssid = GW_WIFI_SSID;   // the built-in name wins over a saved one
#endif
#ifdef GW_WIFI_PASS
    c.pass = GW_WIFI_PASS;
#endif
#ifdef GW_GITHUB_TOKEN
    c.token = GW_GITHUB_TOKEN;
#endif
    return c;
}

inline void save(const char* key, const String& value) {
    Preferences p;
    p.begin("gw_net", false);
    p.putString(key, value);
    p.end();
}

// Joins the router and gets the time from the internet (NTP). Returns UTC
// seconds since 1970, or 0 on failure.
// Why the router said no: the last "disconnected" reason code (esp_wifi reason
// numbers: 2 auth expired, 15 or 204 handshake timeout = wrong password,
// 201 name not found, 202 auth failed, 205 connection failed). 0 = none yet.
inline volatile uint8_t lastReason = 0;

inline int64_t connectAndSync(const Config& c) {
    static bool hooked = false;
    if (!hooked) {
        hooked = true;
        WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t info) { lastReason = info.wifi_sta_disconnected.reason; },
                     ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
    }
    lastReason = 0;
    WiFi.persistent(false);   // do not write the password to the flash
    WiFi.mode(WIFI_STA);
    WiFi.begin(c.ssid.c_str(), c.pass.c_str());
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) delay(100);
    if (WiFi.status() != WL_CONNECTED) {
        Serial.printf("[upload] WiFi join failed (status %d, router's reason code %u; 201 = name not found, 15 or 204 = wrong password, 202 = auth failed)\n",
                      (int)WiFi.status(), (unsigned)lastReason);
        // Say what the radio can see: the gateway's WiFi is 2.4 GHz only. A scan
        // cannot run while a join is in progress, so stop the join first.
        WiFi.disconnect(false, false);
        delay(500);
        int n = WiFi.scanNetworks(false, true);   // true = also hidden networks
        bool seen = false;
        for (int i = 0; i < n; i++) {
            bool same = WiFi.SSID(i) == c.ssid;
            seen = seen || same;
            if (same || i < 8) Serial.printf("[upload]   %s%s ch %d, %d dBm, %s\n", same ? "* " : "  ", WiFi.SSID(i).c_str(),
                                             (int)WiFi.channel(i), (int)WiFi.RSSI(i), WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "open" : "secured");
        }
        Serial.printf("[upload] %d networks seen; \"%s\" (%u characters) %s\n", n, c.ssid.c_str(), (unsigned)c.ssid.length(),
                      seen ? "is among them: check the password" : "is NOT among them: check the name (2.4 GHz only)");
        // Hidden characters or a different space would make a name look the same but not match: show the bytes.
        auto hex = [](const String& t) {
            String h;
            for (unsigned i = 0; i < t.length(); i++) { char b[4]; snprintf(b, sizeof b, "%02x ", (unsigned char)t[i]); h += b; }
            return h;
        };
        Serial.printf("[upload] saved name bytes: %s\n", hex(c.ssid).c_str());
        for (int i = 0; i < n; i++)
            if (WiFi.SSID(i).startsWith("Elkai") || WiFi.SSID(i).startsWith("ElKai"))
                Serial.printf("[upload] seen name bytes:  %s (ch %d)\n", hex(WiFi.SSID(i)).c_str(), (int)WiFi.channel(i));
        WiFi.scanDelete();
        return 0;
    }
    uint8_t ch = 0;
    wifi_second_chan_t second;
    esp_wifi_get_channel(&ch, &second);
    Serial.printf("[upload] WiFi up on channel %u, %d dBm\n", ch, (int)WiFi.RSSI());
    // What the router handed out, and whether names resolve: a restricted
    // (IoT) network often has no internet or blocks NTP or DNS.
    {
        IPAddress a, b;
        bool d1 = WiFi.hostByName("pool.ntp.org", a) == 1, d2 = WiFi.hostByName("api.github.com", b) == 1;
        Serial.printf("[upload] ip %s, router %s, dns %s; pool.ntp.org %s, api.github.com %s\n", WiFi.localIP().toString().c_str(),
                      WiFi.gatewayIP().toString().c_str(), WiFi.dnsIP().toString().c_str(), d1 ? a.toString().c_str() : "NOT FOUND",
                      d2 ? b.toString().c_str() : "NOT FOUND");
    }
    configTime(0, 0, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
    t0 = millis();
    while (time(nullptr) < 1700000000 && millis() - t0 < 20000) delay(100);
    int64_t now = time(nullptr);
    if (now < 1700000000) {
        Serial.println("[upload] no time from the internet (NTP)");
        return 0;
    }
    return now;
}

inline void disconnect() {
    WiFi.disconnect(false, false);   // leave the router, keep the radio on
}

// PUT one file. body = ready JSON for the API. Returns the HTTP status (201 created,
// 200 updated, 422 name already used) or a negative HTTPClient error.
inline int put(const Config& c, const char* path, const std::string& body, String& answer) {
    WiFiClientSecure client;
#if ESP_ARDUINO_VERSION_MAJOR < 3
    client.setCACertBundle(x509_crt_bundle_start);
#endif
    // Arduino-ESP32 3.x uses its built-in certificate bundle when no certificate is set.
    client.setTimeout(15);
    HTTPClient http;
    String url = "https://api.github.com/repos/" + c.repo + "/contents/" + path;
    if (!http.begin(client, url)) return -100;
    http.setConnectTimeout(15000);
    http.setTimeout(20000);
    http.addHeader("Authorization", "Bearer " + c.token);
    http.addHeader("Accept", "application/vnd.github+json");
    http.addHeader("X-GitHub-Api-Version", "2022-11-28");
    http.addHeader("User-Agent", "neuroevo-gateway");   // GitHub refuses requests without one
    http.addHeader("Content-Type", "application/json");
    int code = http.sendRequest("PUT", (uint8_t*)body.data(), body.size());
    answer = code > 0 ? http.getString() : HTTPClient::errorToString(code);
    if (code < 0) {
        // "Connection refused" covers DNS, TCP and TLS failures alike; say which one.
        char tls[100] = "";
        int tlsCode = client.lastError(tls, sizeof tls);
        IPAddress ip;
        bool dns = WiFi.hostByName("api.github.com", ip) == 1;
        Serial.printf("[upload] TLS error %d \"%s\"; DNS for api.github.com %s %s; free heap %u KB\n", tlsCode, tls,
                      dns ? "ok" : "FAILED", dns ? ip.toString().c_str() : "", (unsigned)(ESP.getFreeHeap() / 1024));
        WiFiClient plain;   // can we even reach port 443?
        Serial.printf("[upload] plain TCP to port 443: %s\n", dns && plain.connect(ip, 443, 5000) ? "connects" : "fails");
        plain.stop();
    }
    http.end();
    return code;
}

// Builds the API body: {"message", "branch", "content" (Base64)}.
inline void makeBody(const Config& c, const std::string& json, const char* message, std::string& body) {
    body = "{\"message\":\"";
    body += message;
    body += "\",\"branch\":\"";
    body += c.branch.c_str();
    body += "\",\"content\":\"";
    ttreport::base64((const uint8_t*)json.data(), json.size(), body);
    body += "\"}";
}

}  // namespace upload

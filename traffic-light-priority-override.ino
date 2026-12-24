/*
 * ============================================================
 *  AUTOMATIC TRAFFIC CONTROLLER + EMERGENCY TAKEOVER SYSTEM
 * ============================================================
 *  Hardware : ESP32 + WS2812 strip (12 LEDs)
 *  Library  : FastLED, WiFi, WebServer (all built-in / Arduino)
 *
 *  LED LAYOUT (1-indexed as wired, 0-indexed in code)
 *  ┌─────────────────────────────────────────────────────┐
 *  │  Side   │  Red    │  Yellow  │  Green               │
 *  │─────────│─────────│──────────│──────────────────────│
 *  │  Front  │  LED 1  │  LED 2   │  LED 3               │
 *  │  Right  │  LED 6  │  LED 5   │  LED 4               │
 *  │  Back   │  LED 7  │  LED 8   │  LED 9               │
 *  │  Left   │  LED 12 │  LED 11  │  LED 10              │
 *  └─────────────────────────────────────────────────────┘
 *
 *  NORMAL MODE  : Front → Right → Back → Left cycling (G→Y→R)
 *  EMERGENCY    : Connect to AP "TrafficControl" (192.168.4.1)
 *                 Select direction → others go Yellow then Red
 *                 Chosen direction goes Green
 *                 Disconnect / no ping for 10 s → resumes Normal
 * ============================================================
 */

#include <FastLED.h>
#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>

// ── Pin & LED config ─────────────────────────────────────────
#define DATA_PIN    23        // WS2812 data pin (change if needed)
#define NUM_LEDS    12
#define BRIGHTNESS  80       // 0-255

// ── Timing (milliseconds) ────────────────────────────────────
#define GREEN_DURATION        5000UL   // Green phase per direction
#define YELLOW_DURATION       2000UL   // Yellow phase per direction
#define EMERGENCY_YELLOW_MS   2500UL   // Warn-then-red transition time
#define EMERGENCY_TIMEOUT_MS 10000UL   // No-ping timeout → resume normal

// ── WiFi Access Point ────────────────────────────────────────
const char* AP_SSID     = "TrafficControl";
const char* AP_PASSWORD = "";                  // Open network – no password
const IPAddress AP_IP(192, 168, 4, 1);
const IPAddress AP_GW(192, 168, 4, 1);
const IPAddress AP_SUBNET(255, 255, 255, 0);

// ── LED indices [Front, Right, Back, Left] ───────────────────
//    Mapped from your wiring description (0-indexed)
const uint8_t LED_RED   [4] = {  0,  5,  6, 11 };
const uint8_t LED_YELLOW[4] = {  1,  4,  7, 10 };
const uint8_t LED_GREEN [4] = {  2,  3,  8,  9 };

// ── State machine ─────────────────────────────────────────────
enum State { NORMAL, EMERGENCY_TRANSITION, EMERGENCY_ACTIVE };
State state = NORMAL;

int  normalPhase       = 0;      // 0-7 (side 0-3, green/yellow per side)
unsigned long phaseAt  = 0;      // millis() of last phase change

int  emergencyDir      = -1;     // 0=Front 1=Right 2=Back 3=Left
int  transStep         = 0;      // 0=showing yellow, 1=done
unsigned long transAt  = 0;
unsigned long lastPing = 0;

CRGB leds[NUM_LEDS];
AsyncWebServer server(80);

// ════════════════════════════════════════════════════════════
//  LED HELPERS
// ════════════════════════════════════════════════════════════
void setRed(int side) {
    leds[LED_RED   [side]] = CRGB::Red;
    leds[LED_YELLOW[side]] = CRGB::Black;
    leds[LED_GREEN [side]] = CRGB::Black;
}
void setYellow(int side) {
    leds[LED_RED   [side]] = CRGB::Black;
    leds[LED_YELLOW[side]] = CRGB(255, 160, 0);   // warm amber
    leds[LED_GREEN [side]] = CRGB::Black;
}
void setGreen(int side) {
    leds[LED_RED   [side]] = CRGB::Black;
    leds[LED_YELLOW[side]] = CRGB::Black;
    leds[LED_GREEN [side]] = CRGB::Green;
}
void showAll() { FastLED.show(); }

// ════════════════════════════════════════════════════════════
//  NORMAL TRAFFIC CYCLE
//  Phase 0/1 = Front  Green/Yellow
//  Phase 2/3 = Right  Green/Yellow
//  Phase 4/5 = Back   Green/Yellow
//  Phase 6/7 = Left   Green/Yellow
//  All other sides = Red while one is active
// ════════════════════════════════════════════════════════════
void updateNormal() {
    unsigned long now = millis();
    int  activeSide   = normalPhase / 2;
    bool isGreen      = (normalPhase % 2 == 0);
    unsigned long dur = isGreen ? GREEN_DURATION : YELLOW_DURATION;

    if (now - phaseAt >= dur) {
        normalPhase = (normalPhase + 1) % 8;
        phaseAt     = now;
        activeSide  = normalPhase / 2;
        isGreen     = (normalPhase % 2 == 0);
    }

    for (int i = 0; i < 4; i++) {
        if (i == activeSide) {
            isGreen ? setGreen(i) : setYellow(i);
        } else {
            setRed(i);
        }
    }
    showAll();
}

// ════════════════════════════════════════════════════════════
//  EMERGENCY TRANSITION
//  Step 0: All non-emergency → Yellow  (holds EMERGENCY_YELLOW_MS)
//  Step 1: All non-emergency → Red, emergency dir → Green
// ════════════════════════════════════════════════════════════
void updateEmergencyTransition() {
    unsigned long now = millis();

    if (transStep == 0) {
        // Flash all non-emergency sides yellow, keep emergency red
        for (int i = 0; i < 4; i++) {
            (i == emergencyDir) ? setRed(i) : setYellow(i);
        }
        showAll();

        if (now - transAt >= EMERGENCY_YELLOW_MS) {
            transStep = 1;
            // Apply final state immediately
            for (int i = 0; i < 4; i++) {
                (i == emergencyDir) ? setGreen(i) : setRed(i);
            }
            showAll();
            state = EMERGENCY_ACTIVE;
        }
    }
}

// ════════════════════════════════════════════════════════════
//  PING WATCHDOG  – if no ping for 10s, resume normal
// ════════════════════════════════════════════════════════════
void checkPingTimeout() {
    if (lastPing > 0 && (millis() - lastPing) > EMERGENCY_TIMEOUT_MS) {
        Serial.println("[WATCHDOG] Emergency client lost – resuming normal");
        state        = NORMAL;
        emergencyDir = -1;
        lastPing     = 0;
        phaseAt      = millis();   // restart normal phase timer cleanly
    }
}

// ════════════════════════════════════════════════════════════
//  WEB UI  (embedded HTML served from ESP32)
// ════════════════════════════════════════════════════════════
#include "webpage.h"

// ════════════════════════════════════════════════════════════
//  HTTP HANDLERS  (async – no blocking, no handleClient needed)
// ════════════════════════════════════════════════════════════
void onRoot(AsyncWebServerRequest* req) {
    lastPing = millis();     // page-load counts as a ping
    req->send_P(200, "text/html", HTML_PAGE);
}

void onEmergency(AsyncWebServerRequest* req) {
    if (!req->hasParam("dir")) { req->send(400, "text/plain", "Missing dir"); return; }
    int dir = req->getParam("dir")->value().toInt();
    if (dir < 0 || dir > 3)   { req->send(400, "text/plain", "Invalid dir"); return; }

    emergencyDir = dir;
    state        = EMERGENCY_TRANSITION;
    transStep    = 0;
    transAt      = millis();
    lastPing     = millis();

    const char* names[] = { "Front", "Right", "Back", "Left" };
    String msg = "Emergency active – clearing " + String(names[dir]) + " direction";
    Serial.println("[EMERGENCY] " + msg);
    req->send(200, "text/plain", msg);
}

void onNormal(AsyncWebServerRequest* req) {
    state        = NORMAL;
    emergencyDir = -1;
    lastPing     = 0;
    phaseAt      = millis();
    Serial.println("[NORMAL] Resumed normal operation");
    req->send(200, "text/plain", "Normal traffic operation resumed");
}

void onPing(AsyncWebServerRequest* req) {
    lastPing = millis();
    req->send(200, "text/plain", "OK");
}

void onStatus(AsyncWebServerRequest* req) {
    String json = "{\"emergency\":" + String(state != NORMAL ? "true" : "false");
    json += ",\"dir\":" + String(emergencyDir) + "}";
    req->send(200, "application/json", json);
}

// ════════════════════════════════════════════════════════════
//  SETUP
// ════════════════════════════════════════════════════════════
void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println("\n\n=== Traffic Controller Boot ===");

    // FastLED init
    FastLED.addLeds<WS2812, DATA_PIN, GRB>(leds, NUM_LEDS);
    FastLED.setBrightness(BRIGHTNESS);
    FastLED.clear(true);

    // WiFi SoftAP with static IP
    WiFi.mode(WIFI_AP);
    WiFi.softAPConfig(AP_IP, AP_GW, AP_SUBNET);
    if (WiFi.softAP(AP_SSID)) {   // Open AP – no password
        Serial.print("AP IP: "); Serial.println(WiFi.softAPIP());
    } else {
        Serial.println("AP failed!");
    }

    // HTTP routes (async lambdas)
    server.on("/",          HTTP_GET, onRoot);
    server.on("/emergency", HTTP_GET, onEmergency);
    server.on("/normal",    HTTP_GET, onNormal);
    server.on("/ping",      HTTP_GET, onPing);
    server.on("/status",    HTTP_GET, onStatus);
    server.onNotFound([](AsyncWebServerRequest* req){
        req->send(404, "text/plain", "Not found");
    });
    server.begin();
    Serial.println("Async HTTP server started");

    // Start normal cycle
    phaseAt = millis();
}

// ════════════════════════════════════════════════════════════
//  LOOP
// ════════════════════════════════════════════════════════════
void loop() {
    // No handleClient() needed – ESPAsyncWebServer runs on its own task

    switch (state) {
        case NORMAL:
            updateNormal();
            break;

        case EMERGENCY_TRANSITION:
            updateEmergencyTransition();
            break;

        case EMERGENCY_ACTIVE:
            checkPingTimeout();
            // LEDs are already set; nothing to update each frame
            break;
    }
}

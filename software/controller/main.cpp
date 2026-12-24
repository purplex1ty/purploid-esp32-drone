#include <ArduinoJson.h>
#include <DNSServer.h>
#include <ESPAsyncWebServer.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>

#include "LittleFS.h"

#define DEBUG  // comment this out to disable debug output

#ifdef DEBUG
#define LOG(format, ...) Serial.printf(format, ##__VA_ARGS__)
#define LOGln(format, ...) Serial.printf(format "\n", ##__VA_ARGS__)
#define SERIAL_BEGIN(rate) Serial.begin(rate)
#else
#define LOG(format, ...)
#define LOGln(format, ...)
#define SERIAL_BEGIN(rate)
#endif

struct Vector3 {
  float x, y, z;  // roll, pitch, yaw or x, y, z

  void operator*=(float scalar);
  float& operator[](std::size_t i);
  const float& operator[](std::size_t i) const;
};

namespace controller {

  const float complementary_filter_alpha = 0.98;

  // pid tuning
  Vector3 pid_constants[] = {
      // p,    i,    d
      {1.5, 0.1, 0.01},  // roll
      {1.5, 0.1, 0.01},  // pitch
      {1.5, 0.1, 0.01},  // yaw
  };

  // input variables
  Vector3 target_orientation = {0.0, 0.0, 0.0};
  bool enabled = false;
  float throttle = 0.0;

  // drone movement
  Vector3 orientation = {0.0, 0.0, 0.0};
  float altitude = 0.0;

  const char* ap_ssid = "purploid-drone";
  const char* ap_pass = nullptr;

  const byte DNS_PORT = 53;
  static DNSServer dns_server;
  static AsyncWebServer server(80);
  static AsyncWebSocket ws("/");

  JsonDocument doc;
  volatile bool client_setup = false;

  esp_now_peer_info_t esp_now_drone;
  uint8_t esp_now_drone_address[] = {0x18, 0xFE, 0x34, 0xED, 0xAA, 0x80};

  void stop_program() {
    while (true)  // loop indefinitely
      yield();
  }

  void http_handle_main_domain(AsyncWebServerRequest* request) {
    String host = request->host();
    String path = request->url();

    if (path == "/" || path == "/index.html")
      request->send(LittleFS, "/index.html", "text/html");
    else if (path == "/control.html")
      request->send(LittleFS, "/control.html", "text/html");
    else if (path == "/monitor.html")
      request->send(LittleFS, "/monitor.html", "text/html");
    else if (path == "/settings.html")
      request->send(LittleFS, "/settings.html", "text/html");
    else if (path == "/style.css")
      request->send(LittleFS, "/style.css", "text/css");
    else if (path == "/script.js")
      request->send(LittleFS, "/script.js", "application/javascript");
    else if (path == "/assets/roboto.woff2")
      request->send(LittleFS, "/assets/roboto.woff2", "font/woff2");
    else if (path == "/assets/icons.woff2")
      request->send(LittleFS, "/assets/icons.woff2", "font/woff2");
    else if (path == "/setup.html") {
      request->send(LittleFS, "/setup.html", "text/html");
      if (request->hasParam("done"))
        client_setup = true;
    } else
      request->redirect("/");
  }

  void http_handle_captive_portal(AsyncWebServerRequest* request) {
    String host = request->host();

    if (host == "captive.apple.com") {
      // only send success (blue done instead of cancel button) after done is send so it will open the cp
      if (client_setup)
        request->send(200, "text/html", "<HTML><HEAD><TITLE>Success</TITLE></HEAD><BODY>Success</BODY></HTML>");
      else
        request->redirect("http://purploid.io/setup.html");
    } else if (host == "www.msftconnecttest.com")
      if (client_setup)
        request->send(200, "text/plain", "Microsoft Connect Test");
      else
        request->redirect("http://purploid.io/setup.html");
    else if (host == "steamconnecttest.com")
      request->redirect("http://purploid.io/setup.html");
    else if (host == "firefox-portal-detection.com")
      request->redirect("http://purploid.io/setup.html");
    else
      request->redirect("http://purploid.io");
  }

  void http_handle_request(AsyncWebServerRequest* request) {
    LOGln("Incoming request:\n\tMethod: %s, Host: %s, Path: %s", request->methodToString(), request->host().c_str(), request->url().c_str());

    if (request->host() == "purploid.io")
      http_handle_main_domain(request);
    else
      http_handle_captive_portal(request);
  }

  void ws_handle_message(AsyncWebSocketClient* client, unsigned char* data, size_t len) {
    LOGln("WS Incoming message: ");
    doc.clear();
    deserializeJson(doc, data);
#ifdef DEBUG
    serializeJsonPretty(doc, Serial);
    LOGln("");
#endif
    const String message_type = doc["msg"];
    LOGln("Message type: %s", message_type.c_str());
    if (message_type == "set_attitude_target" || message_type == "get_pid_constants" || message_type == "set_pid_constants")
      if (esp_now_send(esp_now_drone_address, data, len) != ESP_OK)
        LOGln("Error forwarding websocket message to drone via esp_now");
  }

  void ws_event(AsyncWebSocket* server, AsyncWebSocketClient* client, AwsEventType type, void* arg, unsigned char* data, size_t len) {
    switch (type) {
    case WS_EVT_CONNECT:
      LOGln("WS client #%u connected from %s\n", (unsigned int)client->id(), client->remoteIP().toString().c_str());
      ws.cleanupClients();
      if (ws.count() > 1) {
        Serial.printf("Rejecting client #%u - server busy\n", (unsigned int)client->id());
        client->close(1008, "Only one client allowed");
        return;
      }
      break;
    case WS_EVT_DISCONNECT:
      LOGln("WS client #%u disconnected\n", (unsigned int)client->id());
      break;
    case WS_EVT_DATA: {
      AwsFrameInfo* info = (AwsFrameInfo*)arg;
      if (info->final && info->index == 0 && info->len == len)
        ws_handle_message(client, data, len);
      break;
    }
    case WS_EVT_PONG:
    case WS_EVT_PING:
    case WS_EVT_ERROR:
      break;
    }
  }

  void init_server() {
    if (!WiFi.softAP(ap_ssid, ap_pass, 1, 0, 1)) {
      LOG("Error initializing WiFi access point");
      stop_program();
    }
    if (!dns_server.start(DNS_PORT, "*", WiFi.softAPIP())) {
      LOG("Error initializing DNS server");
      stop_program();
    }
    if (!LittleFS.begin()) {
      Serial.println("Error initializing LittleFS");
      stop_program();
    }

    WiFi.onEvent([](WiFiEvent_t event) { client_setup = false; }, ARDUINO_EVENT_WIFI_AP_STADISCONNECTED);
    ws.onEvent(ws_event);
    server.addHandler(&ws);
    server.onNotFound(http_handle_request);
    server.begin();
  }

  void esp_now_sent(uint8_t* mac_addr, uint8_t status) {
    if (status != ESP_NOW_SEND_SUCCESS)
      LOGln("esp_now last packet failed to deliver");
  }

  void esp_now_receive(const uint8_t* mac, const uint8_t* data, int len) {
    doc.clear();
    deserializeJson(doc, data);
    const String message_type = doc["msg"];
    if (message_type != "update_monitor") {
      LOGln("esp_now Incoming message: %u", len);
      LOGln("Message type: %s", message_type.c_str());
#ifdef DEBUG
      serializeJsonPretty(doc, Serial);
#endif
      LOGln("");
    }
    if (message_type == "update_monitor" || message_type == "send_pid_constants")
      ws.textAll(data, len);
  }

  void init_esp_now() {
    WiFi.mode(WIFI_STA);
    WiFi.STA.begin();
    // mac-address: CC:DB:A7:62:B1:EC
    // LOGln("mac-address: %s", WiFi.macAddress().c_str());

    if (esp_now_init() != ESP_OK) {
      LOG("Error initializing esp_now");
      stop_program();
    }
    esp_now_register_send_cb(esp_now_send_cb_t(esp_now_sent));
    memcpy(esp_now_drone.peer_addr, esp_now_drone_address, 6);
    esp_now_drone.channel = 0;
    esp_now_drone.encrypt = false;

    if (esp_now_add_peer(&esp_now_drone) != ESP_OK) {
      Serial.println("Error adding esp_now peer");
      stop_program();
    }
    esp_now_register_recv_cb(esp_now_recv_cb_t(esp_now_receive));
  }

  void init() {
    SERIAL_BEGIN(115200);
    LOG("\n\nInitializing server...         ");

    init_esp_now();
    init_server();

    LOGln("done.");
  }

  void update() {
    dns_server.processNextRequest();
    ws.cleanupClients();
  }
}

void setup() {
  SERIAL_BEGIN(115200);
  controller::init();
}

void loop() { controller::update(); }
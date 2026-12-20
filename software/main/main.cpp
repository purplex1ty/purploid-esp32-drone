#include <ArduinoJson.h>
#include <DNSServer.h>
#include <ESPAsyncWebServer.h>
#include <Preferences.h>
#include <WiFi.h>

#include "LittleFS.h"
#include "sensors.h"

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

namespace drone {
  Preferences prefs;

  const float complementary_filter_alpha = 0.98;

  // motor pins
  const uint8_t motor_pwm_pins[4] = {33, 25, 26, 27};
  const uint8_t motor_enable_pin = 32;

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
  const float input_change_rate = 5.0;

  // drone movement
  Vector3 orientation = {0.0, 0.0, 0.0};
  Vector3 pid_output = {0.0, 0.0, 0.0};
  float altitude = 0.0;
  float delta_time = 0.0;

  void reduce_gyro_error(Vector3* vec);
  void reduce_accelerometer_error(Vector3* vec);
  void save_pid_constants(bool read_write);

  namespace server {
    const char* ap_ssid = "purploid-drone";
    const char* ap_pass = nullptr;

    const byte DNS_PORT = 53;
    static DNSServer dns_server;
    static AsyncWebServer server(80);
    static AsyncWebSocket ws("/");

    JsonDocument doc;
    volatile bool client_setup = false;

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
      if (!request) {
        LOGln("handle_request failed with empty request pointer");
        return;
      }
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
#endif
      LOGln("");
      const String message_type = doc["msg"];
      LOGln("Message type: %s", message_type.c_str());
      if (message_type == "set_attitude_target") {
        throttle = doc["throttle"];
        target_orientation.x = doc["pitch"];
        target_orientation.y = doc["roll"];
        target_orientation.z = doc["yaw"];
        LOGln("Set control: throttle=%f, pitch=%f, roll=%f, yaw=%f", throttle, target_orientation.x, target_orientation.y, target_orientation.z);
      } else if (message_type == "set_pid_constants") {
        const char* terms[] = {"roll", "pitch", "yaw"};
        for (uint8_t i = 0; i < 3; i++) {
          JsonObject pid = doc[terms[i]].as<JsonObject>();
          if (pid.isNull())
            continue;
          if (pid["p"].is<float>() && abs((float)pid["p"]) <= 5)
            pid_constants[i].x = pid["p"];
          if (pid["i"].is<float>() && abs((float)pid["i"]) <= 5)
            pid_constants[i].y = pid["i"];
          if (pid["d"].is<float>() && abs((float)pid["d"]) <= 5)
            pid_constants[i].z = pid["d"];
        }
        LOGln("Set pid constants: roll: %f, %f, %f, pitch: %f, %f, %f, yaw: %f, %f, %f", pid_constants[0].x, pid_constants[0].y, pid_constants[0].z, pid_constants[1].x, pid_constants[1].y, pid_constants[1].z, pid_constants[2].x, pid_constants[2].y, pid_constants[2].z);

        if (doc["save_permanently"] == true) {
          LOGln("And saved them permanently");
          save_pid_constants(true);
        }
      } else if (message_type == "get_pid_constants") {
        doc.clear();
        doc["msg"] = "send_pid_constants";
        const char* terms[] = {"roll", "pitch", "yaw"};
        for (uint8_t i = 0; i < 3; i++) {
          JsonObject pid = doc[terms[i]].to<JsonObject>();
          pid["p"] = pid_constants[i].x;
          pid["i"] = pid_constants[i].y;
          pid["d"] = pid_constants[i].z;
        }
        char response[256];
        serializeJson(doc, response);
        LOGln("Sent pid_constants: %s", response);
        client->text(response);
      }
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

    void update_monitor() {
      doc.clear();
      doc["msg"] = "update_monitor";
      {  // bmp180
        JsonObject bmp180 = doc["bmp180"].to<JsonObject>();
        bmp180["pressure"] = bmp180::read_pressure();
        bmp180["altitude"] = bmp180::read_altitude();
        bmp180["temperature"] = bmp180::read_temperature();
      }
      {  // mpu6050
        JsonObject mpu6050 = doc["mpu6050"].to<JsonObject>();
        Vector3 gyro = mpu6050::read_gyro();
        Vector3 accelerometer = mpu6050::read_acceleration();
        gyro *= delta_time;
        reduce_gyro_error(&gyro);
        reduce_accelerometer_error(&accelerometer);
        JsonObject gyroscope_object = mpu6050["gyroscope"].to<JsonObject>();
        gyroscope_object["roll"] = gyro.x;
        gyroscope_object["pitch"] = gyro.y;
        gyroscope_object["yaw"] = gyro.z;
        JsonObject accelerometer_object = mpu6050["accelerometer"].to<JsonObject>();
        accelerometer_object["x"] = accelerometer.x;
        accelerometer_object["y"] = accelerometer.y;
        accelerometer_object["z"] = accelerometer.z;
        mpu6050["temperature"] = mpu6050::read_temperature();
      }
      {  // drone
        JsonObject drone = doc["drone"].to<JsonObject>();
        JsonObject orientation_object = drone["orientation"].to<JsonObject>();
        orientation_object["roll"] = orientation.x;
        orientation_object["pitch"] = orientation.y;
        orientation_object["yaw"] = orientation.z;
      }
      char response[512];
      serializeJson(doc, response);
      ws.textAll(response);
    }

    void init() {
      LOG("Initializing server...         ");
      if (!WiFi.softAP(ap_ssid, ap_pass, 1, 0, 1)) {  // WiFi Access Point on channel 1, don't hide the ssid and only allow one client at a time
        LOG("Error initializing WiFi access point");
        while (true)  // loop indefinitely
          ;
      }
      if (!dns_server.start(DNS_PORT, "*", WiFi.softAPIP())) {
        LOG("Error initializing DNS server");
        while (true)  // loop indefinitely
          ;
      }
      if (!LittleFS.begin(true)) {
        Serial.println("Error initializing LittleFS");
        while (true)  // loop indefinitely
          ;
      }
      WiFi.onEvent([](WiFiEvent_t event, WiFiEventInfo_t info) { client_setup = false; }, ARDUINO_EVENT_WIFI_AP_STADISCONNECTED);
      ws.onEvent(ws_event);
      server.addHandler(&ws);
      server.onNotFound(http_handle_request);
      server.begin();

      LOGln("done.");
    }

    void update() {
      static unsigned long monitor_timer = 0;
      dns_server.processNextRequest();
      ws.cleanupClients();
      if (millis() > monitor_timer && ws.count() > 0) {
        monitor_timer = millis() + 200;
        update_monitor();
      }
    }
  }

  void save_pid_constants(bool read_write) {
    prefs.begin("purploid-drone", false);
    if (read_write)  // write
      prefs.putBytes("pid_constants", pid_constants, sizeof(pid_constants));
    else if (prefs.getBytesLength("pid_constants") == sizeof(pid_constants))  // just read if already initialised
      prefs.getBytes("pid_constants", pid_constants, sizeof(pid_constants));
    prefs.end();
  }

  void init_motors() {
    LOG("Initializing motors...          ");
    pinMode(motor_enable_pin, OUTPUT);    // init enable pin as output
    digitalWrite(motor_enable_pin, LOW);  // disable motors at start
    for (uint8_t i = 0; i < 4; i++) {
      ledcAttachChannel(motor_pwm_pins[i], 5000, 8, i);  // attach pwm to the motor pins, 5kHz, 8-bit resolution
      ledcWrite(motor_pwm_pins[i], 0);                   // set pwm duty cycle to 0, so motors are off
    }
    LOGln("done.");
  }

  void init_sensors() {
    LOG("Initializing sensors...         ");
    Wire.begin(13, 14);  // SDA = GPIO 13, SCL = GPIO 14
    if (!bmp180::init() || !mpu6050::init()) {
      LOGln("BMP180 / MPU6050 initialization failed!");
      while (true)  // loop indefinitely
        ;
    }
    LOGln("done.");
    LOGln("Recalibrate sensors? [y / n]");
    while (!Serial.available());
    if (Serial.read() == 'y') {
      mpu6050::calibrate();
      LOGln("Calibration data:");
      LOGln("inline Vector3 gyro_offset = { %f, %f, %f };", mpu6050::gyro_offset.x, mpu6050::gyro_offset.y, mpu6050::gyro_offset.z);
      LOGln("inline Vector3 acc_offset = { %f, %f, %f };", mpu6050::acc_offset.x, mpu6050::acc_offset.y, mpu6050::acc_offset.z);
      LOGln("Please replace these at line 38/39 in software/lib/sensors/sensors.h with their old ones.");
    } else
      LOGln("Reusing calibration data.");
  }

  void init() {
    SERIAL_BEGIN(115200);
    LOGln("\n\nPurploid-ESP32Drone starting...\t");

    save_pid_constants(false);
    server::init();
    init_sensors();
    init_motors();

    LOGln("\n##############################################################\n");
  }

  void reduce_gyro_error(Vector3* vec) {
    vec->x = abs(vec->x) > 0.02 ? vec->x : 0.0;
    vec->y = abs(vec->y) > 0.04 ? vec->x : 0.0;
    vec->z = abs(vec->z) > 0.03 ? vec->z : 0.0;
  }

  void reduce_accelerometer_error(Vector3* vec) {
    vec->x = abs(vec->x) > 0.02 ? vec->x : 0.0;
    vec->y = abs(vec->y) > 0.02 ? vec->y : 0.0;
    vec->z = abs(vec->z - 1.0) > 0.02 ? vec->z : 1.0;
  }

  void update_inputs() {
    if (Serial.available()) {
      char c = Serial.read();
      switch (c) {
      case 'w':
        target_orientation.x += input_change_rate * delta_time;
        break;
      case 's':
        target_orientation.x -= input_change_rate * delta_time;
        break;
      case 'a':
        target_orientation.y += input_change_rate * delta_time;
        break;
      case 'd':
        target_orientation.y -= input_change_rate * delta_time;
        break;
      case 'q':
        target_orientation.z += input_change_rate * delta_time;
        break;
      case 'e':
        target_orientation.z -= input_change_rate * delta_time;
        break;
      case 'x':
        throttle += input_change_rate * delta_time;
        if (throttle > 100.0)
          throttle = 100.0;
        break;
      case 'y':
        throttle -= input_change_rate * delta_time;
        if (throttle < 0.0)
          throttle = 0.0;
        break;
      case ' ':
        enabled = !enabled;
        digitalWrite(motor_enable_pin, enabled);
        break;
      default:
        break;
      }
    }
  }

  void update_orientation() {
    Vector3 acc = mpu6050::read_acceleration();
    Vector3 gyro = mpu6050::read_gyro();

    gyro *= delta_time;
    reduce_gyro_error(&gyro);
    reduce_accelerometer_error(&acc);

    const float acc_roll = atan2(acc.y, acc.z) * 180.0 / PI;
    const float acc_pitch = atan2(acc.x, sqrt(acc.z * acc.z + acc.y * acc.y)) * -180.0 / PI;

    orientation.z += gyro.z;
    orientation.x = complementary_filter_alpha * (orientation.x + gyro.x) + (1.0 - complementary_filter_alpha) * acc_roll;
    orientation.y = complementary_filter_alpha * (orientation.y + gyro.y) + (1.0 - complementary_filter_alpha) * acc_pitch;
  }

  void pid_calculation() {
    float p, i, d, error;
    static Vector3 integral_accumulator = {0.0, 0.0, 0.0};
    static Vector3 derivative_last_error = {0.0, 0.0, 0.0};
    for (uint8_t idx = 0; idx < 3; idx++) {
      error = target_orientation[idx] - orientation[idx];
      p = pid_constants[idx][0] * error;
      integral_accumulator[idx] += error * delta_time;
      i = pid_constants[idx][1] * integral_accumulator[idx];
      d = pid_constants[idx][2] * (error - derivative_last_error[idx]) / delta_time;
      derivative_last_error[idx] = error;
      pid_output[idx] = p + i + d;
    }
  }

  void update_motors() {
    // 0=fl   1=fr   2=bl   3=br
    float motor_speeds[4];
    memset(motor_speeds, throttle, 4);

    // yaw rotation
    motor_speeds[0] += pid_output.z;
    motor_speeds[1] -= pid_output.z;
    motor_speeds[2] += pid_output.z;
    motor_speeds[3] -= pid_output.z;

    // roll rotation
    motor_speeds[0] += pid_output.x;
    motor_speeds[1] += pid_output.x;
    motor_speeds[2] -= pid_output.x;
    motor_speeds[3] -= pid_output.x;

    // pitch rotation
    motor_speeds[0] += pid_output.y;
    motor_speeds[1] += pid_output.y;
    motor_speeds[2] -= pid_output.y;
    motor_speeds[3] -= pid_output.y;

    for (uint8_t i = 0; i < 4; i++) ledcWrite(motor_pwm_pins[i], motor_speeds[i]);
  }

  void update() {
    static unsigned long last_time = 0.0;

    delta_time = (micros() - last_time) / 1000000.0;
    last_time = micros();

    mpu6050::update();
    server::update();

    update_inputs();
    update_orientation();
    pid_calculation();
    update_motors();

    // // test pid
    // static float cur, vel;
    // float p, i, d, error;
    // static float integral_accumulator;
    // static float derivative_last_error;

    // error = throttle - cur;
    // p = 1.5 * error;
    // integral_accumulator += error * delta_time;
    // i = 0.1 * integral_accumulator;
    // d = 0.01 * (error - derivative_last_error) / delta_time;
    // derivative_last_error = error;
    // float pid = p + i + d;
    // LOGln(">pid-output:%f", pid);
    // LOGln(">pid-target:%f", throttle);
    // LOGln(">pid-current:%f", cur);
    // vel += pid;
    // cur += vel;
  }
}

void setup() {
  SERIAL_BEGIN(115200);
  drone::init();
}

void loop() { drone::update(); }

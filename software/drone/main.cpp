#include <Arduino.h>
#include <ArduinoJson.h>
#include <ESP8266WiFi.h>
#include <Preferences.h>
#include <espnow.h>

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
  // motor pins
  const uint8_t motor_pwm_pins[4] = {D0, D5, D6, D7};
  const uint8_t motor_enable_pin = D8;
  const uint8_t i2c_sda = D2, i2c_scl = D1;

  // pid and sensor filter tuning
  const float complementary_filter_alpha = 0.98;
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

  // esp now handling
  JsonDocument doc;
  Preferences prefs;
  uint8_t esp_now_controller_address[] = {0xCC, 0xDB, 0xA7, 0x62, 0xB1, 0xEC};

  void reduce_gyro_error(Vector3* vec);
  void reduce_accelerometer_error(Vector3* vec);

  void stop_program() {
    while (true)  // loop indefinitely
      yield();
  }

  void save_pid_constants(bool read_write) {
    prefs.begin("purploid-drone", false);
    if (read_write)  // write
      prefs.putBytes("pid_constants", pid_constants, sizeof(pid_constants));
    else if (prefs.getBytesLength("pid_constants") == sizeof(pid_constants))  // just read if already initialised
      prefs.getBytes("pid_constants", pid_constants, sizeof(pid_constants));
    prefs.end();
  }

  void save_sensor_calibration_data(bool read_write) {
    prefs.begin("purploid-drone", false);
    if (read_write) {  // write
      prefs.putBytes("acc_offset", &mpu6050::acc_offset, sizeof(mpu6050::acc_offset));
      prefs.putBytes("gyro_offset", &mpu6050::gyro_offset, sizeof(mpu6050::gyro_offset));
      LOGln("Successfully wrote sensor_calibration_data to fs, acc_offset: x=%f, y=%f, z=%f, gyro_offset: roll=%f, pitch=%f, yaw=%f", mpu6050::acc_offset.x, mpu6050::acc_offset.y, mpu6050::acc_offset.z, mpu6050::gyro_offset.x, mpu6050::gyro_offset.y, mpu6050::gyro_offset.z);
    } else if (prefs.getBytesLength("pid_constants") == sizeof(pid_constants)) {  // just read if already initialised
      prefs.getBytes("acc_offset", &mpu6050::acc_offset, sizeof(mpu6050::acc_offset));
      prefs.getBytes("gyro_offset", &mpu6050::gyro_offset, sizeof(mpu6050::gyro_offset));
      LOGln("Successfully read sensor_calibration_data from fs, acc_offset: x=%f, y=%f, z=%f, gyro_offset: roll=%f, pitch=%f, yaw=%f", mpu6050::acc_offset.x, mpu6050::acc_offset.y, mpu6050::acc_offset.z, mpu6050::gyro_offset.x, mpu6050::gyro_offset.y, mpu6050::gyro_offset.z);
    }
    prefs.end();
  }

  void init_motors() {
    LOG("Initializing motors...          ");
    pinMode(motor_enable_pin, OUTPUT);    // init enable pin as output
    digitalWrite(motor_enable_pin, LOW);  // disable motors at start
    for (uint8_t i = 0; i < 4; i++) {
      pinMode(motor_pwm_pins[i], OUTPUT);
#if defined(ESP32)
      ledcAttachChannel(motor_pwm_pins[i], 5000, 8, i);  // attach pwm to the motor pins, 5kHz, 8-bit resolution
      ledcWrite(motor_pwm_pins[i], 0);                   // set pwm duty cycle to 0, so motors are off
#elif defined(ESP8266)
      analogWriteRange(255);              // 8-bit resolution
      analogWriteFreq(5000);              // 5kHz
      analogWrite(motor_pwm_pins[i], 0);  // set pwm duty cycle to 0, so motors are off
#endif
    }
    LOGln("done.");
  }

  void init_sensors() {
    LOG("Initializing sensors...         ");
    Wire.begin(i2c_sda, i2c_scl);
    if (!bmp180::init() || !mpu6050::init()) {
      LOGln("BMP180 / MPU6050 initialization failed!");
      stop_program();
    }
    LOGln("done.");
  }

  void esp_now_sent(uint8_t* mac_addr, uint8_t status) {
    if (status != 0)
      LOGln("esp_now last packet failed to deliver");
  }

  void esp_now_receive(uint8_t* mac, uint8_t* data, uint8_t len) {
    LOGln("esp_now Incoming message: %u", len);
    doc.clear();
    deserializeJson(doc, data, len);
#ifdef DEBUG
    serializeJsonPretty(doc, Serial);
#endif
    LOGln("");
    const char* message_type = doc["msg"] | "";
    LOGln("Message type: %s", message_type);
    if (strcmp(message_type, "set_attitude_target") == 0) {
      throttle = doc["t"];
      target_orientation.x = doc["p"];
      target_orientation.y = doc["r"];
      target_orientation.z = doc["y"];
      LOGln("Set control: throttle=%f, pitch=%f, roll=%f, yaw=%f", throttle, target_orientation.x, target_orientation.y, target_orientation.z);
    } else if (strcmp(message_type, "set_pid_constants") == 0) {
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
    } else if (strcmp(message_type, "get_pid_constants") == 0) {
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
      size_t len = serializeJson(doc, response);
      LOGln("Sent pid_constants: %s", response);
      if (esp_now_send(esp_now_controller_address, (unsigned char*)&response, len) != 0)
        LOGln("Error forwarding pid_constants to controller");
    } else if (strcmp(message_type, "calibrate_sensors") == 0)
      mpu6050::calibrating = true;
  }

  void init_esp_now() {
    WiFi.mode(WIFI_STA);
    // mac-address: 18:FE:34:ED:AA:80
    // LOGln("mac-address: %s", WiFi.macAddress().c_str());
    if (esp_now_init() != 0) {
      LOG("Error initializing esp_now");
      stop_program();
    }

    esp_now_set_self_role(ESP_NOW_ROLE_COMBO);
    esp_now_register_send_cb(esp_now_sent);
    esp_now_add_peer(esp_now_controller_address, ESP_NOW_ROLE_COMBO, 1, NULL, 0);
    esp_now_register_recv_cb(esp_now_receive);
  }

  void init() {
    SERIAL_BEGIN(115200);
    LOGln("\n\nPurploid-ESP32Drone starting...\t");

    save_pid_constants(false);
    save_sensor_calibration_data(false);
    init_esp_now();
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
    memset(motor_speeds, throttle, sizeof(motor_speeds));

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

    for (uint8_t i = 0; i < 4; i++) {
#if defined(ESP32)
      ledcWrite(motor_pwm_pins[i], motor_speeds[i]);
#elif defined(ESP8266)
      analogWrite(motor_pwm_pins[i], motor_speeds[i]);
#endif
    }
  }

  void update_monitor() {
    static unsigned long last_time;
    if (millis() < last_time)
      return;
    last_time = millis() + 1000;
    doc.clear();
    doc["msg"] = "update_monitor";
    {  // bmp180
      JsonObject bmp180 = doc["bmp180"].to<JsonObject>();
      bmp180["p"] = bmp180::read_pressure();
      bmp180["a"] = bmp180::read_altitude();
      bmp180["t"] = bmp180::read_temperature();
    }
    {  // mpu6050
      JsonObject mpu6050 = doc["mpu6050"].to<JsonObject>();
      Vector3 gyro = mpu6050::read_gyro();
      Vector3 accelerometer = mpu6050::read_acceleration();
      gyro *= delta_time;
      reduce_gyro_error(&gyro);
      reduce_accelerometer_error(&accelerometer);
      JsonObject gyroscope_object = mpu6050["g"].to<JsonObject>();
      gyroscope_object["r"] = gyro.x;
      gyroscope_object["p"] = gyro.y;
      gyroscope_object["y"] = gyro.z;
      JsonObject accelerometer_object = mpu6050["a"].to<JsonObject>();
      accelerometer_object["x"] = accelerometer.x;
      accelerometer_object["y"] = accelerometer.y;
      accelerometer_object["z"] = accelerometer.z;
      mpu6050["t"] = mpu6050::read_temperature();
    }
    {  // drone
      JsonObject drone = doc["drone"].to<JsonObject>();
      JsonObject orientation_object = drone["o"].to<JsonObject>();
      orientation_object["r"] = orientation.x;
      orientation_object["p"] = orientation.y;
      orientation_object["y"] = orientation.z;
    }
    char response[512];
    size_t len = serializeJson(doc, response);
    if (esp_now_send(esp_now_controller_address, (unsigned char*)&response, len) != 0)
      LOGln("Error forwarding update_monitor message to controller via esp_now");
  }

  void update() {
    static unsigned long last_time = 0.0;

    delta_time = (micros() - last_time) / 1000000.0;
    last_time = micros();

    if (mpu6050::calibrating) {
      mpu6050::calibrate();
      if (!mpu6050::calibrating) {
        LOGln("Calibrated sensors, data:");
        LOGln("gyro_offset = { %f, %f, %f };", mpu6050::gyro_offset.x, mpu6050::gyro_offset.y, mpu6050::gyro_offset.z);
        LOGln("acc_offset = { %f, %f, %f };", mpu6050::acc_offset.x, mpu6050::acc_offset.y, mpu6050::acc_offset.z);
        save_sensor_calibration_data(true);
      }
      return;
    }

    mpu6050::update();

    update_monitor();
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

void setup() { drone::init(); }

void loop() { drone::update(); }
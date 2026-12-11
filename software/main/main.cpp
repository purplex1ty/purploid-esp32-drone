// Original sensor code:
// "C:\Users\docsc\OneDrive\Niko\Elektronik\Arduino\Sensoren\BMP180_MPU6050_own\BMP180_MPU6050_own.ino"

#include <Arduino.h>
#include <Wire.h>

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

#pragma region definitions

struct Vector3 {
  float x, y, z;  // roll, pitch, yaw or x, y, z

  void operator*=(float scalar) {
    x *= scalar;
    y *= scalar;
    z *= scalar;
  }
  float& operator[](std::size_t i) {
    assert(i < 3);
    switch (i) {
    case 0:
      return x;
    case 1:
      return y;
    default:
      return z;
    }
  }
  const float& operator[](std::size_t i) const { return const_cast<Vector3&>(*this)[i]; }
};

// =====================================================================
// BMP180 — pressure / temperature / altitude
// =====================================================================
namespace bmp180 {

  constexpr uint8_t ADDR = 0x77;

  // Calibration coefficients (read once from EEPROM at init)
  int16_t AC1, AC2, AC3, B1, B2, MB, MC, MD;
  uint16_t AC4, AC5, AC6;

  // Oversampling setting: 0..3 (higher = more accurate, slower)
  constexpr uint8_t OSS = 1;

  // ---- low level helpers ----
  bool write8(uint8_t reg, uint8_t val) {
    Wire.beginTransmission(ADDR);
    Wire.write(reg);
    Wire.write(val);
    return Wire.endTransmission() == 0;
  }

  int16_t read16(uint8_t reg) {
    Wire.beginTransmission(ADDR);
    Wire.write(reg);
    Wire.endTransmission(false);
    Wire.requestFrom(ADDR, (uint8_t)2);
    return (int16_t)((Wire.read() << 8) | Wire.read());
  }

  bool init() {
    // Check chip presence first
    Wire.beginTransmission(ADDR);
    if (Wire.endTransmission() != 0)
      return false;

    // Read the 11 calibration words at 0xAA..0xBF
    AC1 = read16(0xAA);
    AC2 = read16(0xAC);
    AC3 = read16(0xAE);
    AC4 = (uint16_t)read16(0xB0);
    AC5 = (uint16_t)read16(0xB2);
    AC6 = (uint16_t)read16(0xB4);
    B1 = read16(0xB6);
    B2 = read16(0xB8);
    MB = read16(0xBA);
    MC = read16(0xBC);
    MD = read16(0xBE);

    // Sanity check: none of these should be 0 or 0xFFFF on a real chip
    if (AC1 == 0 || AC1 == -1)
      return false;

    return true;
  }

  int32_t read_raw_temperature() {
    write8(0xF4, 0x2E);
    delay(5);  // datasheet: 4.5ms conversion time
    return read16(0xF6);
  }

  int32_t read_raw_pressure() {
    write8(0xF4, 0x34 + (OSS << 6));
    constexpr uint8_t conv_delay_ms[4] = {5, 8, 14, 26};  // conversion time per OSS setting
    delay(conv_delay_ms[OSS]);
    Wire.beginTransmission(ADDR);
    Wire.write(0xF6);
    Wire.endTransmission(false);
    Wire.requestFrom(ADDR, (uint8_t)3);
    return ((int32_t)Wire.read() << 16 | (int32_t)Wire.read() << 8 | Wire.read()) >> (8 - OSS);
  }

  // Returns B5 (needed by both temperature and pressure compensation)
  int32_t compute_b5(int32_t ut) {
    int32_t x1 = ((ut - (int32_t)AC6) * (int32_t)AC5) >> 15;
    return x1 + (((int32_t)MC << 11) / (x1 + MD));
  }

  // True temperature in °C (e.g. 23.4)
  float read_temperature() { return ((compute_b5(read_raw_temperature()) + 8) >> 4) / 10.0f; }

  // Pressure in Pa
  int32_t read_pressure_pa() {
    int32_t b6 = compute_b5(read_raw_temperature()) - 4000;
    int32_t b3 = ((((int32_t)AC1 * 4 + (((((int32_t)B2 * ((b6 * b6) >> 12)) >> 11) + (((int32_t)AC2 * b6) >> 11)))) << OSS) + 2) >> 2;
    uint32_t b4 = (uint32_t)AC4 * (uint32_t)(((((((int32_t)AC3 * b6) >> 13) + (((int32_t)B1 * ((b6 * b6) >> 12)) >> 16)) + 2) >> 2) + 32768) >> 15;
    uint32_t b7 = ((uint32_t)read_raw_pressure() - b3) * (50000 >> OSS);

    int32_t p = (b7 < 0x80000000UL) ? (b7 * 2) / b4 : (b7 / b4) * 2;
    return p + (((((p >> 8) * (p >> 8) * 3038) >> 16) + ((-7357 * p) >> 16) + 3791) >> 4);
  }

  // Pressure in hPa (millibar) — the unit most people expect for weather/altitude
  float read_pressure() { return read_pressure_pa() / 100.0f; }

  // Altitude in meters, assuming sea-level pressure of 1013.25 hPa.
  // For better accuracy, pass the actual local sea-level pressure.
  float read_altitude(float sea_level_hpa = 1013.25f) {
    float p = read_pressure();
    return 44330.0f * (1.0f - pow(p / sea_level_hpa, 0.1903f));
  }
}  // namespace bmp180

// =====================================================================
// MPU6050 — accelerometer / gyroscope / temperature
// =====================================================================
namespace mpu6050 {

  constexpr uint8_t ADDR = 0x68;  // 0x69 if AD0 pin is pulled high

  constexpr uint8_t REG_PWR_MGMT_1 = 0x6B;
  constexpr uint8_t REG_WHO_AM_I = 0x75;
  constexpr uint8_t REG_ACCEL_CONFIG = 0x1C;
  constexpr uint8_t REG_GYRO_CONFIG = 0x1B;
  constexpr uint8_t REG_ACCEL_XOUT_H = 0x3B;

  // Raw readings, refreshed by update() and cached here
  int16_t raw_acc[3] = {0, 0, 0};
  int16_t raw_gyro[3] = {0, 0, 0};
  int16_t raw_temp = 0;

  // Sensitivity scale factors for default full-scale ranges:
  // accel: +/-2g  -> 16384 LSB/g
  // gyro:  +/-250 deg/s -> 131 LSB/(deg/s)
  constexpr float ACC_SCALE = 16384.0f;
  constexpr float GYRO_SCALE = 131.0f;

  bool write8(uint8_t reg, uint8_t val) {
    Wire.beginTransmission(ADDR);
    Wire.write(reg);
    Wire.write(val);
    return Wire.endTransmission() == 0;
  }

  bool init() {
    Wire.beginTransmission(ADDR);
    if (Wire.endTransmission() != 0)
      return false;

    // Wake the sensor up (it starts in sleep mode) and select internal
    // 8MHz oscillator as clock source
    if (!write8(REG_PWR_MGMT_1, 0x00))
      return false;
    delay(100);  // let it stabilize after waking

    // Default full-scale ranges (+/-2g, +/-250 deg/s) — 0x00 on both
    write8(REG_ACCEL_CONFIG, 0x00);
    write8(REG_GYRO_CONFIG, 0x00);

    return true;
  }

  // Reads all 14 bytes (accel, temp, gyro) in one burst — cheaper and more
  // consistent than 7 separate reads
  bool update() {
    Wire.beginTransmission(ADDR);
    Wire.write(REG_ACCEL_XOUT_H);
    if (Wire.endTransmission(false) != 0)
      return false;
    if (Wire.requestFrom(ADDR, (uint8_t)14) != 14)
      return false;

    raw_acc[0] = (Wire.read() << 8) | Wire.read();
    raw_acc[1] = (Wire.read() << 8) | Wire.read();
    raw_acc[2] = (Wire.read() << 8) | Wire.read();
    raw_temp = (Wire.read() << 8) | Wire.read();
    raw_gyro[0] = (Wire.read() << 8) | Wire.read();
    raw_gyro[1] = (Wire.read() << 8) | Wire.read();
    raw_gyro[2] = (Wire.read() << 8) | Wire.read();
    return true;
  }

  // Bias offsets found by calibrate(), subtracted from every reading.
  // gyro_offset: raw average when stationary (should be ~0 deg/s on all axes)
  // acc_offset: raw average error on X/Y (should read 0g) — Z is handled
  // separately since it should read +1g, not 0, when the
  Vector3 gyro_offset = {44.559803, -22.201679, -13.333679};
  Vector3 acc_offset = {-0.027416, 0.005779, 0.160095};

  // Call once in setup(), after init(), with the board stationary and level.
  // Averages `samples` readings to find each axis's resting bias.
  void calibrate(uint16_t samples = 500) {
    long sum_acc[3] = {0, 0, 0};
    long sum_gyro[3] = {0, 0, 0};

    for (uint16_t i = 0; i < samples; i++) {
      update();
      for (uint8_t a = 0; a < 3; a++) {
        sum_acc[a] += raw_acc[a];
        sum_gyro[a] += raw_gyro[a];
      }
      delay(3);
    }

    gyro_offset = {(float)sum_gyro[0] / samples / GYRO_SCALE, (float)sum_gyro[1] / samples / GYRO_SCALE, (float)sum_gyro[2] / samples / GYRO_SCALE};

    // X and Y should read 0g level; Z should read +1g, so subtract 1g
    // from the Z average before storing its offset.
    acc_offset = {(float)sum_acc[0] / samples / ACC_SCALE, (float)sum_acc[1] / samples / ACC_SCALE, (float)sum_acc[2] / samples / ACC_SCALE - 1.0f};
  }

  float read_temperature() { return raw_temp / 340.0f + 36.53f; }

  // In g's, bias-corrected
  Vector3 read_acceleration() { return {raw_acc[0] / ACC_SCALE - acc_offset.x, raw_acc[1] / ACC_SCALE - acc_offset.y, raw_acc[2] / ACC_SCALE - acc_offset.z}; }

  // In deg/s, bias-corrected
  Vector3 read_gyro() { return {raw_gyro[0] / GYRO_SCALE - gyro_offset.x, raw_gyro[1] / GYRO_SCALE - gyro_offset.y, raw_gyro[2] / GYRO_SCALE - gyro_offset.z}; }
}  // namespace mpu6050

namespace drone {

  const float complementary_filter_alpha = 0.98;

  const uint8_t motor_pwm_pins[4] = {33, 25, 26, 27};
  const uint8_t motor_enable_pin = 32;

  const Vector3 pid_constants[] = {
      // p,    i,    d
      {1.0, 0.0, 0.0},  // roll
      {1.0, 0.0, 0.0},  // pitch
      {1.0, 0.0, 0.0},  // yaw
  };
  const float input_change_rate = 5.0;

  Vector3 target_orientation = {0.0, 0.0, 0.0};
  Vector3 orientation = {0.0, 0.0, 0.0};
  Vector3 pid_output = {0.0, 0.0, 0.0};
  float altitude = 0.0;
  float delta_time = 0.0;

  void init_motors() {
    LOG("Initializing motors...          ");
    pinMode(motor_enable_pin, OUTPUT);    // init enable pin as output
    digitalWrite(motor_enable_pin, LOW);  // disable motors at start
    for (uint8_t i = 0; i < 4; i++) {
      ledcAttachChannel(motor_pwm_pins[i], 5000, 8,
                        i);  // attach pwm to the motor pins, 5kHz, 8-bit resolution
      ledcWrite(motor_pwm_pins[i],
                0);  // set pwm duty cycle to 0, so motors are off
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
      LOGln("\tVector3 gyro_offset = { %f, %f, %f };", mpu6050::gyro_offset.x, mpu6050::gyro_offset.y, mpu6050::gyro_offset.z);
      LOGln("\tVector3 acc_offset = { %f, %f, %f };", mpu6050::acc_offset.x, mpu6050::acc_offset.y, mpu6050::acc_offset.z);
      LOGln("Please replace these at line 190/191 with their old ones.");
    } else
      LOGln("Reusing calibration data.");
  }

  void init() {
    SERIAL_BEGIN(115200);
    LOGln("\n\nPurploid-ESP32Drone starting...\t");
    init_sensors();
    init_motors();
    LOGln("\n##############################################################\n");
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
      default:
        break;
      }
    }
  }

  void update_orientation() {
    Vector3 acc = mpu6050::read_acceleration();
    Vector3 gyro = mpu6050::read_gyro();

    gyro *= delta_time;

    const float acc_roll = atan2(acc.y, acc.z) * 180.0 / PI;
    const float acc_pitch = atan2(acc.x, sqrt(acc.z * acc.z + acc.y * acc.y)) * -180.0 / PI;

    orientation.z += abs(gyro.z) > 0.02 ? gyro.z : 0.0;
    orientation.x = complementary_filter_alpha * (orientation.x + (abs(gyro.x) > 0.02 ? gyro.x : 0.0)) + (1.0 - complementary_filter_alpha) * acc_roll;
    orientation.y = complementary_filter_alpha * (orientation.y + (abs(gyro.y) > 0.04 ? gyro.y : 0.0)) + (1.0 - complementary_filter_alpha) * acc_pitch;
  }

  void pid_calculation() {
    float p, i, d, error;
    static Vector3 integral_accumulator = {0.0, 0.0, 0.0};
    static Vector3 derivative_last_error = {0.0, 0.0, 0.0};
    for (uint8_t idx = 0; idx < 3; idx++) {
      error = (target_orientation[idx] - orientation[idx]) * delta_time;
      p = pid_constants[idx][0] * error;
      integral_accumulator[idx] += error;
      i = pid_constants[idx][1] * integral_accumulator[i];
      d = pid_constants[idx][2] * (derivative_last_error[i] - error);
      pid_output[i] = p + i + d;
    }
  }

  void update_motors() {
    float motor_speeds[4] = {0.0, 0.0, 0.0, 0.0};
  }

  void update() {
    static unsigned long log_time = 0.0;
    static unsigned long last_time = millis();

    delta_time = (millis() - last_time) / 1000.0;
    last_time = millis();

    mpu6050::update();
    altitude = bmp180::read_altitude();

    update_inputs();
    update_orientation();
    pid_calculation();
    update_motors();

    if (millis() > log_time) {
      LOGln();
      LOGln("orientation:          roll = %f, pitch = %f, yaw = %f", orientation.x, orientation.y, orientation.z);
      LOGln("target orientation:   roll = %f, pitch = %f, yaw = %f", target_orientation.x, target_orientation.y, target_orientation.z);

      log_time = millis() + 1000;
    }
  }
}  // namespace drone

#pragma endregion definitions

// =====================================================================
void setup() {
  SERIAL_BEGIN(115200);
  drone::init();
}

void loop() { drone::update(); }

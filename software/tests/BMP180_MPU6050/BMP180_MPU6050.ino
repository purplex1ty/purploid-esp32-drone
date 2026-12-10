// Original code: "C:\Users\docsc\OneDrive\Niko\Elektronik\Arduino\Sensoren\BMP180_MPU6050_own\BMP180_MPU6050_own.ino"

#include <Wire.h>

// Simple 3-axis vector, used for both acceleration and rotational velocity
struct Vector3 {
  float x, y, z;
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
    if (Wire.endTransmission() != 0) return false;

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
    if (AC1 == 0 || AC1 == -1) return false;

    return true;
  }

  int32_t read_raw_temperature() {
    write8(0xF4, 0x2E);
    delay(5);  // datasheet: 4.5ms conversion time
    return read16(0xF6);
  }

  int32_t read_raw_pressure() {
    write8(0xF4, 0x34 + (OSS << 6));
    constexpr uint8_t conv_delay_ms[4] = { 5, 8, 14, 26 };  // conversion time per OSS setting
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
  float read_temperature() {
    return ((compute_b5(read_raw_temperature()) + 8) >> 4) / 10.0f;
  }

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
  float read_pressure() {
    return read_pressure_pa() / 100.0f;
  }

  // Altitude in meters, assuming sea-level pressure of 1013.25 hPa.
  // For better accuracy, pass the actual local sea-level pressure.
  float read_altitude(float sea_level_hpa = 1013.25f) {
    float p = read_pressure();
    return 44330.0f * (1.0f - pow(p / sea_level_hpa, 0.1903f));
  }
}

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
  int16_t raw_acc[3] = { 0, 0, 0 };
  int16_t raw_gyro[3] = { 0, 0, 0 };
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
    if (Wire.endTransmission() != 0) return false;

    // Wake the sensor up (it starts in sleep mode) and select internal
    // 8MHz oscillator as clock source
    if (!write8(REG_PWR_MGMT_1, 0x00)) return false;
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
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(ADDR, (uint8_t)14) != 14) return false;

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
  // separately since it should read +1g, not 0, when the board is level.
  Vector3 gyro_offset = { 0, 0, 0 };
  Vector3 acc_offset = { 0, 0, 0 };

  // Call once in setup(), after init(), with the board stationary and level.
  // Averages `samples` readings to find each axis's resting bias.
  void calibrate(uint16_t samples = 500) {
    long sum_acc[3] = { 0, 0, 0 };
    long sum_gyro[3] = { 0, 0, 0 };

    for (uint16_t i = 0; i < samples; i++) {
      update();
      for (uint8_t a = 0; a < 3; a++) {
        sum_acc[a] += raw_acc[a];
        sum_gyro[a] += raw_gyro[a];
      }
      delay(3);
    }

    gyro_offset = { (float)sum_gyro[0] / samples / GYRO_SCALE,
                    (float)sum_gyro[1] / samples / GYRO_SCALE,
                    (float)sum_gyro[2] / samples / GYRO_SCALE };

    // X and Y should read 0g level; Z should read +1g, so subtract 1g
    // from the Z average before storing its offset.
    acc_offset = { (float)sum_acc[0] / samples / ACC_SCALE,
                   (float)sum_acc[1] / samples / ACC_SCALE,
                   (float)sum_acc[2] / samples / ACC_SCALE - 1.0f };
  }

  float read_temperature() {
    return raw_temp / 340.0f + 36.53f;
  }

  // In g's, bias-corrected
  Vector3 read_acceleration() {
    return { raw_acc[0] / ACC_SCALE - acc_offset.x,
             raw_acc[1] / ACC_SCALE - acc_offset.y,
             raw_acc[2] / ACC_SCALE - acc_offset.z };
  }

  // In deg/s, bias-corrected
  Vector3 read_gyro() {
    return { raw_gyro[0] / GYRO_SCALE - gyro_offset.x,
             raw_gyro[1] / GYRO_SCALE - gyro_offset.y,
             raw_gyro[2] / GYRO_SCALE - gyro_offset.z };
  }
}

// =====================================================================
void setup() {
  Serial.begin(115200);
  Wire.begin(13, 14);  // for esp32: 21 and 22, for d1mini its 4 and 5 (D2/D1)

  if (!bmp180::init() || !mpu6050::init()) {
    Serial.println("BMP180 / MPU6050 initialization failed!");
    while (true)
      ;
  }
  Serial.println("Calibrating MPU6050 — keep it still and level...");
  mpu6050::calibrate();
  Serial.println("Calibration done");
}

void loop() {
  mpu6050::update();  // refresh cached MPU6050 readings once per loop

  Serial.println("Pressure: " + String(bmp180::read_pressure()) + " hPa");
  Serial.println("Altitude: " + String(bmp180::read_altitude()) + " m");
  Serial.println("BMP180 Temperature: " + String(bmp180::read_temperature()) + " C");

  Vector3 acc = mpu6050::read_acceleration();
  Vector3 gyro = mpu6050::read_gyro();
  Serial.println("Acceleration (g): " + String(acc.x) + ", " + String(acc.y) + ", " + String(acc.z));
  Serial.println("Rotational Velocity (deg/s): " + String(gyro.x) + ", " + String(gyro.y) + ", " + String(gyro.z));
  Serial.println("MPU6050 Temperature: " + String(mpu6050::read_temperature()) + " C");

  Serial.println();
  delay(5000);
}

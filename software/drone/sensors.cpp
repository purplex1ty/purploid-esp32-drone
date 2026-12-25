#include "sensors.h"

#pragma region Vector3

void Vector3::operator*=(float scalar) {
  x *= scalar;
  y *= scalar;
  z *= scalar;
}
float& Vector3::operator[](std::size_t i) {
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
const float& Vector3::operator[](std::size_t i) const { return const_cast<Vector3&>(*this)[i]; }

#pragma endregion Vector3

// =====================================================================
// BMP180 — pressure / temperature / altitude
// =====================================================================
#pragma region bmp180

bool bmp180::write8(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(ADDR);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

int16_t bmp180::read16(uint8_t reg) {
  Wire.beginTransmission(ADDR);
  Wire.write(reg);
  Wire.endTransmission(false);
  Wire.requestFrom(ADDR, (uint8_t)2);
  return (int16_t)((Wire.read() << 8) | Wire.read());
}

bool bmp180::init() {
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
  B1b = read16(0xB6);
  B2 = read16(0xB8);
  MB = read16(0xBA);
  MC = read16(0xBC);
  MD = read16(0xBE);

  // Sanity check: none of these should be 0 or 0xFFFF on a real chip
  if (AC1 == 0 || AC1 == -1)
    return false;

  return true;
}

int32_t bmp180::read_raw_temperature() {
  write8(0xF4, 0x2E);
  delay(5);  // datasheet: 4.5ms conversion time
  return read16(0xF6);
}

int32_t bmp180::read_raw_pressure() {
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
int32_t bmp180::compute_b5(int32_t ut) {
  int32_t x1 = ((ut - (int32_t)AC6) * (int32_t)AC5) >> 15;
  return x1 + (((int32_t)MC << 11) / (x1 + MD));
}

// True temperature in °C (e.g. 23.4)
float bmp180::read_temperature() { return ((compute_b5(read_raw_temperature()) + 8) >> 4) / 10.0f; }

// Pressure in Pa
int32_t bmp180::read_pressure_pa() {
  int32_t b6 = compute_b5(read_raw_temperature()) - 4000;
  int32_t b3 = ((((int32_t)AC1 * 4 + (((((int32_t)B2 * ((b6 * b6) >> 12)) >> 11) + (((int32_t)AC2 * b6) >> 11)))) << OSS) + 2) >> 2;
  uint32_t b4 = (uint32_t)AC4 * (uint32_t)(((((((int32_t)AC3 * b6) >> 13) + (((int32_t)B1b * ((b6 * b6) >> 12)) >> 16)) + 2) >> 2) + 32768) >> 15;
  uint32_t b7 = ((uint32_t)read_raw_pressure() - b3) * (50000 >> OSS);

  int32_t p = (b7 < 0x80000000UL) ? (b7 * 2) / b4 : (b7 / b4) * 2;
  return p + (((((p >> 8) * (p >> 8) * 3038) >> 16) + ((-7357 * p) >> 16) + 3791) >> 4);
}

float bmp180::read_pressure() { return read_pressure_pa() / 100.0f; }

float bmp180::read_altitude(float sea_level_hpa) {
  float p = read_pressure();
  return 44330.0f * (1.0f - pow(p / sea_level_hpa, 0.1903f));
}
#pragma endregion bmp180

// =====================================================================
// MPU6050 — accelerometer / gyroscope / temperature
// =====================================================================
#pragma region mpu6050

bool mpu6050::write8(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(ADDR);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

bool mpu6050::init() {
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
bool mpu6050::update() {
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

void mpu6050::calibrate() {
  static uint16_t samples;
  static unsigned long last_measurement;
  static long sum_acc[3] = {0, 0, 0};
  static long sum_gyro[3] = {0, 0, 0};

  calibrating = true;
  if (micros() - last_measurement < 3000)
    return;
  last_measurement = micros();

  update();
  for (uint8_t a = 0; a < 3; a++) {
    sum_acc[a] += raw_acc[a];
    sum_gyro[a] += raw_gyro[a];
  }

  if (++samples >= 500) {
    gyro_offset = {(float)sum_gyro[0] / samples / GYRO_SCALE, (float)sum_gyro[1] / samples / GYRO_SCALE, (float)sum_gyro[2] / samples / GYRO_SCALE};
    acc_offset = {(float)sum_acc[0] / samples / ACC_SCALE, (float)sum_acc[1] / samples / ACC_SCALE, (float)sum_acc[2] / samples / ACC_SCALE - 1.0f};

    for (uint8_t a = 0; a < 3; a++) sum_acc[a] = sum_gyro[a] = 0;
    calibrating = false;
    samples = 0;
    last_measurement = 0;
  }
}

float mpu6050::read_temperature() { return raw_temp / 340.0f + 36.53f; }

// In g's, bias-corrected
Vector3 mpu6050::read_acceleration() { return {raw_acc[0] / ACC_SCALE - acc_offset.x, raw_acc[1] / ACC_SCALE - acc_offset.y, raw_acc[2] / ACC_SCALE - acc_offset.z}; }

// In deg/s, bias-corrected
Vector3 mpu6050::read_gyro() { return {raw_gyro[0] / GYRO_SCALE - gyro_offset.x, raw_gyro[1] / GYRO_SCALE - gyro_offset.y, raw_gyro[2] / GYRO_SCALE - gyro_offset.z}; }

#pragma endregion mpu6050
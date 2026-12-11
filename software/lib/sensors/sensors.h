#ifndef SENSORS_H
#define SENSORS_H
#include <Arduino.h>
#include <Wire.h>

struct Vector3 {
  float x, y, z;  // roll, pitch, yaw or x, y, z

  void operator*=(float scalar);
  float& operator[](std::size_t i);
  const float& operator[](std::size_t i) const;
};

// =====================================================================
// BMP180 — pressure / temperature / altitude
// =====================================================================
namespace bmp180 {
  constexpr uint8_t ADDR = 0x77;
  inline int16_t AC1, AC2, AC3, B1, B2, MB, MC, MD;
  inline uint16_t AC4, AC5, AC6;
  constexpr uint8_t OSS = 1;

  // ---- low level helpers ----
  bool write8(uint8_t reg, uint8_t val);
  int16_t read16(uint8_t reg);
  bool init();
  int32_t read_raw_temperature();
  int32_t read_raw_pressure();
  int32_t compute_b5(int32_t ut);
  float read_temperature();
  int32_t read_pressure_pa();
  float read_pressure();
  float read_altitude(float sea_level_hpa = 1013.25f);
}  // namespace bmp180

// =====================================================================
// MPU6050 — accelerometer / gyroscope / temperature
// =====================================================================
namespace mpu6050 {
  inline Vector3 gyro_offset = {44.770550, -22.960077, -13.468091};
  inline Vector3 acc_offset = {0.044096, 0.012885, 0.154952};

  constexpr uint8_t ADDR = 0x68;
  constexpr uint8_t REG_PWR_MGMT_1 = 0x6B;
  constexpr uint8_t REG_WHO_AM_I = 0x75;
  constexpr uint8_t REG_ACCEL_CONFIG = 0x1C;
  constexpr uint8_t REG_GYRO_CONFIG = 0x1B;
  constexpr uint8_t REG_ACCEL_XOUT_H = 0x3B;

  inline int16_t raw_acc[3] = {0, 0, 0};
  inline int16_t raw_gyro[3] = {0, 0, 0};
  inline int16_t raw_temp = 0;

  constexpr float ACC_SCALE = 16384.0f;
  constexpr float GYRO_SCALE = 131.0f;

  bool write8(uint8_t reg, uint8_t val);
  bool init();
  bool update();
  void calibrate(uint16_t samples = 500);
  float read_temperature();
  Vector3 read_acceleration();
  Vector3 read_gyro();
}  // namespace mpu6050
#endif  // #ifndef SENSORS_H
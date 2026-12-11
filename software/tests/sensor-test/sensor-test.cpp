#include "sensors.h"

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
  mpu6050::update();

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

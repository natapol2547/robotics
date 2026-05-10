#include <IMU.h>

cIMU IMU;

// Global variables for timing and offsets
uint32_t tTime[3]; 
uint32_t imu_time = 0; // Stores the duration of the IMU update in microseconds
// Array to store the "zero" position
float rpy_offset[3] = {0.0, 0.0, 0.0};

void init_imu() {
  IMU.begin();
}

void reset_imu() {
  rpy_offset[0] = IMU.rpy[0]; // Roll offset
  rpy_offset[1] = IMU.rpy[1]; // Pitch offset
  rpy_offset[2] = IMU.rpy[2]; // Yaw offset
  Serial.println("IMU Reset to 0, 0, 0");
}

// New function to update data and measure performance
void update_imu() {
  tTime[2] = micros();
  
  // If update is successful (> 0), calculate how many microseconds it took
  if (IMU.update() > 0) {
    imu_time = micros() - tTime[2];
  }
}

// Function to get the current zeroed Yaw
float get_yaw() { return IMU.rpy[2] - rpy_offset[2]; }
float get_roll()  { return IMU.rpy[0] - rpy_offset[0]; }
float get_pitch() { return IMU.rpy[1] - rpy_offset[1]; }

void print_imu() {
  // Use tTime[1] for the 50ms print interval
  if ((millis() - tTime[1]) >= 50) {
    tTime[1] = millis();

    Serial.print("Yaw: ");
    Serial.print(get_yaw());
    Serial.print(" | Update Time (us): ");
    Serial.println(imu_time);
  }
}
#include <Dynamixel2Arduino.h>
#include <PID_v2.h>  // Make sure to install this library

// Pin/Serial port definitions for OpenCR board
#define DXL_SERIAL Serial3
#define DEBUG_SERIAL Serial
const int DXL_DIR_PIN = 84;

#define RAD_PER_SEC_TO_RPM (60.0 / (2.0 * M_PI))
#define DEG_TO_RAD (M_PI / 180.0)
#define RAD_TO_DEG (180.0 / M_PI)

// ID of each dynamixel
const uint8_t DXL_ID_FL = 1;
const uint8_t DXL_ID_FR = 2;
const uint8_t DXL_ID_BL = 3;
const uint8_t DXL_ID_BR = 4;
const float DXL_PROTOCOL_VERSION = 2.0;

// --- PID SETUP ---
// Tuning parameters (These may need adjustment based on your robot's weight/speed)
double Kp = 1.5, Ki = 0.1, Kd = 0.05;

// Variables for PID
double targetX = 0, targetY = 0, targetTheta = 0;
double outX = 0, outY = 0, outTheta = 0;

// Dynamixel controller
Dynamixel2Arduino dxl(DXL_SERIAL, DXL_DIR_PIN);
using namespace ControlTableItem;

// Robot Dimensions
float wheel_base = 0.0725;
float track_width = 0.172;
float wheel_radius = 0.030;

const float DIR_FL = 1.0;
const float DIR_FR = 1.0;
const float DIR_BL = 1.0;
const float DIR_BR = 1.0;

const float RAD_45 = M_PI / 4.0;

// Odometry state
float last_fl_degree = 0.0, last_fr_degree = 0.0, last_bl_degree = 0.0, last_br_degree = 0.0;
float theta = 0.0, pos_x = 0.0, pos_y = 0.0;

void initialize_motors() {
  DEBUG_SERIAL.begin(115200);
  dxl.begin(1000000);
  dxl.setPortProtocolVersion(DXL_PROTOCOL_VERSION);

  uint8_t ids[] = { DXL_ID_FL, DXL_ID_FR, DXL_ID_BL, DXL_ID_BR };
  for (int i = 0; i < 4; i++) {
    dxl.ping(ids[i]);
    dxl.torqueOff(ids[i]);
    dxl.setOperatingMode(ids[i], OP_VELOCITY);
    dxl.torqueOn(ids[i]);
  }

  // Initialize wheel positions
  last_fl_degree = dxl.getPresentPosition(DXL_ID_FL, UNIT_DEGREE) * DIR_FL;
  last_fr_degree = dxl.getPresentPosition(DXL_ID_FR, UNIT_DEGREE) * DIR_FR;
  last_bl_degree = dxl.getPresentPosition(DXL_ID_BL, UNIT_DEGREE) * DIR_BL;
  last_br_degree = dxl.getPresentPosition(DXL_ID_BR, UNIT_DEGREE) * DIR_BR;

  delay(1000);
}

float generalized_wheel_model(float u, float v, float r, float dx, float dy, float a, float theta, float phi) {
  // Formula: 1/a * [u(cosθ - tanφ sinθ) + v(sinθ + tanφ cosθ) + r(dx sinθ - dy cosθ + tanφ(dx cosθ + dy sinθ))]
  float tan_phi = tan(phi);
  float sin_t = sin(theta);
  float cos_t = cos(theta);

  float result = (1.0 / a) * (u * (cos_t - tan_phi * sin_t) + v * (sin_t + tan_phi * cos_t) + r * (dx * sin_t - dy * cos_t + tan_phi * (dx * cos_t + dy * sin_t)));
  return result;
}

/**
 * Basic Mechanum movement using local velocities (O-Pattern)
 */
void move(float velocity, float move_theta_deg, float rotation_omega = 0.0) {
  float LX = wheel_base / 2;
  float LY = track_width / 2;

  // 1. Convert polar input to Cartesian velocities
  float move_theta_rad = move_theta_deg * (M_PI / 180.0);
  float vx = velocity * cos(move_theta_rad);
  float vy = velocity * sin(move_theta_rad);

  // 2. Calculate angular wheel velocities (rad/s) using the O-pattern
  // We assume theta (mounting angle) is 0 for all wheels (facing forward)
  float w_fl = generalized_wheel_model(vx, vy, rotation_omega, LX, LY, wheel_radius, 0, RAD_45);
  float w_fr = generalized_wheel_model(vx, vy, rotation_omega, LX, -LY, wheel_radius, 0, -RAD_45);
  float w_bl = generalized_wheel_model(vx, vy, rotation_omega, -LX, LY, wheel_radius, 0, -RAD_45);
  float w_br = generalized_wheel_model(vx, vy, rotation_omega, -LX, -LY, wheel_radius, 0, RAD_45);

  // 3. Convert rad/s to RPM for Dynamixel
  // RPM = (rad/s * 60) / (2 * PI)
  float rad_to_rpm = 60.0 / (2.0 * M_PI);
  int rpm_fl = (int)(w_fl * rad_to_rpm);
  int rpm_fr = (int)(w_fr * rad_to_rpm);
  int rpm_bl = (int)(w_bl * rad_to_rpm);
  int rpm_br = (int)(w_br * rad_to_rpm);

  // 4. Send velocity commands
  dxl.setGoalVelocity(DXL_ID_FL, rpm_fl, UNIT_RPM);
  dxl.setGoalVelocity(DXL_ID_FR, rpm_fr, UNIT_RPM);
  dxl.setGoalVelocity(DXL_ID_BL, rpm_bl, UNIT_RPM);
  dxl.setGoalVelocity(DXL_ID_BR, rpm_br, UNIT_RPM);

  // Debugging
  Serial.print("RPMs: ");
  Serial.print(rpm_fl);
  Serial.print(", ");
  Serial.print(rpm_fr);
  Serial.print(", ");
  Serial.print(rpm_bl);
  Serial.print(", ");
  Serial.println(rpm_br);
}

void stopRobot() {
  dxl.setGoalVelocity(DXL_ID_FL, 0, UNIT_RPM);
  dxl.setGoalVelocity(DXL_ID_FR, 0, UNIT_RPM);
  dxl.setGoalVelocity(DXL_ID_BL, 0, UNIT_RPM);
  dxl.setGoalVelocity(DXL_ID_BR, 0, UNIT_RPM);
}
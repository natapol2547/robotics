#include "command_packet.h"

// Function prototypes
void move(float velocity, float move_theta_deg, float rotation_omega);
void stopRobot();

double timer1;

float wrap(float value, float min, float max) {
  float range = max - min;
  if (range <= 0) return min;  // Safety check for invalid ranges

  float result = fmod(value - min, range);
  if (result < 0) {
    result += range;
  }
  return result + min;
}

float clamp(float value, float min, float max) {
  return max(min(value, max), min);
}

// -----------------------------------------------------------------------
// Continuous heading-hold motion loop
//
// The motor `move()` call runs every tick. A persistent `targetHeadingDeg`
// is held via a P-controller on yaw error -- picking the robot up and
// turning it will make it correct back to the target when set down.
// ROTATE commands just shift `targetHeadingDeg`; the controller chases
// the new setpoint asynchronously. MOVE adds a timed linear velocity on
// top of the heading correction.
// -----------------------------------------------------------------------

// Persistent state
static float    moveSpeed        = 0.05f;  // m/s, mutable via CMD_SPEED
static float    targetHeadingDeg = 0.0f;   // initialized to zeroed IMU
static bool     isMoving         = false;
static float    moveDirectionDeg = 0.0f;
static uint32_t moveEndMillis    = 0;

// Heading controller tuning
static const float ROTATE_TOLERANCE_DEG = 2.0f;
static const float ROTATE_GAIN          = 0.05f;
static const float ROTATE_MAX_OMEGA     = 1.0f;  // rad/s

// Deferred ACK for the currently-executing MOVE command.
static bool    hasPendingAck  = false;
static uint8_t pendingAckSeq  = 0;

// Returns true if the ACK should be deferred (only MOVE); false means
// the caller should ACK immediately.
static bool handleCommand(const CommandPacket &pkt) {
  switch (pkt.cmd_type) {
    case CMD_MOVE:
      moveDirectionDeg = pkt.param1;
      moveEndMillis    = millis() + (uint32_t)(pkt.param2 * 1000.0f);
      isMoving         = true;
      Serial.print("CMD MOVE dir=");
      Serial.print(pkt.param1);
      Serial.print(" dur=");
      Serial.println(pkt.param2);
      return true;

    case CMD_ROTATE:
      targetHeadingDeg = wrap(targetHeadingDeg + pkt.param1, -180.0f, 180.0f);
      Serial.print("CMD ROTATE by=");
      Serial.print(pkt.param1);
      Serial.print(" targetYaw=");
      Serial.println(targetHeadingDeg);
      return false;

    case CMD_SPEED:
      moveSpeed = pkt.param1;
      Serial.print("CMD SPEED ");
      Serial.println(moveSpeed);
      return false;

    case CMD_STOP:
      Serial.println("CMD STOP");
      isMoving = false;
      return false;

    case CMD_LED_ON:
      Serial.println("CMD LED_ON");
      digitalWrite(BDPIN_LED_USER_1, LOW);   // OpenCR user LEDs are active-low
      return false;

    case CMD_LED_OFF:
      Serial.println("CMD LED_OFF");
      digitalWrite(BDPIN_LED_USER_1, HIGH);
      return false;

    default:
      return false;
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(BDPIN_LED_USER_1, OUTPUT);
  digitalWrite(BDPIN_LED_USER_1, HIGH);  // Off
  
  initialize_motors();
  initI2CMaster();
  init_imu();
  reset_imu();

  timer1 = millis();
}

void loop() {
  // 1. Keep the IMU fresh so yaw is current.
  update_imu();

  // 2. Heading controller: always on.
  float yaw = get_yaw();
  float yawErr = wrap(targetHeadingDeg - yaw, -180.0f, 180.0f);
  float omega = (fabs(yawErr) <= ROTATE_TOLERANCE_DEG)
                  ? 0.0f
                  : clamp(yawErr * ROTATE_GAIN,
                          -ROTATE_MAX_OMEGA,
                           ROTATE_MAX_OMEGA);

  // 3. If a MOVE just finished, clear it and send its deferred ACK.
  if (isMoving && (int32_t)(millis() - moveEndMillis) >= 0) {
    isMoving = false;
    if (hasPendingAck) {
      sendCompletionAck(pendingAckSeq);
      Serial.print("ACK sent for seq=");
      Serial.println(pendingAckSeq);
      hasPendingAck = false;
    }
  }

  // 4. Drive motors every tick -- linear velocity from MOVE state,
  //    omega from the heading controller. When not moving the robot
  //    still actively holds heading.
  float linVel = isMoving ? moveSpeed       : 0.0f;
  float linDir = isMoving ? moveDirectionDeg : 0.0f;
  move(linVel, linDir, omega);

  // 5. Pull the next command whenever we aren't tied up in a MOVE and
  //    the heading has converged. Gating on the heading tolerance stops
  //    a MOVE from starting while the robot is still swinging toward a
  //    target set by a previous ROTATE.
  bool headingSettled = fabs(yawErr) <= ROTATE_TOLERANCE_DEG;
  if (!isMoving && !hasPendingAck && headingSettled) {
    CommandPacket pkt;
    if (pollForNewCommand(pkt) && pkt.cmd_type != CMD_NONE) {
      if (handleCommand(pkt)) {
        // MOVE: defer ACK until the duration elapses.
        pendingAckSeq = pkt.seq;
        hasPendingAck = true;
      } else {
        // Everything else is instantaneous; ACK right away.
        sendCompletionAck(pkt.seq);
        Serial.print("ACK sent for seq=");
        Serial.println(pkt.seq);
      }
    }
  }
}

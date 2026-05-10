#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <Wire.h>

// --- BLE Configuration ---
#define SERVICE_UUID        "4fafc201-1fb5-459e-8fcc-c5c9c331914b"
#define CHARACTERISTIC_UUID "beb5483e-36e1-4688-b7f5-ea07361b26a8"
#define DEVICE_NAME         "ESP32_Commander"

// --- I2C Configuration ---
// ESP32 acts as a slave. The OpenCR board is the master and polls us
// for the latest command received over BLE.
#define I2C_SLAVE_ADDR 0x42
#define I2C_SDA_PIN    21
#define I2C_SCL_PIN    22

// --- Shared command packet (also defined on the OpenCR side) ---
// Keep this layout identical on both boards. 10 bytes total.
#define CMD_NONE    0
#define CMD_MOVE    1
#define CMD_ROTATE  2
#define CMD_STOP    3
#define CMD_LED_ON  4
#define CMD_LED_OFF 5
#define CMD_SPEED   6

// Master -> slave control opcodes (must match opencr/command_packet.h)
#define I2C_OP_RESET 0xA5
#define I2C_OP_ACK   0xAA

struct __attribute__((packed)) CommandPacket {
  uint8_t  seq;        // Unique per command; OpenCR ACKs by this value
  uint8_t  cmd_type;   // One of the CMD_* constants
  float    param1;     // MOVE: direction (deg)   ROTATE: angle (deg)
  float    param2;     // MOVE: duration (s)      others: unused
};

// Command FIFO. The head of the queue is what we serve over I2C; OpenCR
// pops it by sending an ACK once it has finished executing.
#define CMD_QUEUE_SIZE 16

// Global BLE state
BLEServer *pServer = NULL;
bool deviceConnected = false;

void setup() {
  Serial.begin(115200);
  Serial.println("Starting ESP32 Robot Commander...");

  setupBLE();
  setupI2CSlave();
}

void loop() {
  // Both BLE and I2C slave are interrupt/task driven, nothing to do here.
  delay(1000);
}

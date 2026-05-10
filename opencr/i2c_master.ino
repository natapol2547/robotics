// OpenCR I2C master that polls the ESP32 (at 0x42) for the latest BLE
// command and hands it off to the motion state machine in opencr.ino.
//
// Must stay byte-compatible with reciever/i2c_slave.ino.

#include <Wire.h>
#include "command_packet.h"

// Last sequence number we've actually executed. Different from whatever
// the ESP32 currently reports => a fresh command arrived.
static uint8_t lastSeqHandled = 0;
static uint32_t lastPollMillis = 0;
static const uint32_t POLL_INTERVAL_MS = 50;

void initI2CMaster() {
  Wire.begin();             // Join the I2C bus as master
  Wire.setClock(100000);    // 100 kHz is plenty for 10-byte packets

  // Ask the ESP32 to clear its queue so we don't immediately pick up a
  // stale command from before this reboot.
  Wire.beginTransmission(ESP32_I2C_ADDR);
  Wire.write(I2C_OP_RESET);
  Wire.endTransmission();
  lastSeqHandled = 0;

  Serial.println("I2C master ready, ESP32 at 0x42");
}

// Tell the ESP32 we have finished executing the command with this seq so
// it can drop it from the queue and present the next one.
void sendCompletionAck(uint8_t seq) {
  Wire.beginTransmission(ESP32_I2C_ADDR);
  Wire.write(I2C_OP_ACK);
  Wire.write(seq);
  Wire.endTransmission();
}

// Reads a 10-byte packet from the ESP32. Returns true if it got a full,
// *new* command; the caller should then dispatch it.
bool pollForNewCommand(CommandPacket &out) {
  if (millis() - lastPollMillis < POLL_INTERVAL_MS) return false;
  lastPollMillis = millis();

  uint8_t n = Wire.requestFrom((uint8_t)ESP32_I2C_ADDR,
                               (uint8_t)sizeof(CommandPacket));
  if (n != sizeof(CommandPacket)) {
    // Not connected / bus hiccup: drain anything stray.
    while (Wire.available()) Wire.read();
    return false;
  }

  uint8_t *dst = reinterpret_cast<uint8_t*>(&out);
  for (uint8_t i = 0; i < sizeof(CommandPacket); i++) {
    dst[i] = Wire.read();
  }

  if (out.seq == lastSeqHandled) return false;  // Nothing new.
  lastSeqHandled = out.seq;
  return true;
}

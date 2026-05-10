#ifndef COMMAND_PACKET_H
#define COMMAND_PACKET_H

#include <Arduino.h>

// Shared wire format between the OpenCR master and the ESP32 slave.
// Keep this byte-identical to reciever/reciever.ino.

#define ESP32_I2C_ADDR 0x42

// Master -> slave control opcodes (single byte, optionally followed by data)
#define I2C_OP_RESET 0xA5  // Clear the queue and seq counter
#define I2C_OP_ACK   0xAA  // Followed by 1 byte: seq that was just completed

#define CMD_NONE    0
#define CMD_MOVE    1
#define CMD_ROTATE  2
#define CMD_STOP    3
#define CMD_LED_ON  4
#define CMD_LED_OFF 5
#define CMD_SPEED   6

struct __attribute__((packed)) CommandPacket {
  uint8_t seq;
  uint8_t cmd_type;
  float   param1;
  float   param2;
};

void initI2CMaster();
bool pollForNewCommand(CommandPacket &out);
void sendCompletionAck(uint8_t seq);

#endif  // COMMAND_PACKET_H

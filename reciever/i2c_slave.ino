// ESP32 I2C slave that exposes a FIFO of BLE commands to the OpenCR.
//
// Protocol:
//   Master -> Slave (writes):
//     [0xA5]            Reset: clear queue + seq counter.
//     [0xAA, seq]       Ack:  the command with sequence number `seq`
//                       finished executing -- drop it from the queue so
//                       the next read returns the next command.
//
//   Master -> Slave (reads):
//     We always reply with sizeof(CommandPacket) bytes representing the
//     current head of the queue. If the queue is empty, cmd_type is
//     CMD_NONE so the master knows there is nothing to do.
//
// Both the BLE callback and the Wire callbacks touch the queue, so all
// access is wrapped in a portMUX_TYPE for atomicity.

#include <Wire.h>

static portMUX_TYPE cmdMux = portMUX_INITIALIZER_UNLOCKED;

// Ring buffer
static CommandPacket cmdQueue[CMD_QUEUE_SIZE];
static volatile uint8_t qHead  = 0;          // index of next item to send
static volatile uint8_t qTail  = 0;          // index of next free slot
static volatile uint8_t qCount = 0;          // number of items in the queue
static volatile uint8_t seqCounter = 0;      // monotonically increasing

// Empty packet returned when the queue has nothing for the master.
static const CommandPacket EMPTY_PACKET = { 0, CMD_NONE, 0.0f, 0.0f };

// ---------------------------------------------------------------------------
// Public API used by commands.ino
// ---------------------------------------------------------------------------
void publishCommand(uint8_t cmd_type, float p1, float p2) {
  uint8_t assignedSeq = 0;
  uint8_t depth = 0;
  bool full = false;

  portENTER_CRITICAL(&cmdMux);
  if (qCount < CMD_QUEUE_SIZE) {
    seqCounter++;                            // 1..255, wraps to 1 below
    if (seqCounter == 0) seqCounter = 1;     // skip 0 so it stays "no cmd"

    cmdQueue[qTail].seq      = seqCounter;
    cmdQueue[qTail].cmd_type = cmd_type;
    cmdQueue[qTail].param1   = p1;
    cmdQueue[qTail].param2   = p2;

    qTail = (qTail + 1) % CMD_QUEUE_SIZE;
    qCount++;

    assignedSeq = seqCounter;
    depth       = qCount;
  } else {
    full = true;
  }
  portEXIT_CRITICAL(&cmdMux);

  if (full) {
    Serial.println("Queue full, command dropped");
    return;
  }

  Serial.print("Queued cmd seq=");
  Serial.print(assignedSeq);
  Serial.print(" depth=");
  Serial.println(depth);
}

// ---------------------------------------------------------------------------
// I2C callbacks
// ---------------------------------------------------------------------------
static void onI2CRequest() {
  CommandPacket snapshot;

  portENTER_CRITICAL_ISR(&cmdMux);
  if (qCount > 0) {
    snapshot = cmdQueue[qHead];
  } else {
    snapshot = EMPTY_PACKET;
  }
  portEXIT_CRITICAL_ISR(&cmdMux);

  Wire.write(reinterpret_cast<uint8_t*>(&snapshot), sizeof(snapshot));
}

static void onI2CReceive(int numBytes) {
  if (numBytes < 1) return;
  uint8_t op = Wire.read();

  if (op == I2C_OP_RESET) {
    while (Wire.available()) Wire.read();

    portENTER_CRITICAL(&cmdMux);
    qHead = qTail = qCount = 0;
    seqCounter = 0;
    portEXIT_CRITICAL(&cmdMux);

    Serial.println("I2C: master requested reset");
    return;
  }

  if (op == I2C_OP_ACK) {
    if (!Wire.available()) return;
    uint8_t ackedSeq = Wire.read();
    while (Wire.available()) Wire.read();

    bool popped = false;
    uint8_t depthAfter = 0;
    portENTER_CRITICAL(&cmdMux);
    if (qCount > 0 && cmdQueue[qHead].seq == ackedSeq) {
      qHead = (qHead + 1) % CMD_QUEUE_SIZE;
      qCount--;
      popped = true;
    }
    depthAfter = qCount;
    portEXIT_CRITICAL(&cmdMux);

    if (popped) {
      Serial.print("ACK seq=");
      Serial.print(ackedSeq);
      Serial.print(" -> depth=");
      Serial.println(depthAfter);
    } else {
      // Stale or duplicate ack -- ignore quietly.
      Serial.print("ACK ignored (seq=");
      Serial.print(ackedSeq);
      Serial.println(")");
    }
    return;
  }

  // Unknown opcode: drain.
  while (Wire.available()) Wire.read();
}

void setupI2CSlave() {
  Serial.println("Starting I2C slave...");
  Wire.begin(I2C_SLAVE_ADDR, I2C_SDA_PIN, I2C_SCL_PIN, 100000);
  Wire.onRequest(onI2CRequest);
  Wire.onReceive(onI2CReceive);
  Serial.print("I2C slave ready at 0x");
  Serial.println(I2C_SLAVE_ADDR, HEX);
}

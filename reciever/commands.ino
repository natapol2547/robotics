// Parses the raw BLE text (e.g. "MOVE,0,4") and turns it into a
// CommandPacket that the OpenCR board will pick up over I2C.

extern CommandPacket latestCmd;
extern void publishCommand(uint8_t cmd_type, float p1, float p2);

void processCommand(String input) {
  input.trim();

  Serial.println("---------");
  Serial.print("Received: ");
  Serial.println(input);

  int firstCommaIndex = input.indexOf(',');

  // Simple commands with no parameters.
  if (firstCommaIndex == -1) {
    if (input == "ON") {
      Serial.println("Action: LED ON");
      publishCommand(CMD_LED_ON, 0.0f, 0.0f);
    }
    else if (input == "OFF") {
      Serial.println("Action: LED OFF");
      publishCommand(CMD_LED_OFF, 0.0f, 0.0f);
    }
    else if (input == "STOP") {
      Serial.println("Action: STOP");
      publishCommand(CMD_STOP, 0.0f, 0.0f);
    }
    else {
      Serial.println("Error: Unknown simple command.");
    }
    return;
  }

  String command = input.substring(0, firstCommaIndex);
  String remainingText = input.substring(firstCommaIndex + 1);

  if (command == "MOVE") {
    int secondCommaIndex = remainingText.indexOf(',');

    if (secondCommaIndex != -1) {
      String directionStr = remainingText.substring(0, secondCommaIndex);
      String timeStr      = remainingText.substring(secondCommaIndex + 1);

      float direction = directionStr.toFloat();
      float duration  = timeStr.toFloat();

      executeMove(direction, duration);
    } else {
      Serial.println("Error: MOVE command missing parameters.");
    }
  }
  else if (command == "ROTATE") {
    float angle = remainingText.toFloat();
    executeRotate(angle);
  }
  else if (command == "SPEED") {
    float speed = remainingText.toFloat();
    executeSpeed(speed);
  }
  else {
    Serial.println("Error: Unknown complex command.");
  }
}

// ---------------------------------------------------------
// Command builders -- hand the packet to the I2C slave layer.
// ---------------------------------------------------------

void executeMove(float directionDegrees, float durationSeconds) {
  Serial.print("Queue MOVE dir=");
  Serial.print(directionDegrees);
  Serial.print(" dur=");
  Serial.println(durationSeconds);

  publishCommand(CMD_MOVE, directionDegrees, durationSeconds);
}

void executeRotate(float angleDegrees) {
  Serial.print("Queue ROTATE angle=");
  Serial.println(angleDegrees);

  publishCommand(CMD_ROTATE, angleDegrees, 0.0f);
}

void executeSpeed(float speedMps) {
  Serial.print("Queue SPEED ");
  Serial.println(speedMps);

  publishCommand(CMD_SPEED, speedMps, 0.0f);
}

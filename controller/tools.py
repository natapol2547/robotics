"""LangChain tools that expose the robot's command surface to an agent.

Each tool serializes its arguments into the wire format that
`reciever/commands.ino` parses and writes them over BLE via the shared
`robot` singleton.
"""

from __future__ import annotations

from langchain.agents.middleware import ModelRequest, dynamic_prompt
from langchain_core.tools import tool

from .ble import RobotBLE

# Module-level singleton so `@tool` functions can reach the connection
# without LangChain having to thread it through state.
robot = RobotBLE()

# Mirrors the firmware default in `opencr/opencr.ino`. Mutated by the
# `set_speed` tool; read by the dynamic system prompt so the agent always
# knows the speed it should base duration estimates on.
_current_speed_mps: float = 0.05
MAX_SPEED_MPS: float = 0.1


@tool
async def move(direction_degrees: float, duration_seconds: float) -> str:
    """Drive the robot in a direction for a duration.

    The robot moves at the currently configured linear speed (see
    `set_speed`). Estimate durations from that speed.

    Args:
        direction_degrees: Heading in degrees. 0 = forward, 90 = right,
            180 = backward, 270 = left.
        duration_seconds: How long to move, in seconds. Must be > 0.
    """
    if duration_seconds <= 0:
        return "error: duration_seconds must be > 0"
    print(f"Moving {direction_degrees} degrees for {duration_seconds} seconds")
    await robot.send(f"MOVE,{direction_degrees},{duration_seconds}")
    return f"Command added to queue: MOVE,{direction_degrees},{duration_seconds}"


@tool
async def rotate(angle_degrees: float) -> str:
    """Rotate the robot in place.

    Args:
        angle_degrees: Positive turns clockwise, negative counter-clockwise.
    """
    print(f"Rotating {angle_degrees} degrees")
    await robot.send(f"ROTATE,{angle_degrees}")
    return f"Command added to queue: ROTATE,{angle_degrees}"


@tool
async def stop() -> str:
    """Immediately stop all motion."""
    print("Stopping")
    return await robot.send("STOP")


@tool
async def led_on() -> str:
    """Turn the indicator LED on."""
    print("Turning LED on")
    return await robot.send("ON")


@tool
async def led_off() -> str:
    """Turn the indicator LED off."""
    print("Turning LED off")
    return await robot.send("OFF")


@tool
async def set_speed(speed_mps: float) -> str:
    """Set the robot's linear speed in m/s for future move commands.

    Args:
        speed_mps: Linear speed in meters per second. Must be > 0 and less than or equal to 0.2 m/s.
    """
    global _current_speed_mps
    is_clamped = False
    if speed_mps <= 0:
        return "error: speed_mps must be > 0"
    if speed_mps > MAX_SPEED_MPS:
        speed_mps = MAX_SPEED_MPS
        is_clamped = True
    _current_speed_mps = speed_mps
    print(f"Setting speed to {speed_mps} m/s")
    await robot.send(f"SPEED,{speed_mps}")
    return f"Speed set to {speed_mps} m/s{' (clamped to {MAX_SPEED_MPS} m/s)' if is_clamped else ''}"


TOOLS = [move, rotate, stop, led_on, led_off, set_speed]


@dynamic_prompt
def PROMPT_MIDDLEWARE(request: ModelRequest) -> str:
    """System prompt generated per model call; reflects the latest speed."""
    return f"""You control a small ground robot over BLE.

Tools: move, rotate, stop, led_on, led_off, set_speed.

The robot's current linear speed is {_current_speed_mps} m/s; use this
value when estimating durations for the `move` tool. If a task needs a
different speed, call `set_speed` first, then issue `move`.

Rotation is an offset: calling `rotate` shifts the robot's target heading
by the requested angle, and the firmware continuously holds that heading
(it will self-correct if nudged). Positive angle means counter-clockwise rotation, negative angle means clockwise rotation. `stop` only cancels linear motion; the
heading target is preserved.

Commands are queued and executed in order, except `stop` which takes
effect immediately. Prefer short, conservative durations and angles
unless the user is explicit. If a request is ambiguous or unsafe, ask
before acting. After acting, briefly confirm what you did.

Please respond in very short, concise sentences."""

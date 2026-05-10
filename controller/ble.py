"""BLE transport to the ESP32 receiver.

Wraps `bleak` so the rest of the app can `await robot.send("MOVE,0,2")`
without caring about scanning, addresses, or characteristic UUIDs.
"""

from __future__ import annotations

import os
from typing import Optional

from bleak import BleakClient, BleakScanner

# Must match the firmware in `reciever/`.
DEVICE_NAME = os.getenv("DEVICE_NAME", "ESP32_Commander")
CHARACTERISTIC_UUID = "beb5483e-36e1-4688-b7f5-ea07361b26a8"


class RobotBLE:
    """Persistent BLE connection to the ESP32 receiver."""

    def __init__(self, device_name: str = DEVICE_NAME) -> None:
        self.device_name = device_name
        self._client: Optional[BleakClient] = None

    async def connect(self) -> None:
        if self._client and self._client.is_connected:
            return

        print(f"Scanning for {self.device_name}...")
        devices = await BleakScanner.discover(timeout=5.0)
        address = next(
            (d.address for d in devices if d.name and self.device_name in d.name),
            None,
        )
        if address is None:
            raise RuntimeError(f"BLE device '{self.device_name}' not found")

        print(f"Connecting to {address}...")
        self._client = BleakClient(address)
        await self._client.connect()
        print("Connected.")

    async def disconnect(self) -> None:
        if self._client and self._client.is_connected:
            await self._client.disconnect()
        self._client = None

    async def send(self, payload: str) -> str:
        if not self._client or not self._client.is_connected:
            raise RuntimeError("BLE not connected")
        await self._client.write_gatt_char(
            CHARACTERISTIC_UUID, payload.encode("utf-8"), response=True
        )
        return payload

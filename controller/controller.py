import asyncio
from bleak import BleakClient, BleakScanner

# --- Configuration ---
# Must match the ESP32 script exactly
DEVICE_NAME = "ESP32_Commander"
CHARACTERISTIC_UUID = "beb5483e-36e1-4688-b7f5-ea07361b26a8"

async def scan_for_device():
    print(f"Scanning for {DEVICE_NAME}...")
    devices = await BleakScanner.discover(timeout=5.0)
    
    for d in devices:
        if d.name and DEVICE_NAME in d.name:
            print(f"Found {DEVICE_NAME} at address: {d.address}")
            return d.address
            
    print("Device not found. Make sure the ESP32 is powered on and advertising.")
    return None

async def main():
    # 1. Find the ESP32
    esp32_address = await scan_for_device()
    
    if not esp32_address:
        return

    # 2. Connect to the ESP32
    print(f"Attempting to connect to {esp32_address}...")
    
    try:
        async with BleakClient(esp32_address) as client:
            print(f"Connected: {client.is_connected}")
            
            # 3. Interactive Command Loop
            while True:
                command = input("\nEnter command to send (or 'exit' to quit): ").strip()
                
                if command.lower() == 'exit':
                    print("Disconnecting...")
                    break
                
                if not command:
                    continue
                
                # Convert string to bytes and send
                command_bytes = command.encode('utf-8')
                
                try:
                    await client.write_gatt_char(CHARACTERISTIC_UUID, command_bytes, response=True)
                    print(f"Sent: '{command}'")
                except Exception as e:
                    print(f"Failed to send command: {e}")
                    break # Exit loop if connection drops
                    
    except Exception as e:
        print(f"Connection failed: {e}")

if __name__ == "__main__":
    # Run the asyncio event loop
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        print("\nProgram terminated by user.")
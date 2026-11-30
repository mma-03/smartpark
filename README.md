# SmartPark: Mini Smart Parking Garage

ENSC 351 (Fall 2026) term project on the BeagleY-AI. A tabletop parking garage that detects cars at the entrance/exit with IR sensors, uses a USB webcam to detect which parking spots are occupied, controls a servo gate, and offers web interface for monitoring and admin control.

## Team
- Laxmi Unnithan
- Muhammad Maaz Anwar
- Anushka Kulasekara

## Hardware
- BeagleY-AI
- Logitech C270 USB webcam (parking spot detection)
- 2x KY-033 IR sensors (entrance/exit)
- MG90S servo motor (entrance gate)
- Analog joystick, read through an MCP3208 SPI ADC (local admin controls)
- Rotary encoder (spot selection, calibration)
- USB audio adapter + speaker (gate audio feedback)
- Red/green LEDs (spot status)

## Repository layout
- `app/`: program logic (gate control, local controls, parking spot detection)
- `hal/`: one module per piece of hardware (servo, IR sensors, rotary encoder, joystick, camera)
- `tests/`: test programs for individual modules
- `config/`: spot layout file for the camera
- `sounds/`: audio clips for gate feedback
- `web/`: webpage and its server
- `deploy/`: board setup (auto-start, watchdog)
- `docs/`: design notes, proposal, etc.

## Building
    cmake -S . -B build -DCMAKE_C_COMPILER=aarch64-linux-gnu-gcc
    cmake --build build

## Running
1. Build output is copied to `~/ensc351/public/myApps/smartpark`.
2. Copy `config/spots.txt` next to the executable.
3. Check the camera device with `v4l2-ctl --list-devices` (look for "C270").
4. Start with the parking lot empty (the camera calibrates on startup).
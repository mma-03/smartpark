# Gate Control Design — Servo Motor and Audio Feedback

**Author:** Anushka Kulasekara

## 1. Overview

The SmartPark system will use a Tower Pro MG90S servo motor to control the entrance gate of the parking garage. The gate will support automatic and manual operation based on parking availability, vehicle detection, and administrator input.

The servo motor will interface with the BeagleY-AI through hardware PWM and will be powered independently using an external 5 V USB power supply.

The system will also provide audio feedback through a USB audio device and speaker to announce when the entrance gate opens or closes.

## 2. Gate Control

### Automatic Mode

- Open the gate when a vehicle is detected and parking space is available.
- Prevent vehicle entry when the parking garage is full.
- Allow vehicles to leave through a separate unrestricted exit.
- Close the gate once the vehicle has passed and the gate area is clear.
- Prevent the gate from closing when an obstruction is detected.
- Reopen the gate if an obstruction is detected during automatic closing.

### Manual Mode

The joystick will allow an administrator to manually control the entrance gate and switch between operating modes.

| **Joystick Input** | **Function** |
| --- | --- |
| UP | Manually open the entrance gate |
| DOWN | Manually close the entrance gate |
| LEFT | Switch to automatic gate mode |
| RIGHT | Switch to manual gate mode |
| CENTER | No action |

Manual opening and closing requests will only be accepted in manual mode. Manual closing will require confirmation that the gate area is clear.

### Gate Timing

| **Parameter** | **Initial Value** |
| --- | --- |
| Estimated servo movement time | 500 ms |
| Minimum gate open duration after opening | 3000 ms |
| Required clear time before closing | 1000 ms |

Gate timing uses a monotonic clock instead of blocking delays to prevent interruptions to other SmartPark modules.

These timing values may be adjusted during physical system testing.

## 3. Hardware Design

The selected servo motor is the Tower Pro MG90S 180-degree metal gear micro servo from Lee's Electronics.

### Hardware Interface

- Signal wire (yellow) connected to GPIO12 (Physical Pin 32).
- Power wire (red) connected to an external 5 V USB power supply.
- Ground wire (brown) connected to common GND.
- Servo controlled using a 3.3 V hardware PWM signal from the BeagleY-AI.

These connections are based on the PWM implementation from Assignment 2.

### External Power Supply

The servo motor is powered independently using an external 5 V USB power supply through a USB-A screw terminal adapter.

| **Connection** | **Destination** |
| --- | --- |
| Servo signal (yellow) | BeagleY-AI GPIO12 (Pin 32) |
| Servo power (red) | USB adapter positive (+5 V) |
| Servo ground (brown) | USB adapter negative (GND) |
| BeagleY-AI GND | Common GND |

Initially, the servo was powered directly through the BeagleY-AI's 5 V pin. However, the BeagleY-AI shut down when the servo attempted to move, likely due to the additional current drawn by the motor.

To resolve this issue, an external USB power supply was introduced to power the servo independently of the BeagleY-AI.

The servo, external USB power supply, and BeagleY-AI share a common ground to maintain a common reference for the PWM control signal.

The external 5 V supply is not connected to the BeagleY-AI's 5 V power pin.

The external power supply configuration has been implemented and successfully tested during manual gate operation.

### PWM Configuration

| **Parameter** | **Value** |
| --- | --- |
| PWM frequency | 50 Hz |
| PWM period | 20000000 ns |
| Closed position (0 degrees) | 1000000 ns |
| Open position (approximately 90 degrees) | 2000000 ns |

Hardware PWM is accessed through `/dev/hat/pwm/GPIO12/`.

The PWM interface can be exported using:

`sudo beagle-pwm-export --pin hat-32`

The gate arm will be attached to the servo horn. The pulse widths will be calibrated to achieve the required open and closed positions.

### Audio Interface

- USB audio device connected to the BeagleY-AI.
- External speaker connected to the audio output.
- Audio announcements stored as WAV files.
- Audio playback through ALSA using `aplay`.

The audio setup is based on the audio implementation from Assignment 3.

Voice announcements are generated using eSpeak NG and stored as WAV files in the `sounds/` directory.

| **Audio File** | **Announcement** |
| --- | --- |
| gate-open.wav | Gate open |
| gate-closed.wav | Gate closed |

The audio device currently uses `plughw:1,0`. The device assignment can be verified using `aplay -l`.

The audio files are copied to `/mnt/remote/myApps/sounds/` on the target through the shared NFS directory.

## 4. Software Design

The gate control module follows the project's HAL and application structure.

### Hardware Abstraction Layer (HAL)

**servo.h / servo.c**

- Initialize and configure hardware PWM.
- Read the existing PWM configuration before initialization.
- Adjust the PWM pulse width.
- Move the servo between open and closed positions.
- Release PWM resources during shutdown.

**gate_audio.h / gate_audio.c**

- Initialize the audio playback thread.
- Play the corresponding gate announcement.
- Process audio requests independently of gate operation.
- Prevent audio playback from blocking other SmartPark modules.
- Release audio resources during shutdown.

The audio module uses a separate thread, mutex, and condition variable to process playback requests without interrupting joystick, rotary encoder, or sensor polling.

Audio files are played using `aplay` instead of the continuous audio mixing implementation from Assignment 3.

Only the most recent pending audio request is retained to prevent outdated announcements from accumulating.

### Application Layer

**gate.h / gate.c**

- Manage automatic and manual operating modes.
- Process gate opening and closing requests.
- Check parking availability and vehicle sensor readings.
- Maintain the commanded gate state.
- Track gate movement and closing times.
- Communicate with the servo HAL.
- Request audio announcements when the commanded gate state changes.

The servo HAL module handles physical servo control, while the audio HAL module handles audio playback. The application layer determines when the gate should open or close and when audio announcements should be played.

Gate timing and audio playback are non-blocking to prevent interruptions to other SmartPark modules during normal operation.

### Gate States

| **State** | **Description** |
| --- | --- |
| UNKNOWN | Gate position has not been established |
| CLOSED | Gate has been commanded to close |
| OPEN | Gate has been commanded to open |
| ERROR | Servo initialization or movement command failed |

The gate starts in automatic mode without moving the servo during initialization.

Gate states represent commanded positions rather than physically verified positions because the servo does not provide position feedback.

### Automatic Gate Operation

Automatic gate operation is processed through:

`Gate_update(entranceDetected, gateAreaClear, availableSpaces)`

The gate controller will receive vehicle detection, gate clearance, and parking availability information from the other SmartPark modules.

Automatic gate decisions are disabled while manual mode is active.

Repeated servo commands are avoided by checking the current commanded gate state before requesting movement.

## 5. Integration With SmartPark

### Local Controls

The joystick communicates with the gate control module to request gate movement and operating mode changes.

The rotary encoder will indirectly affect automatic gate operation by changing the administrative availability of parking spaces.

The gate controller maintains the operating mode and gate state to avoid duplicate state information within the local controls module.

### Parking Availability

The gate controller will determine parking availability using both camera-detected occupancy and administrative blocking.

A blocked parking space will remain unavailable even if the camera detects that it is empty.

Automatic vehicle entry will only be permitted when at least one parking space is available.

Vehicles that have entered but have not yet occupied a parking space will need to be accounted for during system integration to prevent exceeding garage capacity.

### Camera Calibration

Automatic vehicle entry will be temporarily suspended during camera calibration or when valid occupancy information is unavailable.

This functionality will be implemented during integration with the vision module.

### Vehicle Detection

The system will use two KY-033 IR sensors for vehicle detection.

- Entrance IR sensor: detects arriving vehicles and provides vehicle presence information to the gate controller.
- Exit IR sensor: detects departing vehicles and records exit detection events.

The servo will only control the entrance gate. Vehicles will leave through a separate unrestricted exit.

The gate controller will use the filtered vehicle detection status provided by the IR sensor HAL.

The IR sensor HAL requires three consecutive matching readings to confirm a change in vehicle detection status, with a polling interval of approximately 20 ms in the sensor test.

Automatic closing will require reliable detection that the gate area is clear. Entrance sensor placement and gate clearance detection will be verified during physical system integration.

### GPIO Conflict Resolution

The entrance IR sensor and rotary encoder channel B were initially assigned to the same GPIO line.

To resolve this conflict, rotary encoder channel B was moved from GPIO17 (Physical Pin 11) to GPIO20 (Physical Pin 38).

| **Component** | **GPIO Chip** | **Line** |
| --- | --- | --- |
| Rotary A | gpiochip2 | 7 |
| Rotary B | gpiochip2 | 10 |
| Rotary SW | gpiochip2 | 11 |
| Entrance IR sensor | gpiochip2 | 8 |
| Exit IR sensor | gpiochip1 | 33 |

This allows the rotary encoder and entrance IR sensor to operate simultaneously without requesting the same GPIO line.

### Audio Feedback

The gate controller communicates with the audio HAL to provide audible feedback during automatic and manual operation.

| **Gate Action** | **Audio Announcement** |
| --- | --- |
| Gate opening | Gate open |
| Gate closing | Gate closed |
| Gate remains stationary | No announcement |
| Gate request rejected | No announcement |
| Operating mode changes | No announcement |

Audio announcements are only requested when the commanded gate state changes successfully to avoid repeated playback.

Audio playback runs independently of gate operation. The gate will continue to operate if audio playback fails or the audio device is unavailable.

Additional announcements, such as "Garage full", may be implemented during system integration.

### Web Interface and Status LEDs

The gate state, operating mode, and parking availability should be reflected on the webpage.

Web-based gate commands, if implemented, will communicate with the same gate controller used by the local controls.

The gate controller and status LEDs will use the same parking availability information.

## 6. Testing Plan

1. Verify servo wiring and PWM configuration.
2. Verify external 5 V USB power supply and common ground connections.
3. Test servo movement independently.
4. Calibrate the open and closed gate positions.
5. Test repeated servo movement without BeagleY-AI shutdowns.
6. Test manual gate operation using the joystick.
7. Verify switching between automatic and manual modes.
8. Test combined joystick, rotary encoder, and servo operation.
9. Test automatic gate operation using simulated inputs.
10. Test audio announcements independently.
11. Verify audio announcements during gate operation.
12. Verify that audio playback does not interrupt local controls.
13. Verify gate operation when parking spaces are blocked/unblocked.
14. Test vehicle detection and gate safety checks.
15. Verify gate status updates on the webpage.
16. Integrate gate control with the remaining SmartPark modules.

### Test Programs

| **Test File** | **Purpose** |
| --- | --- |
| servo_test.c | Test servo movement independently |
| gate_test.c | Test manual gate control using the joystick |
| gate_auto_test.c | Test automatic gate operation using simulated inputs |
| gate_audio_test.c | Test audio announcements independently |
| local_controls_test.c | Test combined joystick, rotary encoder, servo, and audio operation |

### Current Progress

- Servo HAL implemented and tested.
- External 5 V USB servo power supply implemented and tested.
- Servo PWM initialization updated.
- Manual gate operation implemented and tested.
- Local controls integration implemented and tested.
- Automatic gate logic implemented.
- Audio HAL implemented.
- Gate audio announcements implemented and tested.
- Rotary encoder GPIO assignment updated to resolve the entrance IR sensor conflict.

Automatic gate testing, physical IR sensor integration, gate clearance detection, shared parking availability, and full system integration remain to be completed.

Additional testing will be performed once all hardware and software modules are integrated.

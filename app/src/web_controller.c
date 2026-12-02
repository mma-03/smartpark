
/*
 * ENSC 351 - SmartPark
 * Author: Laxmi Unnithan
 *
 * Connects the application modules to the webpage.
 */

#define _POSIX_C_SOURCE 200809L

#include "web_controller.h"
#include "udp_server.h"
#include "vision.h"
#include "gate.h"
#include "local_controls.h"
#include "hal/ir_sensor.h"
#include "hal/buzzer.h"
#include "hal/led.h"

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdint.h>

// Entrance: physical pin 11, gpiochip2 line 8
#define ENTRANCE_CHIP "/dev/gpiochip2"
#define ENTRANCE_LINE 8

// Exit: physical pin 13, gpiochip1 line 33.
#define EXIT_CHIP "/dev/gpiochip1"
#define EXIT_LINE 33

#define SENSOR_ACTIVE_LEVEL 0

static SmartParkStatus s_status;

static IrSensor s_entry;
static IrSensor s_exit;

static bool s_entryReady;
static bool s_exitReady;
static bool s_localReady;
static bool s_udpReady;
static bool s_visionReady;
static bool s_initialized;
static bool s_buzzerReady;
static bool s_ledReady;

// Return the current monotonic time in milliseconds.
static int64_t nowMs(void)
{
    struct timespec now;

    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        return -1;
    }

    return (int64_t)now.tv_sec * 1000
           + now.tv_nsec / 1000000;
}

// Add a timestamped event to the history.
static void addEvent(const char *description)
{
    for (int i = MAX_RECENT_EVENTS - 1; i > 0; i--) {
        memcpy(s_status.events[i],
               s_status.events[i - 1],
               MAX_EVENT_LENGTH);
    }

    time_t current = time(NULL);
    struct tm local;
    char timestamp[16] = "--:--:--";

    if (localtime_r(&current, &local) != NULL) {
        strftime(timestamp, sizeof(timestamp),
                 "%H:%M:%S", &local);
    }

    snprintf(s_status.events[0], MAX_EVENT_LENGTH,
             "%s - %.100s", timestamp, description);

    if (s_status.eventCount < MAX_RECENT_EVENTS) {
        s_status.eventCount++;
    }
}

// Read the two IR sensors and update their counts.
static bool updateSensors(void)
{
    int entryReading = IrSensor_gpioRead(&s_entry);
    int exitReading = IrSensor_gpioRead(&s_exit);

    if (entryReading >= 0) {
        if (IrSensor_update(&s_entry, entryReading) == 1) {
            addEvent("Vehicle detected at entrance");
        }

        s_status.entryPresent =
            IrSensor_isPresent(&s_entry) != 0;
    }

    if (exitReading >= 0) {
        if (IrSensor_update(&s_exit, exitReading) == 1) {
            addEvent("Vehicle detected at exit");
        }

        s_status.exitPresent =
            IrSensor_isPresent(&s_exit) != 0;
    }

    s_status.entryCount = IrSensor_getCount(&s_entry);
    s_status.exitCount = IrSensor_getCount(&s_exit);

    return entryReading >= 0;
}

// Read the camera results and calculate parking durations.
static int updateOccupancy(void)
{
    if (!s_visionReady) {
        s_status.occupancyValid = false;
        return -1;
    }

    SpotStatus spots[OCCUPANCY_MAX_SPOTS];

    int count = vision_get_spots(
        spots, OCCUPANCY_MAX_SPOTS
    );

    if (count != NUM_PARKING_SPACES) {
        s_status.occupancyValid = false;
        return -1;
    }

    int64_t now = nowMs();

    if (now < 0) {
        s_status.occupancyValid = false;
        return -1;
    }

    int available = 0;

    for (int i = 0; i < NUM_PARKING_SPACES; i++) {
        bool previous = s_status.occupied[i];
        bool occupied = spots[i].occupied;

        if (s_status.occupancyValid &&
            previous != occupied) {

            char message[64];

            snprintf(message, sizeof(message),
                     "Space %d %s", i + 1,
                     occupied ? "occupied" : "vacated");

            addEvent(message);
        }

        s_status.occupied[i] = occupied;

        if (occupied &&
            spots[i].changed_ms > 0 &&
            spots[i].changed_ms <= now) {

            s_status.parkingDurationMs[i] =
                now - spots[i].changed_ms;
        }
        else {
            s_status.parkingDurationMs[i] = 0;
        }

        if (!occupied && !s_status.unavailable[i]) {
            available++;
        }
    }

    s_status.occupancyValid = true;
    return available;
}

// Read the commanded gate state.
static void updateGateStatus(void)
{
    s_status.automaticMode =
        Gate_getMode() == GATE_MODE_AUTO;

    GateState state = Gate_getState();

    s_status.gateStateKnown =
        state == GATE_STATE_OPEN ||
        state == GATE_STATE_CLOSED;

    s_status.gateOpen =
        state == GATE_STATE_OPEN;
}

// Handle commands received from the webpage.
static void handleCommand(const UdpCommand *command,
                          bool gateAreaClear)
{
    int result = -1;
    char message[64];

    switch (command->type) {

        case UDP_COMMAND_MODE_MANUAL:
            result = Gate_setMode(GATE_MODE_MANUAL);

            if (result == 0) {
                addEvent("Manual mode selected");
            }
            break;

        case UDP_COMMAND_MODE_AUTOMATIC:
            result = Gate_setMode(GATE_MODE_AUTO);

            if (result == 0) {
                addEvent("Automatic mode selected");
            }
            break;

        case UDP_COMMAND_GATE_OPEN:
            result = Gate_requestOpen();

            if (result == 0) {
                addEvent("Gate open command accepted");
            }
            break;

        case UDP_COMMAND_GATE_CLOSE:
            result = Gate_requestClose(gateAreaClear);

            if (result == 0) {
                addEvent("Gate close command accepted");
            }
            break;

        case UDP_COMMAND_BLOCK_SPACE:
        case UDP_COMMAND_UNBLOCK_SPACE:

            if (command->spaceNumber < 1 ||
                command->spaceNumber > NUM_PARKING_SPACES) {
                break;
            }

            s_status.unavailable[command->spaceNumber - 1] =
                command->type == UDP_COMMAND_BLOCK_SPACE;

            snprintf(message, sizeof(message),
                     "Space %d %s",
                     command->spaceNumber,
                     s_status.unavailable[
                         command->spaceNumber - 1
                     ] ? "marked unavailable"
                       : "marked available");

            addEvent(message);
            result = 0;
            break;

        case UDP_COMMAND_NONE:
        default:
            return;
    }

    if (result != 0) {
        addEvent("Web control request rejected");
    }
}

// Initialize the hardware and UDP connection.
int WebController_init(const char *cameraDevice,
                       const char *spotFile)
{
    if (s_initialized) {
        return 0;
    }

    memset(&s_status, 0, sizeof(s_status));

    IrSensor_init(&s_entry, SENSOR_ACTIVE_LEVEL);
    IrSensor_init(&s_exit, SENSOR_ACTIVE_LEVEL);

    if (IrSensor_gpioInit(&s_entry,
                          ENTRANCE_CHIP,
                          ENTRANCE_LINE) < 0) {
        goto fail;
    }
    s_entryReady = true;

    if (IrSensor_gpioInit(&s_exit,
                          EXIT_CHIP,
                          EXIT_LINE) < 0) {
        goto fail;
    }
    s_exitReady = true;

    // Local controls also initialize the gate controller.
    if (LocalControls_init(NUM_PARKING_SPACES) < 0) {
        goto fail;
    }
    s_localReady = true;
    // Initialize the selected parking space for the webpage
    s_status.selectedSpace = LocalControls_getSelectedSpace() + 1;

    // Start real webcam processing when available.
    if (cameraDevice != NULL &&
        spotFile != NULL &&
        vision_init(cameraDevice, spotFile) == 0) {

        s_visionReady = true;
    }
    else {
        fprintf(stderr,
                "SmartPark: camera unavailable; occupancy unknown\n");
    }
     // Initialize the buzzer
    if (Buzzer_init() == 0) {
        s_buzzerReady = true;
    }
    else {
        fprintf(stderr, "SmartPark: buzzer unavailable\n");
    }
    // Initialize the 6 parking spot leds
    if (Led_init() == 0) {
        s_ledReady = true;
    }
    else {
        fprintf(stderr, "SmartPark: LEDs unavailable\n");
    }

    if (UdpServer_init() < 0) {
        goto fail;
    }
    s_udpReady = true;

    s_initialized = true;
    addEvent("SmartPark started");

    return 0;

fail:
    WebController_cleanup();
    return -1;
}

// Handle a request from the rotary encoder (block/unblock a space, or calibrate).
static void handleLocalEvent(const LocalControlsEvent *event)
{
    char message[64];

    switch (event->action) {

        case LOCAL_CONTROLS_TOGGLE_SPACE:
            if (event->spaceIndex < 0 ||
                event->spaceIndex >= NUM_PARKING_SPACES) {
                break;
            }

            s_status.unavailable[event->spaceIndex] =
                !s_status.unavailable[event->spaceIndex];

            snprintf(message, sizeof(message),
                     "Space %d %s (rotary)",
                     event->spaceIndex + 1,
                     s_status.unavailable[event->spaceIndex]
                         ? "marked unavailable"
                         : "marked available");
            addEvent(message);
            break;

        case LOCAL_CONTROLS_CALIBRATE:
            if (s_visionReady) {
                vision_calibrate();
                addEvent("Camera calibration requested (rotary)");
            }
            else {
                addEvent("Calibration ignored: camera not running");
            }
            break;

        case LOCAL_CONTROLS_NONE:
        default:
            break;
    }
}


// Update all data and handle webpage requests.
void WebController_update(void)
{
    if (!s_initialized) {
        return;
    }

    bool entryReadOk = updateSensors();

    // Initial clearance indication from the entrance sensor.
    // Physical gate coverage must be verified before deployment.
    bool gateAreaClear =
        entryReadOk && !s_status.entryPresent;

    // Read joystick and rotary controls.
    // LocalControls_update(gateAreaClear);

    LocalControlsEvent localEvent = LocalControls_update(gateAreaClear);
    handleLocalEvent(&localEvent);
    // Update the webpage selection based on rotary movement
    s_status.selectedSpace = LocalControls_getSelectedSpace() + 1;

    // Read camera status and available capacity.
    int available = updateOccupancy();

    // turn on the red led when a parking space is occupied
    //keep leds off when occupancy information is unknown
    if (s_ledReady) {
        for (int i = 0; i < NUM_PARKING_SPACES; i++) {
            Led_set(i, s_status.occupancyValid &&
                    s_status.occupied[i]);
        }
    }
    
    // Sound the buzzer when the parking lot becomes full
    if (s_buzzerReady) {
        Buzzer_update(available);
    }

    // Automatic operation requires valid occupancy information.
    if (entryReadOk && available >= 0) {
        Gate_update(s_status.entryPresent,
                    gateAreaClear, available);
    }

    updateGateStatus();

    // Receive and handle a webpage command, if any.
    UdpCommand command;

    if (UdpServer_poll(&s_status, &command)) {
        handleCommand(&command, gateAreaClear);
        updateGateStatus();
    }
}

// Release all modules started by this controller.
void WebController_cleanup(void)
{
    
    if (s_ledReady) {
        Led_cleanup();
        s_ledReady = false;
    }
    if (s_buzzerReady) {
        Buzzer_cleanup();
        s_buzzerReady = false;
    }
    if (s_udpReady) {
        UdpServer_cleanup();
    }

    if (s_visionReady) {
        vision_cleanup();
    }

    if (s_localReady) {
        LocalControls_cleanup();
    }

    if (s_exitReady) {
        IrSensor_gpioCleanup(&s_exit);
    }

    if (s_entryReady) {
        IrSensor_gpioCleanup(&s_entry);
    }

    s_udpReady = false;
    s_visionReady = false;
    s_localReady = false;
    s_exitReady = false;
    s_entryReady = false;
    s_initialized = false;
}

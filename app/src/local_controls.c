/*
ENSC 351 - Design Project - SmartPark
Author: Anushka Kulasekara
Application module: Local controls

reads the joystick and rotary encoder to control the gate,
select parking spaces, and manage local administrator controls.
*/

#define _POSIX_C_SOURCE 200809L

#include "local_controls.h"
#include "gate.h"
#include "hal/joystick.h"
#include "hal/rotary.h"
#include <stdio.h>
#include <stdint.h>
#include <time.h>

// rotary push button uses GPIO18 (gpiochip2 line 11)
#define ROTARY_BUTTON_LINE 11

// read the joystick every 50 ms independently of the update rate
#define JOYSTICK_POLL_MS 50

// rotary direction values returned by the HAL
#define ROTARY_CLOCKWISE 1
#define ROTARY_COUNTERCLOCKWISE -1

// keep only the local selection and joystick timing state
static int selectedSpace = 0;
static int spaceCount = 0;
static int64_t lastJoystickPollMs = 0;
static JoystickDirection previousJoystick = JOYSTICK_NONE;

//******************************************************************** */
// Return the current parking space selected by the rotary encoder
int LocalControls_getSelectedSpace(void)
{
    return selectedSpace;
}
//******************************************************************** */

// return the current monotonic time in milliseconds
static int64_t getTimeMs(void){

    struct timespec now;

    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0){
        return -1;
    }

    return (int64_t)now.tv_sec * 1000
           + now.tv_nsec / 1000000;
}

int LocalControls_init(int numSpaces){

    // reject an invalid parking space count or repeated initialization
    if (numSpaces <= 0 || spaceCount != 0){
        return -1;
    }

    int64_t now = getTimeMs();
    if (now < 0){
        return -1;
    }

    // initialize the gate controller and servo HAL
    if (Gate_init() < 0){
        printf("gate initialization failed\n");
        return -1;
    }

    // initialize the local input devices
    Joystick_init();
    Rotary_init(ROTARY_BUTTON_LINE);

    // initialize the selection using the application parking count
    selectedSpace = 0;
    spaceCount = numSpaces;
    lastJoystickPollMs = now;
    previousJoystick = Joystick_getDirection();

    printf("SmartPark local controls initialized\n");
    printf("automatic mode enabled\n");
    printf("selected parking space: 1\n");

    return 0;
}

LocalControlsEvent LocalControls_update(bool gateAreaClear){

    LocalControlsEvent event = {LOCAL_CONTROLS_NONE, -1};

    if (spaceCount <= 0){
        return event;
    }

    // check rotary rotation on every update to avoid missing steps
    int rotation = Rotary_getDirection();

    if (rotation == ROTARY_CLOCKWISE){
        // move to the next parking space and wrap to the first
        selectedSpace = (selectedSpace + 1) % spaceCount;
        printf("rotary CW: selected parking space %d\n", selectedSpace + 1);
    }
    else if (rotation == ROTARY_COUNTERCLOCKWISE){
        // move to the previous parking space and wrap to the last
        selectedSpace = (selectedSpace + spaceCount - 1)
                        % spaceCount;
        printf("rotary CCW: selected parking space %d\n", selectedSpace + 1);
    }

    // check the push button for short and long press events
    int button = Rotary_getButtonEvent();

    if (button == ROTARY_BUTTON_SHORT){
        // let the application toggle the shared blocked state
        event.action = LOCAL_CONTROLS_TOGGLE_SPACE;
        event.spaceIndex = selectedSpace;
        printf("rotary short press: toggle space %d requested\n",
               selectedSpace + 1);
    }
    else if (button == ROTARY_BUTTON_LONG){
        // let the application validate and process calibration
        event.action = LOCAL_CONTROLS_CALIBRATE;
        printf("rotary long press: camera calibration requested\n");
    }

    // read the joystick when the polling interval has elapsed
    int64_t now = getTimeMs();
    if (now < 0 || now - lastJoystickPollMs < JOYSTICK_POLL_MS){
        return event;
    }
    lastJoystickPollMs = now;

    JoystickDirection direction = Joystick_getDirection();

    // only process a joystick action when its direction changes
    if (direction == previousJoystick){
        return event;
    }
    previousJoystick = direction;

    if (direction == JOYSTICK_RIGHT){

        // switch the gate controller to manual mode
        if (Gate_setMode(GATE_MODE_MANUAL) == 0){
            printf("joystick RIGHT: manual mode enabled\n");
        }
        else{
            printf("joystick RIGHT: mode change failed\n");
        }
    }
    else if (direction == JOYSTICK_LEFT){

        // return gate control to automatic mode
        if (Gate_setMode(GATE_MODE_AUTO) == 0){
            printf("joystick LEFT: automatic mode enabled\n");
        }
        else{
            printf("joystick LEFT: mode change failed\n");
        }
    }
    else if (direction == JOYSTICK_UP){

        // only allow manual gate operation in manual mode
        if (Gate_getMode() == GATE_MODE_MANUAL){

            if (Gate_requestOpen() == 0){
                printf("joystick UP: gate opening\n");
            }
            else{
                printf("joystick UP: gate open request failed\n");
            }
        }
        else{
            printf("joystick UP: ignored in automatic mode\n");
        }
    }
    else if (direction == JOYSTICK_DOWN){

        // only close the gate if manual mode is enabled
        // and the gate area is confirmed clear
        if (Gate_getMode() == GATE_MODE_MANUAL){

            if (Gate_requestClose(gateAreaClear) == 0){
                printf("joystick DOWN: gate closing\n");
            }
            else{
                printf("joystick DOWN: gate close request rejected\n");
            }
        }
        else{
            printf("joystick DOWN: ignored in automatic mode\n");
        }
    }

    // return the rotary request even when a joystick action was processed
    return event;
}

void LocalControls_cleanup(void){

    if (spaceCount <= 0){
        return;
    }

    // release the gate controller and servo resources
    Gate_cleanup();

    // release the rotary encoder and joystick resources
    Rotary_cleanup();
    Joystick_cleanup();

    spaceCount = 0;
}

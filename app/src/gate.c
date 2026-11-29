/*
ENSC 351 - Design Project - SmartPark
Author: Anushka Kulasekara
Application module: Gate control

manages automatic and manual gate operating modes.
uses vehicle detection and parking availability to control
the entrance gate through the servo HAL and plays audio
announcements when the gate opens or closes.
*/

#define _POSIX_C_SOURCE 200809L

#include "gate.h"
#include "hal/servo.h"
#include "hal/gate_audio.h"
#include <stdio.h>
#include <stdint.h>
#include <time.h>

// estimated servo movement time in milliseconds
#define SERVO_MOVE_MS 500

// minimum time to keep the gate open after opening
#define GATE_HOLD_MS 3000

// required clear time before closing the gate
#define GATE_CLEAR_MS 1000

// keep track of the current gate mode and commanded state
static GateMode gateMode = GATE_MODE_AUTO;
static GateState gateState = GATE_STATE_UNKNOWN;

// keep track of gate initialization
static bool gateInitialized = false;

// timestamps used for non-blocking gate operation
static int64_t commandTimeMs = -1;
static int64_t clearSinceMs = -1;

// return the current monotonic time in milliseconds
static int64_t getTimeMs(void){

    struct timespec now;

    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0){
        perror("gate clock");
        return -1;
    }

    return (int64_t)now.tv_sec * 1000
           + now.tv_nsec / 1000000;
}

// move the servo and update the commanded gate state
static int commandGate(GateState target){

    // avoid sending repeated commands to the servo
    if (gateState == target){
        return 0;
    }

    int64_t now = getTimeMs();

    if (now < 0){
        return -1;
    }

    // select the required servo position
    int result = target == GATE_STATE_OPEN
                 ? Servo_open() : Servo_close();

    if (result < 0){
        fprintf(stderr, "gate movement failed\n");
        gateState = GATE_STATE_ERROR;
        return -1;
    }

    // record the commanded position and movement time
    gateState = target;
    commandTimeMs = now;
    clearSinceMs = -1;

    // play the corresponding gate announcement
    GateAudio_play(target == GATE_STATE_OPEN);

    return 0;
}

int Gate_init(void){

    // prevent the gate from being initialized more than once
    if (gateInitialized){
        return 0;
    }

    // initialize the servo pwm interface
    if (Servo_init() < 0){
        fprintf(stderr, "gate servo initialization failed\n");
        gateState = GATE_STATE_ERROR;
        return -1;
    }

    // start in automatic mode without moving the servo
    gateMode = GATE_MODE_AUTO;
    gateState = GATE_STATE_UNKNOWN;

    commandTimeMs = -1;
    clearSinceMs = -1;

    gateInitialized = true;

    // initialize audio without preventing gate operation
    if (GateAudio_init() < 0){
        fprintf(stderr, "gate audio unavailable\n");
    }

    return 0;
}

int Gate_setMode(GateMode mode){

    // reject invalid mode changes
    if (!gateInitialized ||
        (mode != GATE_MODE_AUTO &&
         mode != GATE_MODE_MANUAL)){
        return -1;
    }

    // reset the automatic closing timer when changing modes
    if (gateMode != mode){
        gateMode = mode;
        clearSinceMs = -1;
    }

    return 0;
}

GateMode Gate_getMode(void){

    return gateMode;
}

GateState Gate_getState(void){

    return gateState;
}

int Gate_requestOpen(void){

    // only allow manual requests in manual mode
    if (!gateInitialized ||
        gateState == GATE_STATE_ERROR ||
        gateMode != GATE_MODE_MANUAL){
        return -1;
    }

    return commandGate(GATE_STATE_OPEN);
}

int Gate_requestClose(bool gateAreaClear){

    // only allow manual requests in manual mode
    if (!gateInitialized ||
        gateState == GATE_STATE_ERROR ||
        gateMode != GATE_MODE_MANUAL){
        return -1;
    }

    // prevent closing when the gate area is not clear
    if (!gateAreaClear){
        fprintf(stderr, "gate closing blocked\n");
        return -1;
    }

    return commandGate(GATE_STATE_CLOSED);
}

int Gate_update(bool entranceDetected,
                bool gateAreaClear,
                int availableSpaces){

    // reject operation before initialization or after an error
    if (!gateInitialized ||
        gateState == GATE_STATE_ERROR){
        return -1;
    }

    // disable automatic operation in manual mode
    if (gateMode != GATE_MODE_AUTO){
        return 0;
    }

    int64_t now = getTimeMs();

    if (now < 0){
        return -1;
    }

    // reopen if an obstruction is detected during closing
    if (gateState == GATE_STATE_CLOSED &&
        commandTimeMs >= 0 &&
        now - commandTimeMs < SERVO_MOVE_MS &&
        !gateAreaClear){

        return commandGate(GATE_STATE_OPEN);
    }

    // allow an arriving vehicle to enter if space is available
    if (gateState != GATE_STATE_OPEN &&
        entranceDetected &&
        availableSpaces > 0){

        return commandGate(GATE_STATE_OPEN);
    }

    // keep the gate closed when entry is not permitted
    if (gateState == GATE_STATE_CLOSED){
        return 0;
    }

    // reset the closing timer if a vehicle is detected
    // or the gate area is not confirmed clear
    if (!gateAreaClear ||
        (gateState == GATE_STATE_OPEN &&
         entranceDetected)){

        clearSinceMs = -1;
        return 0;
    }

    // record when the gate area first becomes clear
    if (clearSinceMs < 0){
        clearSinceMs = now;
    }

    // keep the gate open for the minimum required duration
    if (gateState == GATE_STATE_OPEN &&
        now - commandTimeMs <
        SERVO_MOVE_MS + GATE_HOLD_MS){

        return 0;
    }

    // close only after the gate area remains clear
    if (now - clearSinceMs >= GATE_CLEAR_MS){
        return commandGate(GATE_STATE_CLOSED);
    }

    return 0;
}

void Gate_cleanup(void){

    // release the servo pwm resources
    if (gateInitialized){
        Servo_cleanup();
    }

    // stop the audio playback thread
    GateAudio_cleanup();

    // reset the gate controller status
    gateInitialized = false;
    gateMode = GATE_MODE_AUTO;
    gateState = GATE_STATE_UNKNOWN;

    commandTimeMs = -1;
    clearSinceMs = -1;
}

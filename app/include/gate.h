/*
ENSC 351 - Design Project - SmartPark
Author: Anushka Kulasekara
Application module: Gate control

manages the entrance gate state and operating modes.
communicates with the servo HAL to control gate movement.
*/

#ifndef GATE_H
#define GATE_H

#include <stdbool.h>

// operating modes used by the gate controller
typedef enum {
    GATE_MODE_AUTO,
    GATE_MODE_MANUAL
} GateMode;

// commanded states of the entrance gate
typedef enum {
    GATE_STATE_UNKNOWN,
    GATE_STATE_CLOSED,
    GATE_STATE_OPEN,
    GATE_STATE_ERROR
} GateState;

// initialize the gate controller and servo HAL
int Gate_init(void);

// set and return the current operating mode
int Gate_setMode(GateMode mode);
GateMode Gate_getMode(void);

// return the current commanded gate state
GateState Gate_getState(void);

// request manual gate movement
int Gate_requestOpen(void);
int Gate_requestClose(bool gateAreaClear);

// process automatic gate operation
int Gate_update(bool entranceDetected,
                bool gateAreaClear,
                int availableSpaces);

// release the gate controller resources
void Gate_cleanup(void);

#endif

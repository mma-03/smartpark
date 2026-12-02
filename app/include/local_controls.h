/*
ENSC 351 - Design Project - SmartPark
Author: Anushka Kulasekara
Application module: Local controls

handles joystick and rotary encoder input for
local parking garage administration.
*/

#ifndef LOCAL_CONTROLS_H
#define LOCAL_CONTROLS_H

#include <stdbool.h>

// requests returned to the application by the rotary encoder
typedef enum {
    LOCAL_CONTROLS_NONE,
    LOCAL_CONTROLS_TOGGLE_SPACE,
    LOCAL_CONTROLS_CALIBRATE
} LocalControlsAction;

typedef struct {
    LocalControlsAction action;
    int spaceIndex; // zero-based, -1 when not selecting a space
} LocalControlsEvent;

// initialize the local controls using the application's space count
int LocalControls_init(int numSpaces);

// read inputs and process local control actions
LocalControlsEvent LocalControls_update(bool gateAreaClear);

// release joystick, rotary encoder and gate resources
void LocalControls_cleanup(void);

// Get the current selected parking space index
int LocalControls_getSelectedSpace(void);

#endif

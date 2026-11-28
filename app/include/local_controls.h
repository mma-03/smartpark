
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

// initialize the joystick, rotary encoder and gate controller
int LocalControls_init(void);

// read inputs and process local control actions
void LocalControls_update(bool gateAreaClear);

// release joystick, rotary encoder and gate resources
void LocalControls_cleanup(void);

#endif

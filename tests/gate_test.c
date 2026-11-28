/*
ENSC 351 - Design Project - SmartPark
Author: Anushka Kulasekara
Application test: Gate control

tests the gate controller using the joystick.
verifies manual gate operation and operating mode changes.
*/

#define _POSIX_C_SOURCE 200809L

#include "gate.h"
#include "hal/joystick.h"
#include <stdio.h>
#include <stdbool.h>
#include <signal.h>
#include <time.h>

// joystick polling interval in nanoseconds
#define POLL_INTERVAL_NS 2000000

// keep track of whether the test should continue running
static volatile sig_atomic_t running = 1;

// stop the test when ctrl+c is pressed
static void stopTest(int signalNumber){

    (void)signalNumber;
    running = 0;
}

int main(void){

    // initialize the joystick and gate controller
    Joystick_init();

    if (Gate_init() < 0){
        printf("Gate initialization failed.\n");
        Joystick_cleanup();
        return 1;
    }

    // handle ctrl+c so hardware resources can be released
    signal(SIGINT, stopTest);

    printf("Gate Control Test\n");
    printf("Initial mode: Automatic\n");
    printf("RIGHT - Manual mode\n");
    printf("LEFT  - Automatic mode\n");
    printf("UP    - Open gate\n");
    printf("DOWN  - Close gate\n");
    printf("Ctrl+C - Quit\n");

    // require the joystick to return to center before each command
    bool joystickReady = false;

    struct timespec delay = {
        .tv_sec = 0,
        .tv_nsec = POLL_INTERVAL_NS
    };

    while (running){

        // read the current joystick direction
        JoystickDirection direction = Joystick_getDirection();

        // re-arm direction detection when the joystick is centered
        if (direction == JOYSTICK_NONE){
            joystickReady = true;
        }

        // process one command for each joystick movement
        else if (joystickReady){

            joystickReady = false;

            switch (direction){

                case JOYSTICK_RIGHT:

                    if (Gate_setMode(GATE_MODE_MANUAL) == 0){
                        printf("Gate mode: Manual\n");
                    }
                    break;

                case JOYSTICK_LEFT:

                    if (Gate_setMode(GATE_MODE_AUTO) == 0){
                        printf("Gate mode: Automatic\n");
                    }
                    break;

                case JOYSTICK_UP:

                    if (Gate_requestOpen() == 0){
                        printf("Gate opening\n");
                    }
                    else{
                        printf("Open request rejected\n");
                    }
                    break;

                case JOYSTICK_DOWN:

                    // simulate a clear gate area for supervised testing
                    // replace this with actual sensor data during integration
                    if (Gate_requestClose(true) == 0){
                        printf("Gate closing\n");
                    }
                    else{
                        printf("Close request rejected\n");
                    }
                    break;

                default:
                    break;
            }
        }

        // reduce cpu usage between joystick readings
        nanosleep(&delay, NULL);
    }

    // release the gate and joystick resources before exiting
    Gate_cleanup();
    Joystick_cleanup();

    printf("\nGate test ended.\n");

    return 0;
}

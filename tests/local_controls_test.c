/*
ENSC 351 - Design Project - SmartPark
Author: Anushka Kulasekara

tests the joystick, rotary encoder and servo gate
through the local controls application module.
*/

#define _POSIX_C_SOURCE 200809L

#include "local_controls.h"
#include <signal.h>
#include <stdio.h>
#include <time.h>

#define POLL_DELAY_NS 200000L
#define TEST_PARKING_SPACES 4

// allow ctrl+c to stop the test
static volatile sig_atomic_t running = 1;

static void stopProgram(int signalNumber){
    (void)signalNumber;
    running = 0;
}

int main(void){

    signal(SIGINT, stopProgram);

    // initialize the local controls and gate controller
    if (LocalControls_init(TEST_PARKING_SPACES) < 0){
        printf("local controls initialization failed\n");
        return 1;
    }

    printf("press Ctrl+C to exit\n");

    struct timespec delay = {0, POLL_DELAY_NS};

    // simulate the shared parking state
    bool blockedSpaces[TEST_PARKING_SPACES] = {false};

    while (running){

        // simulate a clear gate area for standalone testing
        LocalControlsEvent event = LocalControls_update(true);

        if (event.action == LOCAL_CONTROLS_TOGGLE_SPACE){

            int i = event.spaceIndex;
            blockedSpaces[i] = !blockedSpaces[i];

            printf("space %d %s\n", i + 1,
                   blockedSpaces[i] ? "blocked" : "unblocked");
        }
        else if (event.action == LOCAL_CONTROLS_CALIBRATE){

            printf("test: calibration request received\n");
        }

        nanosleep(&delay, NULL);
    }

    // release gpio, spi, pwm and audio resources
    LocalControls_cleanup();

    return 0;
}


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

// the 0.2 ms polling interval needed by the AS2 rotary encoder
#define POLL_DELAY_NS 200000L

// allow ctrl+c to stop the test
static volatile sig_atomic_t running = 1;

static void stopProgram(int signalNumber){
    (void)signalNumber;
    running = 0;
}

int main(void){

    signal(SIGINT, stopProgram);

    // initialize the local controls and gate controller
    if (LocalControls_init() < 0){
        printf("local controls initialization failed\n");
        return 1;
    }

    printf("press Ctrl+C to exit\n");

    struct timespec delay = {0, POLL_DELAY_NS};

    while (running){

        // simulate a clear gate area for standalone testing
        LocalControls_update(true);

        nanosleep(&delay, NULL);
    }

    // release gpio, spi and pwm resources
    LocalControls_cleanup();

    return 0;
}

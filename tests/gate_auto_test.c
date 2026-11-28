/*
ENSC 351 - Design Project - SmartPark
Author: Anushka Kulasekara

tests automatic gate operation using simulated vehicle
detection, gate clearance and parking availability.
*/

#define _POSIX_C_SOURCE 200809L

#include "gate.h"
#include <stdio.h>
#include <stdbool.h>
#include <signal.h>
#include <poll.h>
#include <unistd.h>

// number of parking spaces used during testing
#define NUM_PARKING_SPACES 4

// update the gate approximately every 20 ms
#define POLL_DELAY_MS 20

// allow ctrl+c to stop the test
static volatile sig_atomic_t running = 1;

static void stopProgram(int signalNumber){

    (void)signalNumber;
    running = 0;
}

// print the current simulated garage conditions
static void printStatus(bool entranceDetected,
                        bool gateAreaClear,
                        int availableSpaces){

    printf("\nentrance vehicle: %s\n",
           entranceDetected ? "detected" : "not detected");

    printf("gate area: %s\n",
           gateAreaClear ? "clear" : "obstructed or unknown");

    printf("available spaces: %d\n\n", availableSpaces);
}

int main(void){

    signal(SIGINT, stopProgram);
    signal(SIGTERM, stopProgram);

    // initialize the automatic gate controller
    if (Gate_init() < 0){
        printf("gate initialization failed\n");
        return 1;
    }

    // simulated inputs used until the other modules are connected
    bool entranceDetected = false;
    bool gateAreaClear = false;
    int availableSpaces = NUM_PARKING_SPACES;

    GateState previousState = Gate_getState();

    printf("SmartPark Automatic Gate Test\n");
    printf("a - toggle entrance vehicle detection\n");
    printf("b - toggle gate area clearance\n");
    printf("+ - increase available spaces\n");
    printf("- - decrease available spaces\n");
    printf("f - set garage full\n");
    printf("e - set garage empty\n");
    printf("q - quit\n");

    printStatus(entranceDetected,
                gateAreaClear,
                availableSpaces);

    // monitor terminal input without blocking gate updates
    struct pollfd input = {
        .fd = STDIN_FILENO,
        .events = POLLIN
    };

    int result = 0;

    while (running){

        // check for a keyboard command
        int ready = poll(&input, 1, POLL_DELAY_MS);

        if (ready < 0){
            if (running){
                perror("poll");
                result = 1;
            }
            break;
        }

        if (ready > 0 && (input.revents & POLLIN)){

            char command;

            if (read(STDIN_FILENO, &command, 1) <= 0){
                break;
            }

            // ignore the enter key
            if (command == '\n' || command == '\r'){
                continue;
            }

            switch (command){

                case 'a':
                    entranceDetected = !entranceDetected;
                    break;

                case 'b':
                    gateAreaClear = !gateAreaClear;
                    break;

                case '+':
                    if (availableSpaces < NUM_PARKING_SPACES){
                        availableSpaces++;
                    }
                    break;

                case '-':
                    if (availableSpaces > 0){
                        availableSpaces--;
                    }
                    break;

                case 'f':
                    availableSpaces = 0;
                    break;

                case 'e':
                    availableSpaces = NUM_PARKING_SPACES;
                    break;

                case 'q':
                    running = 0;
                    break;

                default:
                    printf("invalid command\n");
                    break;
            }

            printStatus(entranceDetected,
                        gateAreaClear,
                        availableSpaces);
        }
        else if (input.revents & (POLLHUP | POLLERR | POLLNVAL)){
            break;
        }

        if (!running){
            break;
        }

        // continuously process automatic gate decisions
        if (Gate_update(entranceDetected,
                        gateAreaClear,
                        availableSpaces) < 0){

            printf("automatic gate update failed\n");
            result = 1;
            break;
        }

        // print changes to the commanded gate position
        GateState currentState = Gate_getState();

        if (currentState != previousState){

            if (currentState == GATE_STATE_OPEN){
                printf("gate opening\n");
            }
            else if (currentState == GATE_STATE_CLOSED){
                printf("gate closing\n");
            }

            previousState = currentState;
        }
    }

    // release the gate controller and servo
    Gate_cleanup();

    printf("\nautomatic gate test ended\n");

    return result;
}

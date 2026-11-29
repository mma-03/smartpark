/*
ENSC 351 - Design Project - SmartPark
Author: Anushka Kulasekara

tests the gate open and closed audio announcements
using the USB audio device.
*/

#include "hal/gate_audio.h"
#include <stdio.h>

int main(void){

    // initialize the audio playback thread
    if (GateAudio_init() < 0){
        printf("audio initialization failed\n");
        return 1;
    }

    printf("SmartPark Gate Audio Test\n");
    printf("o - gate open announcement\n");
    printf("c - gate closed announcement\n");
    printf("q - quit\n");

    int command;

    while ((command = getchar()) != EOF){

        if (command == 'o'){
            GateAudio_play(true);
            printf("playing gate open\n");
        }
        else if (command == 'c'){
            GateAudio_play(false);
            printf("playing gate closed\n");
        }
        else if (command == 'q'){
            break;
        }
    }

    // stop the audio playback thread
    GateAudio_cleanup();

    return 0;
}

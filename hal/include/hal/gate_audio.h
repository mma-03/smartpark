/*
ENSC 351 - Design Project - SmartPark
Author: Anushka Kulasekara
HAL module: Gate audio

plays audio announcements when the entrance gate
opens or closes.
*/

#ifndef GATE_AUDIO_H
#define GATE_AUDIO_H

#include <stdbool.h>

// initialize the audio playback thread
int GateAudio_init(void);

// request a gate position announcement
void GateAudio_play(bool open);

// stop the audio playback thread
void GateAudio_cleanup(void);

#endif

/*
ENSC 351 - Design Project - SmartPark
Author: Anushka Kulasekara
HAL module: Gate audio

based on the audio playback used in Assignment 3.
plays gate announcements using the USB audio device
without blocking the main application.
*/

#define _POSIX_C_SOURCE 200809L

#include "hal/gate_audio.h"
#include <pthread.h>
#include <stdio.h>
#include <spawn.h>
#include <sys/wait.h>
#include <errno.h>

// usb audio device used for playback
#define AUDIO_DEVICE "plughw:CARD=Device,DEV=0"

// paths to the gate announcement files
#define OPEN_SOUND "/mnt/remote/myApps/sounds/gate-open.wav"
#define CLOSED_SOUND "/mnt/remote/myApps/sounds/gate-closed.wav"

// available audio requests
#define SOUND_NONE 0
#define SOUND_OPEN 1
#define SOUND_CLOSED 2

extern char **environ;

// keep track of the audio thread and pending request
static pthread_t audioThread;
static bool audioInitialized = false;
static bool running = false;
static int pendingSound = SOUND_NONE;

// protect the audio request shared between threads
static pthread_mutex_t audioMutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t audioCondition = PTHREAD_COND_INITIALIZER;

// play the requested wav file using aplay
static void playSound(int sound){

    char *file = sound == SOUND_OPEN
                 ? OPEN_SOUND : CLOSED_SOUND;

    char *args[] = {
        "aplay",
        "-q",
        "-D",
        AUDIO_DEVICE,
        file,
        NULL
    };

    pid_t player;

    // start aplay as a separate process
    if (posix_spawnp(&player, "aplay", NULL, NULL,
                     args, environ) != 0){

        fprintf(stderr, "gate audio playback failed\n");
        return;
    }

    // wait for playback to finish in the audio thread only
    int status;
    pid_t result;

    do {
        result = waitpid(player, &status, 0);
    } while (result < 0 && errno == EINTR);

    if (result < 0 ||
        !WIFEXITED(status) ||
        WEXITSTATUS(status) != 0){

        fprintf(stderr, "gate audio playback error\n");
    }
}

// process audio requests without blocking local controls
static void *audioThreadFunction(void *arg){

    (void)arg;

    pthread_mutex_lock(&audioMutex);

    while (running){

        // wait until an audio announcement is requested
        while (running && pendingSound == SOUND_NONE){
            pthread_cond_wait(&audioCondition, &audioMutex);
        }

        if (!running){
            break;
        }

        // retrieve the pending announcement
        int sound = pendingSound;
        pendingSound = SOUND_NONE;

        // release the mutex while playing the sound
        pthread_mutex_unlock(&audioMutex);

        playSound(sound);

        pthread_mutex_lock(&audioMutex);
    }

    pthread_mutex_unlock(&audioMutex);

    return NULL;
}

int GateAudio_init(void){

    // prevent multiple audio threads from being created
    if (audioInitialized){
        return 0;
    }

    running = true;
    pendingSound = SOUND_NONE;

    // create the background audio playback thread
    if (pthread_create(&audioThread, NULL,
                       audioThreadFunction, NULL) != 0){

        running = false;
        fprintf(stderr, "gate audio thread creation failed\n");
        return -1;
    }

    audioInitialized = true;

    return 0;
}

void GateAudio_play(bool open){

    // ignore requests if audio is not initialized
    if (!audioInitialized){
        return;
    }

    pthread_mutex_lock(&audioMutex);

    // select the announcement based on the gate position
    pendingSound = open ? SOUND_OPEN : SOUND_CLOSED;

    // wake the audio thread to process the request
    pthread_cond_signal(&audioCondition);

    pthread_mutex_unlock(&audioMutex);
}

void GateAudio_cleanup(void){

    if (!audioInitialized){
        return;
    }

    // stop the audio thread and discard pending requests
    pthread_mutex_lock(&audioMutex);

    running = false;
    pendingSound = SOUND_NONE;

    pthread_cond_signal(&audioCondition);

    pthread_mutex_unlock(&audioMutex);

    // wait for the audio thread to finish
    pthread_join(audioThread, NULL);

    audioInitialized = false;
}

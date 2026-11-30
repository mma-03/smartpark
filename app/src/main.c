// SmartPark: main entry point
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <signal.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include "web_controller.h"

#define CAMERA_DEVICE "/dev/video3"
#define SPOT_FILE "/mnt/remote/myApps/spots.txt"
#define LOOP_PERIOD_MS 5
#define NS_PER_MS 1000000

static volatile sig_atomic_t s_stop_requested = 0;
static void handle_stop_signal(int signal_number) {
    (void)signal_number;
    s_stop_requested = 1;
}

int main(void){
    struct sigaction action;
    memset(&action, 0, sizeof(action));
    action.sa_handler = handle_stop_signal;
    if (sigaction(SIGINT, &action, NULL) == -1) {
        perror("main: sigaction SIGINT");
        return EXIT_FAILURE;
    }
    if (sigaction(SIGTERM, &action, NULL) == -1) {
        perror("main: sigaction SIGTERM");
        return EXIT_FAILURE;
    }

    printf("SmartPark starting...\n");
    if (WebController_init(CAMERA_DEVICE, SPOT_FILE) == -1) {
        fprintf(stderr, "main: startup failed\n");
        return EXIT_FAILURE;
    }

    while(!s_stop_requested) {
        WebController_update();
        struct timespec delay = { .tv_sec = 0, .tv_nsec = LOOP_PERIOD_MS * NS_PER_MS};
        nanosleep(&delay, NULL);
    }

    printf("SmartPark shutting down...\n");
    WebController_cleanup();
    return EXIT_SUCCESS;
}

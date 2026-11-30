// TEMPORARY STUB: returns fake data so integration can be built/tested

#include "vision.h"
#include <stdio.h>

#define VISION_STUB_SPOT_COUNT 6

int vision_init(const char *device_path, const char *spot_file) {
    (void)device_path;   // unused in the stub
    (void)spot_file;
    printf("vision: STUB (fake data)\n");
    return 0;
}

int vision_get_spots(SpotStatus out[], int max) {
    if (out == NULL || max < VISION_STUB_SPOT_COUNT) {
        return -1;
    }
    // Fake: odd numbered spots occupied, even numbered spots empty
    for (int i = 0; i < VISION_STUB_SPOT_COUNT; i++) {
        out[i].occupied = (i % 2 == 1);
        out[i].changed_ms = 0;
    }
    return VISION_STUB_SPOT_COUNT;
}

void vision_calibrate(void){

}

int vision_save_snapshot(const char *path) {
    (void)path;
    return -1;   // no camera frame to save in the stub 
}

void vision_cleanup(void) {
    
}
// vision.h
// vision_init("/dev/video3", "spots.txt") once at startup
// vision_get_spots(status, OCCUPANCY_MAX_SPOTS) about every 1s,
// returns the spot count, and each status[i] has .occupied and .changed_ms
// vision_calibrate() when the admin requests calibration (rotary long-press) ONLY when the lot is empty
// vision_cleanup() at shutdown
// vision reports occupied/empty. Deciding "parking lot is full" is up to integration
// combine spots with the blocked spots from local controls = full

#ifndef VISION_H
#define VISION_H

#include "occupancy.h"

// starts the camera and background for spot detection, returns 0 on success, -1 on failure
int vision_init(const char *device_path, const char *spot_file);

// thread-safe copy of every spot's status into 'out', returns number of spots or -1
int vision_get_spots(SpotStatus out[], int max);

// requests calibration, the thread uses its next frame as the new reference
void vision_calibrate(void);

// returns 0/-1, saves the latest frame as a PGM at 'path'
int vision_save_snapshot(const char *path);

// stops spot detection and releases the camera, call once at shutdown
void vision_cleanup(void);

#endif
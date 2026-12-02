// vision.h

/*
 * ENSC 351 - SmartPark
 * Author: Muhammad Maaz Anwar
 */

// vision_init("/dev/video3", "spots.txt") once at startup
// vision_get_spots(status, OCCUPANCY_MAX_SPOTS) about every 1s,
// returns the spot count, and each status[i] has .occupied and .changed_ms
// vision_calibrate() when the admin requests calibration (rotary long-press) ONLY when the lot is empty
// vision_cleanup() at shutdown
// vision reports occupied/empty. Deciding "parking lot is full" is up to integration
// combine spots with the blocked spots from local controls = full

// Setup (on whichever board runs SmartPark):
// 1. Camera device: run `v4l2-ctl --list-devices` use the /dev/video# listed under "C270"
// 2. Spot file: copy config/spots.txt next to the smartpark executable.
//    Format: one spot per line, "x y width height" in pixels (176x144 image)
// 3. Measuring spots: save a snapshot (vision_save_snapshot), open it in GIMP, read each spot's top-left corner + size.
//    Remeasure if camera the camera moves.
// 4. Start the program with the lot EMPTY: first frame becomes the empty lot reference.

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
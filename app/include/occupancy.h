/*
 * ENSC 351 - SmartPark
 * Author: Muhammad Maaz Anwar
 * 
 * Parking spot occupancy detection (no hardware)
 * Compares each spot to an empty lot reference image and reports whether it is occupied
 * and when it last changed.
 * 
 */

#ifndef OCCUPANCY_H
#define OCCUPANCY_H

#include "hal/frame.h"
#include <stdbool.h>

#define OCCUPANCY_MAX_SPOTS 10

typedef struct {
    int x;     // how many pixels from the left side the spot starts
    int y;     // how many pixels from the top the spot starts
    int width; // spot width in pixels
    int height;  // spot height in pixels
} SpotRect;

// what a caller gets back per spot
typedef struct {
    bool occupied;
    int64_t changed_ms; // time (ms) when the spot last changed state
} SpotStatus; 

// returns 0/-1, stores and resets all to empty. Fails if a spot is outside the frame, or there are too many.
int occupancy_init(const SpotRect spots[], int count, int frame_width, int frame_height);

// returns 0/-1, copies 'frame' as the empty-lot reference and resets debounce.
int occupancy_set_reference(const Frame *frame);

// returns 0/-1. compares every spot to the reference and debounces. Fails if no reference set.
int occupancy_update(const Frame *frame, int64_t now_ms);

// copies each spot's status into 'out', returns the number of spots or -1.
int occupancy_get(SpotStatus out[], int max);

#endif
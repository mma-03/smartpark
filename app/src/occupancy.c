/*
 * ENSC 351 - SmartPark
 * Author: Muhammad Maaz Anwar
 */

#include "occupancy.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define OCCUPANCY_SPOT_DIFF_THRESHOLD 25
#define OCCUPANCY_DEBOUNCE_COUNT 5

typedef struct {
    SpotRect rectangle;      // where this spot is in the image
    bool occupied;           // current state (debounced)
    int streak;              // readings in a row that disagree with bool occupied
    int64_t streak_start_ms; // time of first reading in that streak
    int64_t changed_ms;      // time the spot last changed states
} SpotTracker;

static SpotTracker s_trackers[OCCUPANCY_MAX_SPOTS];
static int s_spot_count;
static int s_frame_width;
static int s_frame_height;
static uint8_t s_reference_pixels[FRAME_WIDTH_PX * FRAME_HEIGHT_PX];
static bool s_has_reference;

static int spot_difference(const SpotRect * spot, const uint8_t *current_frame_pixels) {
    int sum = 0;
    for (int row = spot->y; row < spot->y + spot->height; row++) {
        for (int col = spot->x; col < spot->x + spot->width; col++) {
            int index = row * s_frame_width + col;
            int diff = abs(current_frame_pixels[index] - s_reference_pixels[index]);
            sum += diff;
        }
    }
    int pixel_count = spot->width * spot->height;
    int average = sum / pixel_count;
    return average;
}

int occupancy_init(const SpotRect spots[], int count, int frame_width, int frame_height){
    if (spots == NULL || 
        count < 1 || 
        count > OCCUPANCY_MAX_SPOTS || 
        frame_width <= 0 || 
        frame_width > FRAME_WIDTH_PX || 
        frame_height <= 0 || 
        frame_height > FRAME_HEIGHT_PX) {
        fprintf(stderr, "occupancy_init: out of range values\n");
        return -1;
    }

    for (int i = 0; i < count; i++) {
        if (spots[i].x < 0 || 
            spots[i].y < 0 ||
            spots[i].width <= 0 ||
            spots[i].height <= 0 ||
            spots[i].x + spots[i].width > frame_width ||
            spots[i].y + spots[i].height > frame_height) {
            fprintf(stderr, "occupancy_init: spot %d is outside the frame\n", i);
            return -1;
        } 
    }

    for (int i = 0; i < count; i++) {
        s_trackers[i].rectangle = spots[i];
        s_trackers[i].occupied = false;
        s_trackers[i].streak = 0;
        s_trackers[i].streak_start_ms = 0;
        s_trackers[i].changed_ms = 0;
    }

    s_spot_count = count;
    s_frame_width = frame_width;
    s_frame_height = frame_height;
    s_has_reference = false;

    return 0;
}

int occupancy_set_reference(const Frame *frame) {
    if (frame == NULL ||
        frame->pixels == NULL ||
        s_spot_count == 0 || // occupancy_init hasn't succeeded yet
        frame->height != s_frame_height||
        frame->width != s_frame_width) {
        fprintf(stderr, "occupancy_set_reference: invalid inputs\n");
        return -1;
    }

    size_t pixel_count = frame->height * frame->width;
    memcpy(s_reference_pixels, frame->pixels, pixel_count);

    for (int i = 0; i < s_spot_count; i++) {
        s_trackers[i].streak = 0;
        s_trackers[i].streak_start_ms = 0;
    }

    s_has_reference = true;
    return 0;
}

int occupancy_update(const Frame *frame, int64_t now_ms) {
    if (frame == NULL || 
        frame->pixels == NULL || 
        !s_has_reference || 
        s_frame_width != frame->width || 
        s_frame_height != frame->height) {
        fprintf(stderr, "occupancy_update: invalid inputs\n");
        return -1;
    }

    for (int i = 0; i < s_spot_count; i++) {
        bool reading_occupied = false;
        if (spot_difference(&s_trackers[i].rectangle, frame->pixels) > OCCUPANCY_SPOT_DIFF_THRESHOLD) {
            reading_occupied = true;
        }
        
        if (reading_occupied == s_trackers[i].occupied) {
            s_trackers[i].streak = 0;
        } else {
            if (s_trackers[i].streak == 0) {
                s_trackers[i].streak_start_ms = now_ms;
            }
            s_trackers[i].streak++;
            if (s_trackers[i].streak == OCCUPANCY_DEBOUNCE_COUNT) {
                s_trackers[i].occupied = reading_occupied;
                s_trackers[i].changed_ms = s_trackers[i].streak_start_ms;
                s_trackers[i].streak = 0;
            }
        }
    }

    return 0;
}

int occupancy_get(SpotStatus out[], int max) {
    if (out == NULL || s_spot_count == 0 || max < s_spot_count) {
        fprintf(stderr, "occupancy_get: invalid inputs\n");
        return -1;
    }

    for (int i = 0; i < s_spot_count; i++) {
        out[i].occupied = s_trackers[i].occupied;
        out[i].changed_ms = s_trackers[i].changed_ms;
    }

    return s_spot_count;
}
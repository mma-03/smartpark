/*
 * ENSC 351 - SmartPark
 * Author: Muhammad Maaz Anwar
 */

#include "vision.h"
#include "pgm.h"
#include "hal/camera.h"
#include <stdio.h>
#include <time.h>
#include <stdint.h>
#include <pthread.h>
#include <stdbool.h>
#include <string.h>

#define VISION_PERIOD_MS 150
#define MS_PER_S 1000
#define NS_PER_MS 1000000

static pthread_t s_thread;
static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;
static bool s_stop_requested;
static bool s_calibrate_requested;

// thread's working frame, the camera writes each new picture here
static uint8_t s_frame_pixels[FRAME_PIXELS];
static Frame s_frame = { .width = FRAME_WIDTH_PX, .height = FRAME_HEIGHT_PX, .pixels = s_frame_pixels};

// copy of the most recent frame (shared)
static uint8_t s_latest_pixels[FRAME_PIXELS];
static Frame s_latest = {.width = FRAME_WIDTH_PX, .height = FRAME_HEIGHT_PX, .pixels = s_latest_pixels};


static bool s_has_latest; // true once s_latest holds a real picture (shared)
static bool s_thread_running; // true once the thread has been started (init/cleanup)

static int load_spots(const char *path, SpotRect spots[], int max) {
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        perror("load_spots: fopen");
        return -1;
    }

    char line[128];      // holds one line at a time
    int count = 0;       // how many spots have been stored so far
    int line_number = 0; // which line of the file we're on 

    while (fgets(line, sizeof(line), file) != NULL) {
        line_number++;
        // skip comments and blanks
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') {
            continue;
        }
        if (count == max) {
            fprintf(stderr, "load_spots: spots exceeded max (%d)\n", max);
            fclose(file);
            return -1;
        }
        if (sscanf(line, "%d %d %d %d", &spots[count].x, &spots[count].y, &spots[count].width, &spots[count].height) != 4) {
            fprintf(stderr, "load_spots: error reading spot values, line number: %d\n", line_number);
            fclose(file);
            return -1;
        }
        count++;
    }
    fclose(file);
    if (count == 0) {
        fprintf(stderr, "load_spots: no spots in file\n");
        return -1;
    }
    return count;
}

static int64_t get_time_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * MS_PER_S + ts.tv_nsec / NS_PER_MS;
}

static void *vision_thread(void *arg) {
    (void)arg;

    while (true) {
        pthread_mutex_lock(&s_lock);
        bool stop_requested = s_stop_requested;
        pthread_mutex_unlock(&s_lock);
        if (stop_requested) {
            break;
        }

        if (camera_get_frame(&s_frame) == -1) {
            fprintf(stderr, "vision_thread: camera_get_frame() failed\n");
            struct timespec delay = { .tv_sec = 0, .tv_nsec = VISION_PERIOD_MS * NS_PER_MS};
            nanosleep(&delay, NULL);
            continue;
        }
        int64_t now = get_time_ms(); // note time right after the frame arrives

        pthread_mutex_lock(&s_lock);
        memcpy(s_latest_pixels, s_frame_pixels, (size_t)s_frame.width * s_frame.height);
        s_has_latest = true;
        if (s_calibrate_requested) {
            occupancy_set_reference(&s_frame);
            s_calibrate_requested = false;
        } else {
            occupancy_update(&s_frame, now);
        }
        pthread_mutex_unlock(&s_lock);

        struct timespec delay = { .tv_sec = 0, .tv_nsec = VISION_PERIOD_MS * NS_PER_MS};
        nanosleep(&delay, NULL);
    }
    return NULL;
}

int vision_init(const char *device_path, const char *spot_file) {
    if (device_path == NULL || spot_file == NULL) {
        fprintf(stderr, "vision_init: invalid inputs\n");
        return -1;
    }
    if (s_thread_running) {
        fprintf(stderr, "vision_init: already running\n");
        return -1;
    }

    SpotRect spots[OCCUPANCY_MAX_SPOTS];
    int count = load_spots(spot_file, spots, OCCUPANCY_MAX_SPOTS);
    if (count == -1) {
        return -1;
    }

    if (occupancy_init(spots, count, FRAME_WIDTH_PX, FRAME_HEIGHT_PX) == -1) {
        return -1;
    }

    if (camera_init(device_path, FRAME_WIDTH_PX, FRAME_HEIGHT_PX) == -1) {
        return -1;
    }

    s_stop_requested = false;
    s_calibrate_requested = true;
    s_has_latest = false;

    int result = pthread_create(&s_thread, NULL, vision_thread, NULL);
    if (result != 0) {
        fprintf(stderr, "vision_init: pthread_create: %s\n", strerror(result));
        camera_cleanup();
        return -1;
    }

    s_thread_running = true;
    printf("vision: running, %d spots\n", count);
    return 0;
}

int vision_get_spots(SpotStatus out[], int max) {
    pthread_mutex_lock(&s_lock);
    int count = occupancy_get(out, max); // copies each spot's status into caller's array
    pthread_mutex_unlock(&s_lock);
    return count;
}

void vision_calibrate(void){
    pthread_mutex_lock(&s_lock);
    s_calibrate_requested = true;
    pthread_mutex_unlock(&s_lock);
}

int vision_save_snapshot(const char *path) {
    if (path == NULL) {
        fprintf(stderr, "vision_save_snapshot: invalid path\n");
        return -1;
    }

    static uint8_t snapshot_pixels[FRAME_PIXELS];
    Frame snapshot = { .width = FRAME_WIDTH_PX, .height = FRAME_HEIGHT_PX, .pixels = snapshot_pixels};

    pthread_mutex_lock(&s_lock);
    if (!s_has_latest) {
        pthread_mutex_unlock(&s_lock);
        fprintf(stderr, "vision_save_snapshot: no frame yet\n");
        return -1;
    }
    memcpy(snapshot_pixels, s_latest_pixels, (size_t)s_latest.width * s_latest.height);
    snapshot.width = s_latest.width;
    snapshot.height = s_latest.height;
    pthread_mutex_unlock(&s_lock);
    return pgm_write(path, &snapshot);
}

void vision_cleanup(void) {
    if (!s_thread_running) {
        return;
    }
    pthread_mutex_lock(&s_lock);
    s_stop_requested = true;
    pthread_mutex_unlock(&s_lock);
    pthread_join(s_thread, NULL);
    s_thread_running = false;
    camera_cleanup();
}
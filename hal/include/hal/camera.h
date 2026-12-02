/*
 * ENSC 351 - SmartPark
 * Author: Muhammad Maaz Anwar
 * 
 * USB webcam capture using Linux V4L2 API
 * Opens the camera, streams 176x144 YUYV frames, and returns them as grayscale
 * 
 */

#ifndef CAMERA_H
#define CAMERA_H

#include "hal/frame.h"

// returns 0/-1, opens the camera, set YUYV at requested size, start streaming, discard warmup frames.
int camera_init(const char *device_path, int width, int height);

// returns 0/-1, wait for the next frame, and copy its brightness bytes into 'out'.
int camera_get_frame(Frame *out);

// stop streaming, release buffers, and close the device.
void camera_cleanup(void);

#endif
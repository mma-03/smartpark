/*
 * ENSC 351 - SmartPark
 * Author: Muhammad Maaz Anwar
 * 
 * Grayscale image type shared by all vision modules
 * Defines frame size (176x144) and the Frame struct
 * 
 */

#ifndef FRAME_H
#define FRAME_H

#include <stdint.h>

#define FRAME_WIDTH_PX 176
#define FRAME_HEIGHT_PX 144
#define FRAME_PIXELS (FRAME_WIDTH_PX * FRAME_HEIGHT_PX)

typedef struct {
    int width;
    int height;
    uint8_t *pixels;
} Frame;

#endif
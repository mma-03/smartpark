/*
 * ENSC 351 - SmartPark
 * Author: Muhammad Maaz Anwar
 * 
 * Reads and writes grayscale images as binary PGM files
 * used for camera snapshots and for testing detection
 * 
 */

#ifndef PGM_H
#define PGM_H

#include "hal/frame.h"

// returns 0/-1, writes the PGM header then the pixels to the file at 'path'
int pgm_write(const char *path, const Frame *frame);
// returns 0/-1, reads the file at 'path' into 'out'
int pgm_read(const char *path, Frame *out);

#endif
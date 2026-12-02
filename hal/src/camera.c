/*
 * ENSC 351 - SmartPark
 * Author: Muhammad Maaz Anwar
 */

#include "hal/camera.h"
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <stdbool.h>
#include <linux/videodev2.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <poll.h>

#define CAMERA_BUFFER_COUNT 4
#define CAMERA_TIMEOUT_MS 2000
#define CAMERA_WARMUP_FRAMES 30

typedef struct {
    void *start;    // where the buffer appears in memory
    size_t length;  // buffer size in bytes
} CameraBuffer;

static int s_fd = -1;
static int s_width;
static int s_height;
static int s_bytes_per_line;
static CameraBuffer s_buffers[CAMERA_BUFFER_COUNT];
static int s_buffer_count;
static bool s_is_streaming;

int camera_init(const char *device_path, int width, int height) {
    if (device_path == NULL || width <= 0 || height <= 0 || width * height > FRAME_WIDTH_PX * FRAME_HEIGHT_PX) {
        fprintf(stderr, "camera_init: invalid input\n");
        return -1;
    }

    s_fd = open(device_path, O_RDWR);
    if (s_fd == -1) {
        perror("camera_init: could not open device path");
        return -1;
    }

    struct v4l2_capability cap;
    memset(&cap, 0, sizeof(cap));

    if (ioctl(s_fd, VIDIOC_QUERYCAP, &cap) == -1) {
        perror("camera_init: VIDIOC_QUERYCAP");
        camera_cleanup();
        return -1;
    }

    printf("%s\n", (char *)cap.card);

    if ((V4L2_CAP_VIDEO_CAPTURE & cap.device_caps) == 0 || (V4L2_CAP_STREAMING & cap.device_caps) == 0) {
        fprintf(stderr, "camera_init: unsuitable device (%s)\n", (char *)cap.card);
        camera_cleanup();
        return -1;
    }

    struct v4l2_format fmt;
    memset(&fmt, 0, sizeof(fmt));
    fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    fmt.fmt.pix.width = width;
    fmt.fmt.pix.height = height;
    fmt.fmt.pix.pixelformat = V4L2_PIX_FMT_YUYV;
    fmt.fmt.pix.field = V4L2_FIELD_NONE;

    if (ioctl(s_fd, VIDIOC_S_FMT, &fmt) == -1) {
        perror("camera_init: VIDIOC_S_FMT");
        camera_cleanup();
        return -1;
    }

    if ((int)fmt.fmt.pix.width != width || 
        (int)fmt.fmt.pix.height != height || 
        fmt.fmt.pix.pixelformat != V4L2_PIX_FMT_YUYV) {
        fprintf(stderr, "camera_init: wanted %dx%d, got %dx%d\n", 
            width, height, (int)fmt.fmt.pix.width, (int)fmt.fmt.pix.height);
        camera_cleanup();
        return -1;
    }

    s_width = fmt.fmt.pix.width;
    s_height = fmt.fmt.pix.height;
    s_bytes_per_line = fmt.fmt.pix.bytesperline;

    struct v4l2_requestbuffers req;
    memset(&req, 0, sizeof(req));
    req.count = CAMERA_BUFFER_COUNT;
    req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    req.memory = V4L2_MEMORY_MMAP;

    if (ioctl(s_fd, VIDIOC_REQBUFS, &req) == -1) {
        perror("camera_init: VIDIOC_REQBUFS");
        camera_cleanup();
        return -1;
    }

    if (req.count < 2) {
        fprintf(stderr, "camera_init: only got %d buffers, need at least 2\n", (int)req.count);
        camera_cleanup();
        return -1;
    }

    if (req.count > CAMERA_BUFFER_COUNT) {
        req.count = CAMERA_BUFFER_COUNT;
    }

    s_buffer_count = req.count;

    for (int i = 0; i < s_buffer_count; i++) {
        struct v4l2_buffer buf;
        memset(&buf, 0, sizeof(buf));
        buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        buf.memory = V4L2_MEMORY_MMAP;
        buf.index = i;

        if (ioctl(s_fd, VIDIOC_QUERYBUF, &buf) == -1) {
            perror("camera_init: VIDIOC_QUERYBUF");
            camera_cleanup();
            return -1;
        }

        // mmap: make the driver's buffers appear in program memory as an array
        s_buffers[i].start = mmap(NULL, buf.length, PROT_READ | PROT_WRITE, MAP_SHARED, s_fd, buf.m.offset);
        if (s_buffers[i].start == MAP_FAILED) {
            s_buffers[i].start = NULL;
            perror("camera_init: mmap");
            camera_cleanup();
            return -1;
        }
        s_buffers[i].length = buf.length;
    }

    // Hand buffers to the driver
    for (int i = 0; i < s_buffer_count; i++) {
        struct v4l2_buffer buf;
        memset(&buf, 0, sizeof(buf));
        buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        buf.memory = V4L2_MEMORY_MMAP;
        buf.index = i;
        if (ioctl(s_fd, VIDIOC_QBUF, &buf) == -1) {
            perror("camera_init: VIDIOC_QBUF");
            camera_cleanup();
            return -1;
        }
    }

    // start the camera
    enum v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    if (ioctl(s_fd, VIDIOC_STREAMON, &type) == -1) {
        perror("camera_init: VIDIOC_STREAMON");
        camera_cleanup();
        return -1;
    }

    s_is_streaming = true;

    // store/discard warm-up frames
    static uint8_t warmup_pixels[FRAME_WIDTH_PX * FRAME_HEIGHT_PX];
    Frame warmup = { .pixels = warmup_pixels};
    for (int i = 0; i < CAMERA_WARMUP_FRAMES; i++) {
        if (camera_get_frame(&warmup) == -1) {
            fprintf(stderr, "camera_init: warm-up failed\n");
            camera_cleanup();
            return -1;
        }
    }
    printf("camera: ready, %dx%d YUYV\n", s_width, s_height);
    return 0;
}

int camera_get_frame(Frame *out){
    if (out == NULL || out->pixels == NULL || !s_is_streaming) {
        fprintf(stderr, "camera_get_frame: Invalid inputs\n");
        return -1;
    }

    struct pollfd pfd;
    pfd.fd = s_fd; // watch camera
    pfd.events = POLLIN;
    int ready = poll(&pfd, 1, CAMERA_TIMEOUT_MS);

    if (ready == 0) {
        fprintf(stderr, "camera_get_frame: timed out\n");
        return -1;
    }
    if (ready == -1) {
        perror("camera_get_frame: poll failed");
        return -1;
    }

    struct v4l2_buffer buf;
    memset(&buf, 0, sizeof(buf));
    buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    buf.memory = V4L2_MEMORY_MMAP;
    // dequeue buf
    if (ioctl(s_fd, VIDIOC_DQBUF, &buf) == -1) {
        perror("camera_get_frame: VIDIOC_DQBUF");
        return -1;
    } // writes into buf.index which buffer holds the new image

    const uint8_t *yuyv = s_buffers[buf.index].start;
    
    for (int row = 0; row < s_height; row++) {
        for (int col = 0; col < s_width; col++) {
            // copy each brightness byte (Y, even bytes), skip the color bytes (U V, odd bytes)
            // row * s_bytes_per_line + col * 2 = brightness of the pixel at (row, col)
            // row * s_width + col = written to frame (plain grayscale: 1 byte per pixel)
            out->pixels[row * s_width + col] = yuyv[row * s_bytes_per_line + col * 2]; 
        }
    }
    out->width = s_width;
    out->height = s_height;

    // requeue buf (hand it back to driver)
    if (ioctl(s_fd, VIDIOC_QBUF, &buf) == -1) {
        perror("camera_get_frame: VIDIOC_QBUF");
        return -1;
    }
    return 0;
}

void camera_cleanup(void){
    enum v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    if (s_is_streaming == true) {
        ioctl(s_fd, VIDIOC_STREAMOFF, &type);
        s_is_streaming = false;
    }
    for (int i = 0; i < s_buffer_count; i++) {
        if (s_buffers[i].start != NULL) {
            munmap(s_buffers[i].start, s_buffers[i].length);
            s_buffers[i].start = NULL;
        }
    }
    s_buffer_count = 0;
    if (s_fd != -1) {
        close(s_fd);
        s_fd = -1;
    }
}
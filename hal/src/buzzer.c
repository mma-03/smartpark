
/*
 * SmartPark active buzzer
 * GPIO22 - BeagleY-AI pin 15
 *
 * Beeps twice when the garage becomes full.
 */

#define _POSIX_C_SOURCE 200809L

#include "hal/buzzer.h"

#include <gpiod.h>
#include <stdio.h>
#include <stdint.h>
#include <time.h>

#define BUZZER_CHIP "/dev/gpiochip1"
#define BUZZER_LINE 41

#define BEEP_ON_MS 200
#define BEEP_GAP_MS 300

static struct gpiod_chip *chip = NULL;
static struct gpiod_line_request *request = NULL;

typedef enum {
    BUZZER_IDLE,
    BUZZER_FIRST_BEEP,
    BUZZER_GAP,
    BUZZER_SECOND_BEEP
} BuzzerState;

static BuzzerState state = BUZZER_IDLE;
static int wasFull = 0;
static int64_t stateStartMs = 0;

// Get monotonic time in milliseconds.
static int64_t currentTimeMs(void)
{
    struct timespec now;

    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        return -1;
    }

    return (int64_t)now.tv_sec * 1000
           + now.tv_nsec / 1000000;
}

// Initialize the GPIO with the buzzer off.
int Buzzer_init(void)
{
    if (request != NULL) {
        return 0;
    }

    chip = gpiod_chip_open(BUZZER_CHIP);

    if (chip == NULL) {
        perror("Buzzer: opening GPIO chip");
        return -1;
    }

    struct gpiod_line_settings *settings =
        gpiod_line_settings_new();

    struct gpiod_line_config *config =
        gpiod_line_config_new();

    if (settings == NULL || config == NULL) {
        fprintf(stderr, "Buzzer: allocation failed\n");
        gpiod_line_settings_free(settings);
        gpiod_line_config_free(config);
        Buzzer_cleanup();
        return -1;
    }

    int result = gpiod_line_settings_set_direction(
        settings, GPIOD_LINE_DIRECTION_OUTPUT
    );

    if (result == 0) {
        result = gpiod_line_settings_set_output_value(
            settings, GPIOD_LINE_VALUE_INACTIVE
        );
    }

    if (result == 0) {
        unsigned int line = BUZZER_LINE;

        result = gpiod_line_config_add_line_settings(
            config, &line, 1, settings
        );
    }

    if (result == 0) {
        request = gpiod_chip_request_lines(
            chip, NULL, config
        );
    }

    gpiod_line_settings_free(settings);
    gpiod_line_config_free(config);

    if (result != 0 || request == NULL) {
        perror("Buzzer: requesting GPIO line");
        Buzzer_cleanup();
        return -1;
    }

    state = BUZZER_IDLE;
    wasFull = 0;
    stateStartMs = 0;

    return 0;
}

// Set the buzzer output.
int Buzzer_set(int on)
{
    if (request == NULL) {
        return -1;
    }

    enum gpiod_line_value value =
        on ? GPIOD_LINE_VALUE_ACTIVE
           : GPIOD_LINE_VALUE_INACTIVE;

    if (gpiod_line_request_set_value(
            request, BUZZER_LINE, value) != 0) {
        perror("Buzzer: setting GPIO");
        return -1;
    }

    return 0;
}

// Check for a full garage and handle the beep sequence.
void Buzzer_update(int availableSpaces)
{
    if (request == NULL) {
        return;
    }

    // Unknown status or available parking cancels the warning.
    if (availableSpaces < 0 || availableSpaces > 0) {
        if (state != BUZZER_IDLE) {
            Buzzer_set(0);
            state = BUZZER_IDLE;
        }

        wasFull = 0;
        return;
    }

    int64_t now = currentTimeMs();

    if (now < 0) {
        Buzzer_set(0);
        state = BUZZER_IDLE;
        return;
    }

    // Start the warning only when the garage becomes full.
    if (!wasFull) {
        wasFull = 1;

        if (Buzzer_set(1) != 0) {
            return;
        }

        state = BUZZER_FIRST_BEEP;
        stateStartMs = now;
        return;
    }

    int64_t elapsed = now - stateStartMs;

    switch (state) {
        case BUZZER_FIRST_BEEP:
            if (elapsed >= BEEP_ON_MS) {
                Buzzer_set(0);
                state = BUZZER_GAP;
                stateStartMs = now;
            }
            break;

        case BUZZER_GAP:
            if (elapsed >= BEEP_GAP_MS) {
                if (Buzzer_set(1) != 0) {
                    state = BUZZER_IDLE;
                    break;
                }

                state = BUZZER_SECOND_BEEP;
                stateStartMs = now;
            }
            break;

        case BUZZER_SECOND_BEEP:
            if (elapsed >= BEEP_ON_MS) {
                Buzzer_set(0);
                state = BUZZER_IDLE;
            }
            break;

        case BUZZER_IDLE:
        default:
            // Garage is still full; don't beep again
            break;
    }
}

// Turn off the buzzer and release the GPIO
void Buzzer_cleanup(void)
{
    if (request != NULL) {
        Buzzer_set(0);
        gpiod_line_request_release(request);
        request = NULL;
    }

    if (chip != NULL) {
        gpiod_chip_close(chip);
        chip = NULL;
    }

    state = BUZZER_IDLE;
    wasFull = 0;
    stateStartMs = 0;
}

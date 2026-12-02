/*
 * ENSC 351 - SmartPark
 * Author: Muhammad Maaz Anwar
 */

#include "hal/led.h"
#include <gpiod.h>
#include <stdio.h>
#include <stdbool.h>

#define LED_MAX_CHIPS 8
#define LED_CONSUMER "smartpark-led"

// pin for each spot. Index = spot number (spot 0 = first line of spots.txt)
static const char *const LED_PIN_NAMES[LED_COUNT] = {
    "GPIO5", "GPIO6", "GPIO13", "GPIO19", "GPIO26", "GPIO23"
};

typedef struct {
    struct gpiod_chip *chip; // the GPIO controller this pin is on
    struct gpiod_line_request *request; // claim the pin
    unsigned int offset; // the pin's line number on that controller
} LedPin;

static LedPin s_leds[LED_COUNT]; // one per spot
static bool s_initialized; // true once Led_init succeeds

// find which controller has pin called name and fill chip and offset
static int find_pin (const char *name, LedPin *pin) {
    for (int i = 0; i < LED_MAX_CHIPS; i++) {
        char path[32];
        snprintf(path, sizeof(path), "/dev/gpiochip%d", i);
        struct gpiod_chip *chip = gpiod_chip_open(path);
        if (chip == NULL) {
            continue;
        }
        int offset = gpiod_chip_get_line_offset_from_name(chip, name);
        if (offset == -1) {
            gpiod_chip_close(chip);
            continue;
        }
        pin->chip = chip;
        pin->offset = offset;
        return 0;
    }
    fprintf(stderr, "led: pin %s not found\n", name);
    return -1;
}

static int claim_output(LedPin *pin) {
    struct gpiod_line_settings *settings = gpiod_line_settings_new();
    if (settings == NULL) {
        gpiod_line_settings_free(settings);
        return -1;
    }
    struct gpiod_line_config *line_config = gpiod_line_config_new();
    if (line_config == NULL) {
        gpiod_line_settings_free(settings);
        gpiod_line_config_free(line_config);
        return -1;
    }
    struct gpiod_request_config *request_config = gpiod_request_config_new();
    if (request_config == NULL) {
        gpiod_line_settings_free(settings);
        gpiod_line_config_free(line_config);
        gpiod_request_config_free(request_config);
        return -1;
    }

    gpiod_line_settings_set_direction(settings, GPIOD_LINE_DIRECTION_OUTPUT);
    gpiod_line_settings_set_output_value(settings, GPIOD_LINE_VALUE_INACTIVE); // starts off
    gpiod_line_config_add_line_settings(line_config, &pin->offset, 1, settings);
    gpiod_request_config_set_consumer(request_config, LED_CONSUMER);

    pin->request = gpiod_chip_request_lines(pin->chip, request_config, line_config);

    gpiod_line_settings_free(settings);
    gpiod_line_config_free(line_config);
    gpiod_request_config_free(request_config);

    if (pin->request == NULL) {
        perror("led: request line");
        return -1;
    }

    return 0;
}

int Led_init(void){
    if (s_initialized) {
        return 0;
    }
    for (int i = 0; i < LED_COUNT; i++) {
        if (find_pin(LED_PIN_NAMES[i], &s_leds[i]) == -1){
            Led_cleanup();
            return -1;
        }
        if (claim_output(&s_leds[i])== -1) {
            Led_cleanup();
            return -1;
        }
    }
    s_initialized = true;
    return 0;
}

int Led_set(int spot, bool on){
    if (!s_initialized || spot < 0 || spot >= LED_COUNT) {
        return -1;
    }
    enum gpiod_line_value value = on ? GPIOD_LINE_VALUE_ACTIVE : GPIOD_LINE_VALUE_INACTIVE;
    if (gpiod_line_request_set_value(s_leds[spot].request, s_leds[spot].offset, value) == -1) {
        perror("led: set value");
        return -1;
    }
    return 0;
}

void Led_cleanup(void){
    for (int i = 0; i < LED_COUNT; i++) {
        if (s_leds[i].request != NULL) {
            gpiod_line_request_set_value(s_leds[i].request, s_leds[i].offset, GPIOD_LINE_VALUE_INACTIVE);
            gpiod_line_request_release(s_leds[i].request);
            s_leds[i].request = NULL;
        }
        if (s_leds[i].chip != NULL) {
            gpiod_chip_close(s_leds[i].chip);
            s_leds[i].chip = NULL;
        }
    }
    s_initialized = false;
}
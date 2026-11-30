
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <time.h>

#include "hal/buzzer.h"

static void sleepMs(long ms)
{
    struct timespec delay = {
        .tv_sec = ms / 1000,
        .tv_nsec = (ms % 1000) * 1000000L
    };

    nanosleep(&delay, NULL);
}

// Repeatedly update the buzzer for the given duration
static void testAvailability(int available, int durationMs)
{
    for (int elapsed = 0; elapsed < durationMs; elapsed += 20) {
        Buzzer_update(available);
        sleepMs(20);
    }
}

int main(void)
{
    if (Buzzer_init() != 0) {
        return 1;
    }

    printf("Test 1: 3 spaces available. No beep.\n");
    testAvailability(3, 2000);

    printf("Test 2: Garage FULL. Expect 2 beeps.\n");
    testAvailability(0, 2000);

    printf("Test 3: Still full. Expect silence.\n");
    testAvailability(0, 2000);

    printf("Test 4: 1 space available. No beep.\n");
    testAvailability(1, 1000);

    printf("Test 5: Full again. Expect 2 more beeps.\n");
    testAvailability(0, 2000);

    Buzzer_cleanup();

    printf("All tests finished.\n");
    return 0;
}

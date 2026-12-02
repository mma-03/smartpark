
/*
 * ENSC 351 - SmartPark
 * Author: Laxmi Unnithan
 *
 * UDP communication between the SmartPark application
 * and the Node.js webpage.
 */

#ifndef UDP_SERVER_H
#define UDP_SERVER_H

#include <stdbool.h>
#include <stdint.h>

#define UDP_PORT 12345
#define NUM_PARKING_SPACES 6
#define MAX_RECENT_EVENTS 10
#define MAX_EVENT_LENGTH 128

// Current information sent to the webpage.
typedef struct {
    int entryCount;
    int exitCount;
    // Parking space currently selected by the rotary encoder
    int selectedSpace;

    bool entryPresent;
    bool exitPresent;

    bool occupancyValid;
    bool occupied[NUM_PARKING_SPACES];
    bool unavailable[NUM_PARKING_SPACES];

    int64_t parkingDurationMs[NUM_PARKING_SPACES];

    bool automaticMode;
    bool gateOpen;
    bool gateStateKnown;

    int eventCount;
    char events[MAX_RECENT_EVENTS][MAX_EVENT_LENGTH];
} SmartParkStatus;

// Commands received from the webpage.
typedef enum {
    UDP_COMMAND_NONE,
    UDP_COMMAND_MODE_MANUAL,
    UDP_COMMAND_MODE_AUTOMATIC,
    UDP_COMMAND_GATE_OPEN,
    UDP_COMMAND_GATE_CLOSE,
    UDP_COMMAND_BLOCK_SPACE,
    UDP_COMMAND_UNBLOCK_SPACE
} UdpCommandType;

typedef struct {
    UdpCommandType type;
    int spaceNumber;
} UdpCommand;

// Start the UDP server.
int UdpServer_init(void);

// Receive requests and send replies.
// Returns true when a valid control command is received.
bool UdpServer_poll(const SmartParkStatus *status,
                    UdpCommand *command);

// Close the UDP socket.
void UdpServer_cleanup(void);

#endif

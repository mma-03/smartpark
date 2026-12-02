
/*
 * ENSC 351 - SmartPark
 * Author: Laxmi Unnithan
 *
 * UDP communication with the SmartPark Node.js server.
 * Uses the Assignment 3 UDP socket approach.
 */

#define _POSIX_C_SOURCE 200809L

#include "udp_server.h"

#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <stdarg.h>
#include <inttypes.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define UDP_BUFFER_SIZE 4096
#define UDP_COMMAND_SIZE 256

static int udpSocket = -1;

// Append formatted data without overflowing the reply buffer.
static void appendReply(char *reply, size_t capacity,
                        size_t *used, const char *format, ...)
{
    if (*used >= capacity) {
        return;
    }

    va_list args;
    va_start(args, format);

    int written = vsnprintf(reply + *used,
                            capacity - *used,
                            format, args);

    va_end(args);

    if (written < 0) {
        return;
    }

    if ((size_t)written >= capacity - *used) {
        *used = capacity;
    } else {
        *used += (size_t)written;
    }
}

// Copy event text without UDP field separators.
static void copyEvent(char *destination,
                      const char *source,
                      size_t capacity)
{
    if (capacity == 0) {
        return;
    }

    size_t i = 0;

    while (i < capacity - 1 && source[i] != '\0') {
        char character = source[i];

        if (character == ';' || character == '=' ||
            character == '\n' || character == '\r') {
            character = ' ';
        }

        destination[i] = character;
        i++;
    }

    destination[i] = '\0';
}

// Convert the current parking status into a UDP message.
static void buildStatusReply(const SmartParkStatus *status,
                             char *reply, size_t capacity)
{
    size_t used = 0;
    unsigned int occupiedMask = 0;
    unsigned int blockedMask = 0;
    int availableCount = 0;
    int occupiedCount = 0;
    int blockedCount = 0;

    for (int i = 0; i < NUM_PARKING_SPACES; i++) {
        if (status->occupied[i]) {
            occupiedMask |= (1u << i);
        }

        if (status->unavailable[i]) {
            blockedMask |= (1u << i);
            blockedCount++;
        } else if (status->occupancyValid) {
            if (status->occupied[i]) {
                occupiedCount++;
            } else {
                availableCount++;
            }
        }
    }

    const char *gateState = "UNKNOWN";

    if (status->gateStateKnown) {
        gateState = status->gateOpen ? "OPEN" : "CLOSED";
    }

    appendReply(reply, capacity, &used,
        "space_count=%d;"
        "selected_space=%d;"//include rotary encoder selection in the webpage status
        "entry_count=%d;"
        "exit_count=%d;"
        "entry_present=%d;"
        "exit_present=%d;"
        "occupancy_valid=%d;"
        "occupied_mask=%u;"
        "blocked_mask=%u;"
        "available_count=%d;"
        "occupied_count=%d;"
        "blocked_count=%d;"
        "mode=%s;"
        "gate_state=%s;",
        NUM_PARKING_SPACES,
        status->selectedSpace,//Current parking space selected by the rotary encoder
        status->entryCount,
        status->exitCount,
        status->entryPresent ? 1 : 0,
        status->exitPresent ? 1 : 0,
        status->occupancyValid ? 1 : 0,
        occupiedMask,
        blockedMask,
        availableCount,
        occupiedCount,
        blockedCount,
        status->automaticMode ? "AUTOMATIC" : "MANUAL",
        gateState
    );

    // Add parking duration for each of the six spaces.
    for (int i = 0; i < NUM_PARKING_SPACES; i++) {
        int64_t duration = status->parkingDurationMs[i];

        if (!status->occupancyValid ||
            !status->occupied[i] ||
            duration < 0) {
            duration = 0;
        }

        appendReply(reply, capacity, &used,
                    "duration%d=%" PRId64 ";",
                    i + 1, duration);
    }

    // Add recent garage events.
    int count = status->eventCount;

    if (count < 0) {
        count = 0;
    }

    if (count > MAX_RECENT_EVENTS) {
        count = MAX_RECENT_EVENTS;
    }

    appendReply(reply, capacity, &used,
                "event_count=%d;", count);

    for (int i = 0; i < count; i++) {
        char event[MAX_EVENT_LENGTH];

        copyEvent(event, status->events[i],
                  sizeof(event));

        appendReply(reply, capacity, &used,
                    "event%d=%s;", i + 1, event);
    }
}

// Initialize and bind the UDP socket.
int UdpServer_init(void)
{
    if (udpSocket >= 0) {
        return 0;
    }

    udpSocket = socket(AF_INET, SOCK_DGRAM, 0);

    if (udpSocket < 0) {
        perror("UDP socket");
        return -1;
    }

    struct sockaddr_in address;
    memset(&address, 0, sizeof(address));

    address.sin_family = AF_INET;
    address.sin_port = htons(UDP_PORT);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    if (bind(udpSocket,
             (struct sockaddr *)&address,
             sizeof(address)) < 0) {
        perror("UDP bind");

        close(udpSocket);
        udpSocket = -1;
        return -1;
    }

    // Make the socket non-blocking.
    int flags = fcntl(udpSocket, F_GETFL, 0);

    if (flags < 0 ||
        fcntl(udpSocket, F_SETFL,
              flags | O_NONBLOCK) < 0) {
        perror("UDP fcntl");

        close(udpSocket);
        udpSocket = -1;
        return -1;
    }

    printf("SmartPark UDP listening on port %d\n",
           UDP_PORT);

    return 0;
}

// Receive commands from the Node.js webpage.
bool UdpServer_poll(const SmartParkStatus *status,
                    UdpCommand *command)
{
    if (command != NULL) {
        command->type = UDP_COMMAND_NONE;
        command->spaceNumber = 0;
    }

    if (udpSocket < 0 ||
        status == NULL ||
        command == NULL) {
        return false;
    }

    char buffer[UDP_COMMAND_SIZE];

    struct sockaddr_in clientAddress;
    socklen_t clientLength = sizeof(clientAddress);

    ssize_t bytes = recvfrom(
        udpSocket,
        buffer,
        sizeof(buffer) - 1,
        0,
        (struct sockaddr *)&clientAddress,
        &clientLength
    );

    if (bytes < 0) {
        if (errno != EAGAIN &&
            errno != EWOULDBLOCK &&
            errno != EINTR) {
            perror("UDP recvfrom");
        }

        return false;
    }

    buffer[bytes] = '\0';

    char reply[UDP_BUFFER_SIZE] = {0};
    bool hasCommand = false;

    printf("UDP received: %s\n", buffer);

    if (strcmp(buffer, "status") == 0) {
        buildStatusReply(status, reply, sizeof(reply));
    }
    else if (strcmp(buffer, "mode manual") == 0) {
        command->type = UDP_COMMAND_MODE_MANUAL;
        hasCommand = true;
    }
    else if (strcmp(buffer, "mode automatic") == 0) {
        command->type = UDP_COMMAND_MODE_AUTOMATIC;
        hasCommand = true;
    }
    else if (strcmp(buffer, "gate open") == 0) {
        command->type = UDP_COMMAND_GATE_OPEN;
        hasCommand = true;
    }
    else if (strcmp(buffer, "gate close") == 0) {
        command->type = UDP_COMMAND_GATE_CLOSE;
        hasCommand = true;
    }
    else {
        int spaceNumber;
        int consumed = 0;

        if (sscanf(buffer, "block %d %n",
                   &spaceNumber, &consumed) == 1 &&
            buffer[consumed] == '\0' &&
            spaceNumber >= 1 &&
            spaceNumber <= NUM_PARKING_SPACES) {

            command->type = UDP_COMMAND_BLOCK_SPACE;
            command->spaceNumber = spaceNumber;
            hasCommand = true;
        }
        else {
            consumed = 0;

            if (sscanf(buffer, "unblock %d %n",
                       &spaceNumber, &consumed) == 1 &&
                buffer[consumed] == '\0' &&
                spaceNumber >= 1 &&
                spaceNumber <= NUM_PARKING_SPACES) {

                command->type = UDP_COMMAND_UNBLOCK_SPACE;
                command->spaceNumber = spaceNumber;
                hasCommand = true;
            }
        }
    }

    if (hasCommand) {
        // Main.c will apply the command after this call.
        snprintf(reply, sizeof(reply), "QUEUED");
    }
    else if (reply[0] == '\0') {
        snprintf(reply, sizeof(reply),
                 "ERROR: Invalid command");
    }

    // Reply to the Node.js UDP client.
    if (sendto(udpSocket,
               reply,
               strlen(reply),
               0,
               (struct sockaddr *)&clientAddress,
               clientLength) < 0) {
        perror("UDP sendto");
    }

    return hasCommand;
}

// Release the UDP socket at shutdown.
void UdpServer_cleanup(void)
{
    if (udpSocket >= 0) {
        close(udpSocket);
        udpSocket = -1;
    }
}


"use strict";

/*
 * ENSC 351 - SmartPark
 *
 * Client-side webpage communication.
 * Receives parking information from the SmartPark
 * C application through the Node.js Socket.IO server.
 */

var socket = io.connect();

var totalSpaces = 6;
var selectedSpace = 1;
// Store the last parking space selected by the rotary encoder
var lastRotarySelection = null;

var statusPending = false;
var statusTimeout = null;
var hideErrorTimeout = null;
var connectedToApplication = false;

$(document).ready(function() {
    setupServerMessageHandlers();
    setupParkingSpaces();
    setupButtons();

    // Request the latest parking status every second.
    window.setInterval(function() {
        requestStatus();
    }, 1000);

    requestStatus();
});
// Update the webpage selection when the rotary encoder moves
function updateRotarySelection(status) {

    var rotarySpace = getNumber(status.selected_space, 0);

    // Ignore invalid parking space numbers
    if (!Number.isInteger(rotarySpace) ||
        rotarySpace < 1 ||
        rotarySpace > totalSpaces) {
        return;
    }

    // Only update the selection when the rotary value changes
    if (rotarySpace !== lastRotarySelection) {

        lastRotarySelection = rotarySpace;
        selectedSpace = rotarySpace;

        // Update the displayed selected parking space
        $('#selectedSpace').text(selectedSpace);

        // Remove the old highlight and highlight the new space
        $('.parkingSpace').removeClass('selected');
        $('#space' + selectedSpace).addClass('selected');
    }
}

// Set up all six clickable parking spaces.
function setupParkingSpaces() {
    for (var i = 1; i <= totalSpaces; i++) {
        (function(spaceNumber) {
            $('#space' + spaceNumber).click(function() {
                selectedSpace = spaceNumber;

                $('#selectedSpace').text(spaceNumber);

                $('.parkingSpace').removeClass('selected');
                $(this).addClass('selected');
            });
        })(i);
    }

    $('#space1').addClass('selected');
    $('#selectedSpace').text(selectedSpace);
}


// Set up administrator controls.
function setupButtons() {
    $('#gateOpen').click(function() {
        sendCommandToServer('gate', 'open');
    });

    $('#gateClose').click(function() {
        sendCommandToServer('gate', 'close');
    });

    $('#blockSpace').click(function() {
        sendCommandToServer('block', selectedSpace);
    });

    $('#unblockSpace').click(function() {
        sendCommandToServer('unblock', selectedSpace);
    });
}


// Request parking status without overlapping requests.
function requestStatus() {
    if (!socket.connected || statusPending) {
        return;
    }

    statusPending = true;

    // Allow time for the server's UDP response.
    statusTimeout = window.setTimeout(function() {
        statusPending = false;
        statusTimeout = null;

        showConnectionError(
            "No response from SmartPark application."
        );
    }, 2500);

    socket.emit('status');
}


// Clear pending status request.
function clearStatusTimeout() {
    window.clearTimeout(statusTimeout);
    statusTimeout = null;
    statusPending = false;
}


// Send a command to the Node.js server.
function sendCommandToServer(command, value) {
    if (!socket.connected) {
        showConnectionError("Web server disconnected.");
        return;
    }

    socket.emit(command, value);
}


// Convert the UDP status reply into key-value pairs
function parseStatus(message) {
    var status = {};

    var parts = String(message).split(';');

    for (var i = 0; i < parts.length; i++) {
        var separator = parts[i].indexOf('=');

        if (separator > 0) {
            var key = parts[i].substring(0, separator);
            var value = parts[i].substring(separator + 1);

            status[key.trim()] = value.trim();
        }
    }

    return status;
}


// Get a valid numeric field from the UDP reply.
function getNumber(value, fallback) {
    if (value === undefined ||
        value === null ||
        value === '') {
        return fallback;
    }

    var number = Number(value);

    return Number.isFinite(number) ? number : fallback;
}


// Format milliseconds as a parking duration.
function formatDuration(milliseconds) {
    var ms = getNumber(milliseconds, -1);

    if (ms < 0) {
        return '--';
    }

    var seconds = Math.floor(ms / 1000);

    var hours = Math.floor(seconds / 3600);
    var minutes = Math.floor((seconds % 3600) / 60);
    var remainingSeconds = seconds % 60;

    var hh = String(hours).padStart(2, '0');
    var mm = String(minutes).padStart(2, '0');
    var ss = String(remainingSeconds).padStart(2, '0');

    return hh + ':' + mm + ':' + ss;
}


// Update all parking-space colours and labels
function updateParkingSpaces(status) {
    var spaceCount = getNumber(status.space_count, 0);

    var occupiedMask = getNumber(status.occupied_mask, 0);
    var blockedMask = getNumber(status.blocked_mask, 0);

    var cameraReady = status.occupancy_valid === '1';

    var availableCount = 0;
    var occupiedCount = 0;
    var blockedCount = 0;

    for (var i = 1; i <= totalSpaces; i++) {
        var space = $('#space' + i);
        var label = $('#spaceStatus' + i);

        var blocked = (blockedMask & (1 << (i - 1))) !== 0;
        var occupied = (occupiedMask & (1 << (i - 1))) !== 0;

        var supported = i <= spaceCount;

        space.removeClass(
            'available occupied unavailable unknown'
        );

        if (blocked && supported) {
            space.addClass('unavailable');
            label.text('Unavailable');
            blockedCount++;
        }
        else if (!supported || !cameraReady) {
            space.addClass('unknown');
            label.text('Unknown');
        }
        else if (occupied) {
            space.addClass('occupied');
            label.text('Occupied');
            occupiedCount++;
        }
        else {
            space.addClass('available');
            label.text('Available');
            availableCount++;
        }

        // Display parking duration only for a known,
        // currently occupied space.
        var durationElement = $('#duration' + i);

        if (supported && cameraReady && occupied) {
            durationElement.text(
                formatDuration(status['duration' + i])
            );
        }
        else if (supported && cameraReady && !blocked) {
            durationElement.text('00:00:00');
        }
        else {
            durationElement.text('--');
        }
    }

    $('#blocked').text(blockedCount);

    $('#available').text(
        cameraReady ? availableCount : 'Unknown'
    );

    $('#occupied').text(
        cameraReady ? occupiedCount : 'Unknown'
    );

    // Disable controls for unsupported spaces.
    var spaceSupported = selectedSpace <= spaceCount;

    $('#blockSpace').prop('disabled', !spaceSupported);
    $('#unblockSpace').prop('disabled', !spaceSupported);

    return cameraReady;
}


// Update gate state using the C application's report.
function updateGateStatus(status) {
    var gateState = status.gate_state || 'UNKNOWN';

    if (gateState === 'OPEN') {
        $('#gateStatus').text('Open');
    }
    else if (gateState === 'CLOSED') {
        $('#gateStatus').text('Closed');
    }
    else {
        $('#gateStatus').text('Unknown');
    }
}


// Display up to ten recent events.
function updateRecentEvents(status) {
    var eventCount = getNumber(status.event_count, 0);

    eventCount = Math.max(
        0,
        Math.min(eventCount, 10)
    );

    var container = $('#recentEvents');

    container.empty();

    if (eventCount === 0) {
        container.text('No recent events.');
        return;
    }

    for (var i = 1; i <= eventCount; i++) {
        var eventText = status['event' + i];

        if (eventText) {
            // Use text(), not HTML, for safe display.
            $('<div>')
                .addClass('recentEvent')
                .text(eventText)
                .appendTo(container);
        }
    }
}


// Update the complete dashboard.
function updateDashboard(status) {
    // Total garage capacity.
    $('#totalCapacity').text(totalSpaces);

    // Synchronize the webpage selection with the rotary encoder
    updateRotarySelection(status);

    updateParkingSpaces(status);
    updateGateStatus(status);
    updateRecentEvents(status);

    // Optional elements are updated if present
    $('#entryCount').text(
        getNumber(status.entry_count, 0)
    );

    $('#exitCount').text(
        getNumber(status.exit_count, 0)
    );

    $('#currentMode').text(status.mode || '--');

    $('#status').text('SmartPark connected');

    connectedToApplication = true;
    clearConnectionError();
}


// Set unavailable status when the C application is offline.
function showDisconnectedStatus() {
    connectedToApplication = false;

    $('#status').text('SmartPark disconnected');

    $('#available').text('Unknown');
    $('#occupied').text('Unknown');
    $('#blocked').text('Unknown');

    $('#gateStatus').text('Unknown');

    for (var i = 1; i <= totalSpaces; i++) {
        $('#space' + i)
            .removeClass(
                'available occupied unavailable unknown'
            )
            .addClass('unknown');

        $('#spaceStatus' + i).text('Unknown');
        $('#duration' + i).text('--');
    }

    $('#blockSpace').prop('disabled', true);
    $('#unblockSpace').prop('disabled', true);

    $('#recentEvents').text('Waiting for SmartPark data.');
}


// Handle messages from the server.
function setupServerMessageHandlers() {
    $('#error-box').hide();

    showDisconnectedStatus();

    socket.on('connect', function() {
        console.log('Connected to SmartPark Node.js server.');
        requestStatus();
    });

    socket.on('disconnect', function() {
        clearStatusTimeout();
        showDisconnectedStatus();
        showConnectionError('Web server disconnected.');
    });

    socket.on('status-reply', function(message) {
        console.log('Status reply: ' + message);

        clearStatusTimeout();

        var status = parseStatus(message);

        // Only accept a valid SmartPark status reply.
        if (status.space_count === undefined ||
            status.occupancy_valid === undefined) {
            showDisconnectedStatus();
            showConnectionError('Invalid SmartPark status reply.');
            return;
        }

        updateDashboard(status);
    });

    socket.on('gate-reply', function(message) {
        console.log('Gate command reply: ' + message);
        requestStatus();
    });

    socket.on('block-reply', function(message) {
        console.log('Block command reply: ' + message);
        requestStatus();
    });

    socket.on('unblock-reply', function(message) {
        console.log('Unblock command reply: ' + message);
        requestStatus();
    });

    socket.on('mode-reply', function(message) {
        console.log('Mode command reply: ' + message);
        requestStatus();
    });

    socket.on('smartpark-error', function(message) {
        clearStatusTimeout();

        showDisconnectedStatus();
        showConnectionError(message);
    });
}


// Show communication errors.
function showConnectionError(message) {
    console.log('SmartPark error: ' + message);

    showDisconnectedStatus();

    $('#error-text').text(message);
    $('#error-box').show();

    window.clearTimeout(hideErrorTimeout);

    hideErrorTimeout = window.setTimeout(function() {
        $('#error-box').hide();
    }, 5000);
}


// Clear the error display after successful communication.
function clearConnectionError() {
    window.clearTimeout(hideErrorTimeout);
    $('#error-box').hide();
    $('#error-text').text('');
}

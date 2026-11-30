
"use strict";

/*
 * ENSC 351 - SmartPark
 * Node.js communication between the webpage
 * and SmartPark C application using UDP.
 */

var fs = require('fs');
var socketio = require('socket.io');
var dgram = require('dgram');

var io;

exports.listen = function(server) {
    io = socketio.listen(server);

    io.sockets.on('connection', function(socket) {
        handleCommand(socket);
    });
};

function handleCommand(socket) {
    console.log("Setting up socket handlers.");

    socket.on('read-uptime', function() {
        readAndSendFile(socket, '/proc/uptime', 'uptime-reply');
    });

    socket.on('status', function() {
        relayToLocalPort(socket, "status", "status-reply");
    });

    socket.on('mode', function(mode) {
        console.log("Got mode command: " + mode);
        relayToLocalPort(socket, "mode " + mode, "mode-reply");
    });

    socket.on('gate', function(action) {
        console.log("Got gate command: " + action);
        relayToLocalPort(socket, "gate " + action, "gate-reply");
    });

    socket.on('block', function(spaceNumber) {
        console.log("Got block command: " + spaceNumber);
        relayToLocalPort(socket, "block " + spaceNumber, "block-reply");
    });

    socket.on('unblock', function(spaceNumber) {
        console.log("Got unblock command: " + spaceNumber);
        relayToLocalPort(socket, "unblock " + spaceNumber, "unblock-reply");
    });
}

function readAndSendFile(socket, absPath, commandString) {
    fs.readFile(absPath, function(err, fileData) {
        if (err) {
            socket.emit("smartpark-error",
                "ERROR: Unable to read file " + absPath);
            return;
        }

        if (fileData.length > 0) {
            socket.emit(commandString, fileData.toString('utf8'));
        }
    });
}

function relayToLocalPort(socket, data, replyCommandName) {
    console.log("Relaying to SmartPark: " + data);

    var PORT = 12345;
    var HOST = '127.0.0.1';

    var buffer = Buffer.from(data, 'utf8');
    var client = dgram.createSocket('udp4');

    var finished = false;

    // Close the UDP socket after receiving a reply or error.
    function finish(errorMessage, reply) {
        if (finished) {
            return;
        }

        finished = true;
        clearTimeout(errorTimer);
        client.close();

        if (errorMessage) {
            console.log(errorMessage);
            socket.emit("smartpark-error", errorMessage);
        } else {
            socket.emit(replyCommandName, reply);
        }
    }

    // Report an error if the C application does not respond.
    var errorTimer = setTimeout(function() {
        finish("SERVER ERROR: No response from SmartPark application. Is it running?");
    }, 1000);

    client.on('message', function(message, remote) {
        var reply = message.toString('utf8');

        console.log("UDP reply from " +
                    remote.address + ":" + remote.port +
                    " - " + reply);

        finish(null, reply);
    });

    client.on('error', function(err) {
        finish("UDP ERROR: " + err.message);
    });

    client.send(buffer, PORT, HOST, function(err) {
        if (err) {
            finish("UDP SEND ERROR: " + err.message);
        } else {
            console.log("UDP message sent to " + HOST + ":" + PORT);
        }
    });
}

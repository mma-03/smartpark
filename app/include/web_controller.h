
/*
 * ENSC 351 - SmartPark
 * Author: Laxmi Unnithan
 *
 * Connects the SmartPark hardware and application modules
 * to the UDP webpage interface.
 */

#ifndef WEB_CONTROLLER_H
#define WEB_CONTROLLER_H

// Initialize the web controller and its required modules
// cameraDevice is the Linux webcam device
// spotFile contains the parking space coordinates
int WebController_init(const char *cameraDevice,
                       const char *spotFile);

// Read hardware, update parking information,
// and process commands received from the webpage.
void WebController_update(void);

// Stop the modules and release their resources.
void WebController_cleanup(void);

#endif

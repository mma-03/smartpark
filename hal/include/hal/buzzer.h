
#ifndef HAL_BUZZER_H
#define HAL_BUZZER_H

// Initialize the buzzer GPIO, initially off
int Buzzer_init(void);

// Turn the buzzer on or off.
int Buzzer_set(int on);

// Update the full-garage warning
// Call repeatedly with the number of available spaces
// Pass -1 when occupancy is unknown
void Buzzer_update(int availableSpaces);

// Release the GPIO.
void Buzzer_cleanup(void);

#endif

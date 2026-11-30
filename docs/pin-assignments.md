# SmartPark Hardware Pin Assignments

## GPIO and PWM

| Component | GPIO | Physical Pin | Chip | Line |
| --- | --- | --- | --- | --- |
| Rotary A | GPIO16 | 36 | gpiochip2 | 7 |
| Rotary B | GPIO20 | 38 | gpiochip2 | 10 |
| Rotary SW | GPIO18 | 12 | gpiochip2 | 11 |
| Entrance IR | GPIO17 | 11 | gpiochip2 | 8 |
| Exit IR | GPIO27 | 13 | gpiochip1 | 33 |
| Servo PWM | GPIO12 | 32 | PWM | N/A |
| Buzzer | GPIO22 | 15 | gpiochip1 | 41 |


## MCP3208 ADC

| Component | ADC Channel |
| --- | --- |
| Joystick X | CH0 |
| Joystick Y | CH1 |

## Servo Configuration

- PWM frequency: 50 Hz
- PWM period: 20000000 ns
- Closed pulse width: 1000000 ns
- Open pulse width: 2000000 ns
- External 5 V power supply
- Common ground with BeagleY-AI

## Other Hardware

- Camera: USB
- Audio: USB audio interface, if used
- LED GPIO assignments: to be confirmed

## Notes

Rotary channel B was moved from GPIO17 to GPIO20
to avoid a conflict with the entrance IR sensor.

Confirm new GPIO assignments before connecting
additional hardware.

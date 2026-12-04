
# Arduino-Based Precision Motion Controller
## Technical Project Report

**Author:** Michelle Cowling  
**Program:** Engineering Physics, University of British Columbia  
**Date:** December 2026  

## 1. Introduction

I started this project to gain practical experience in embedded
systems and learn how a microcontroller can be used to control
the position of a stepper motor.

As a second-year Engineering Physics student, I have experience
with programming, electrical circuits, feedback control, and
laboratory instrumentation. However, I wanted to better understand
how these concepts could be combined into a complete embedded system.

I chose a stepper motor positioning controller because of its
applications in optical alignment, automated laboratory equipment,
and precision motion systems.

The project was developed using Wokwi, which allowed me to simulate
the circuit, test the firmware, and analyze digital signals without
access to physical hardware.

## 2. Project Objectives

My main goals for this project were to:

- Learn how to interface an Arduino with a stepper motor driver.
- Control motor speed, direction, and position.
- Implement a homing sequence using a limit switch.
- Control the motor through serial commands.
- Allow the controller to respond to commands while moving.
- Detect invalid inputs and abnormal operating conditions.
- Use a virtual logic analyzer to test signal timing.
- Analyze experimental data using Python.

I developed the project in stages, testing each feature before
moving on to the next.

## 3. Circuit Design

![Simulated circuit](../media/circuit.png)

### Components

| Component | Purpose |
|---|---|
| Arduino Uno | Runs the control firmware |
| A4988 driver | Controls the stepper motor |
| Bipolar stepper motor | Provides rotational movement |
| Pushbutton | Simulates a home limit switch |
| Logic analyzer | Records digital signals for testing |

### Pin Connections

| Arduino Pin | Connection |
|---|---|
| D2 | Home switch |
| D3 | STEP |
| D4 | DIR |
| D5 | ENABLE |

The A4988 was useful for this project because the Arduino only
needs to generate STEP and DIR signals to control motor movement,
rather than directly controlling the motor windings.

The STEP signal determines how many steps the motor takes,
while the DIR signal determines the direction of rotation.

I configured the driver for full-step operation using a motor
with 200 steps per revolution.

The pushbutton uses the Arduino's internal pull-up resistor.
This means the input reads HIGH when the button is released
and LOW when it is pressed.

I also colour-coded the wires to make the circuit easier to
understand and troubleshoot.

Since this project was developed in Wokwi, the motor power supply
and current-limiting requirements were not physically tested.

## 4. Motor Control and Position Tracking

### Stepper Motor Resolution

The motor used in this simulation has 200 full steps per revolution.

The angular displacement per step is therefore:

    360 degrees / 200 steps = 1.8 degrees per step

For example, generating 50 STEP pulses should produce a
commanded rotation of 90 degrees.

Motor speed is controlled by changing the frequency of the
STEP pulses.

    Motor speed (RPM) = 60 × step frequency / 200

    Step period (us) = 1,000,000 / step frequency

Using these relationships, I could calculate the pulse timing
required for different motor speeds.

### Position Tracking

To track position, the firmware maintains a variable that
increases or decreases whenever a STEP pulse is generated.

For absolute positioning, the required movement is calculated as:

    Displacement = Target position - Current position

A positive displacement results in clockwise movement,
while a negative displacement results in counterclockwise
movement.

I also added software limits between 0 and 2000 steps to
prevent commands outside the defined operating range.

One important limitation is that the controller counts
commanded steps rather than measuring the actual motor
position. Without an encoder, it cannot detect missed steps
or unexpected physical movement.

## 5. Homing

One problem with tracking position using step counts is that
the Arduino does not know the motor's actual position when
it first starts.

To address this, I implemented a homing sequence using a
pushbutton to simulate a limit switch.

The sequence works as follows:

1. Move toward the home switch at 100 steps/s.
2. Stop when the switch is activated.
3. Reverse at 50 steps/s until the switch releases.
4. Approach the switch again at 20 steps/s.
5. Set the commanded position to zero.

The slower final approach is intended to improve homing
repeatability in a physical positioning system.

I added a 20 ms debounce interval because mechanical switches
can produce several rapid electrical transitions when pressed
or released.

I also included a 15-second timeout for each homing stage so
the motor would not continue moving indefinitely if the
expected switch event did not occur.

In Wokwi, the pushbutton is not mechanically connected to the
motor. I manually pressed and released it to test the homing
logic.

## 6. Firmware Development

### Initial Approach

My first version of the firmware used for-loops and delays to
generate STEP pulses.

This worked for basic motor movement, but I realized that the
Arduino could not process new serial commands while it was
executing a movement.

For example, a movement of 2000 steps at 100 steps/s would
occupy the controller for approximately 20 seconds.

During this time, the user could not interrupt the movement
or request updated position information.

### Non-Blocking Motion Control

To improve this, I changed the firmware to use micros() for
timing instead of waiting inside a movement loop.

The controller checks whether enough time has passed since
the previous step. If a step is not due, it continues checking
other tasks instead of waiting.

This allows the Arduino to process serial commands and monitor
the home switch during movement.

The main loop performs three basic tasks:

- Check for incoming serial commands.
- Check the current controller state.
- Update motor movement or homing when required.

This was one of the most important concepts I learned during
the project because it showed me how the structure of embedded
software affects the responsiveness of a system.

### Finite State Machine

I organized the controller into five operating states:

| State | Description |
|---|---|
| UNHOMED | Position reference has not been established |
| HOMING | Controller is performing the homing sequence |
| READY | Controller is waiting for a movement command |
| MOVING | Motor is moving toward a target position |
| FAULT | An abnormal condition has been detected |

Using states made it easier to determine which commands
should be accepted at different points during operation.

For example, a movement command is rejected if the controller
has not been homed or is already executing another movement.

## 7. Serial Communication

I implemented a serial command interface so the controller
could be operated without modifying or restarting the firmware.

| Command | Function |
|---|---|
| HOME | Perform the homing sequence |
| MOVE n | Move to an absolute position |
| JOG n | Move relative to the current position |
| SPEED n | Set the motor speed |
| STATUS | Display controller information |
| STOP | Interrupt the current movement |
| HELP | Display available commands |

The controller accepts speeds between 20 and 400 steps/s.

I also added input validation to reject commands containing
invalid numbers, missing arguments, excessive arguments,
or positions outside the allowed range.

This helped me understand how an embedded system can communicate
with a computer and respond to user inputs reliably.

## 8. Fault Handling

I wanted the controller to handle unexpected conditions rather
than only operate correctly under ideal circumstances.

The firmware includes protection against:

- Movement before homing.
- Commands outside the software travel limits.
- Invalid speed and position inputs.
- Conflicting movement commands.
- Homing timeouts.
- Unexpected home-switch activation.
- A home switch that remains pressed beyond the configured
  release threshold.

When a switch-related fault occurs, the controller stops
generating STEP pulses and invalidates its position reference.

The user must complete the homing sequence again before
requesting another movement.

The STOP command also allows an ongoing movement to be
interrupted while retaining the commanded step count.

This is a software interruption feature and should not be
considered a safety-rated emergency stop.

## 9. Testing and Data Collection

After testing the main firmware functions, I wanted to verify
the actual digital signals rather than relying only on the
motor animation and Serial Monitor.

I added Wokwi's virtual logic analyzer and connected it to
four signals.

| Logic Analyzer Channel | Signal |
|---|---|
| D0 | STEP |
| D1 | DIR |
| D2 | Home switch |
| D3 | ENABLE |

After completing the homing sequence, I performed four
controlled movements:

1. 200 forward steps at 100 steps/s.
2. 200 forward steps at 200 steps/s.
3. 200 forward steps at 400 steps/s.
4. 200 reverse steps at 400 steps/s.

The recorded signals were exported as a VCD file for analysis.

I used a Python script to extract the timestamps of rising
and falling STEP edges and calculate:

- Number of recorded pulses.
- Mean step period.
- Measured step frequency.
- Percentage timing error.
- Timing jitter.
- STEP pulse width.

The script separates movements based on changes in direction
and gaps between pulses. It is configured for the specific
movement sequence used in this experiment.

## 10. Results

### Step Timing

| Speed (steps/s) | Expected Pulses | Recorded Pulses | Mean Period (ms) | Error (%) |
|---:|---:|---:|---:|---:|
| 100 | 200 | 200 | 10.0043 | 0.0427 |
| 200 | 200 | 200 | 5.0040 | 0.0790 |
| 400 | 200 | 200 | 2.5063 | 0.2525 |
| 400 reverse | 200 | 200 | 2.5071 | 0.2857 |

All four movements produced the expected number of STEP pulses,
giving a total of 800 recorded positioning pulses.

The maximum mean step-period error was approximately 0.286%.

The percentage error was calculated using:

    Error (%) = 100 × (Measured period - Expected period)
                    / Expected period

### Timing Jitter

I also investigated how much the period varied between
individual pulses.

Peak-to-peak jitter was calculated by subtracting the
minimum recorded period from the maximum recorded period.

| Speed (steps/s) | Peak-to-Peak Jitter (us) |
|---:|---:|
| 100 | 22.001 |
| 200 | 21.376 |
| 400 | 21.376 |
| 400 reverse | 14.625 |

![STEP timing analysis](../media/step_timing_analysis.png)

### Discussion

The measured mean periods were close to the theoretical values,
although the percentage error increased at higher speeds.

I suspect this is partly because the time required to execute
instructions becomes more significant as the requested step
period decreases.

Another interesting result was that the recorded STEP HIGH
pulse widths ranged from approximately 9.624 to 15.625 us,
even though the firmware specifies a 5 us delay.

This is likely due to additional execution time associated
with the Arduino's digitalWrite() functions and other
processor activity.

The recorded pulse widths exceeded the minimum HIGH pulse
width required by the A4988.

This experiment helped me understand why it is important to
measure digital signals rather than assume that the timing
specified in software exactly matches the resulting waveform.

These results are based on one simulation recording and
do not represent physical motor positioning accuracy.

## 11. Troubleshooting

One issue I encountered during development was that the
home-switch input continuously read LOW, even when the
pushbutton was released.

To investigate the problem, I temporarily replaced the
motion-control firmware with a simple diagnostic program
that only monitored the switch input.

The problem was caused by connecting the Arduino input
and ground to pushbutton terminals that were already
electrically connected internally.

After correcting the wiring, the switch responded correctly
and I was able to continue developing the homing sequence.

This taught me the importance of testing individual
components before integrating them into a larger system.

## 12. Limitations and Future Improvements

Although the controller behaved as expected during simulation
testing, there are several limitations.

- No physical circuit or motor has been tested.
- Position is estimated rather than directly measured.
- Homing requires manually activating a simulated switch.
- Motor acceleration and deceleration are not implemented.
- Mechanical backlash and positioning accuracy are unknown.
- Software scheduling does not guarantee exact real-time timing.

If I were to continue developing this project, my first step
would be to assemble and test a physical prototype.

I would also like to investigate acceleration profiles,
hardware timers, encoder feedback, and a Python interface
for sending commands directly from a computer.

Eventually, the controller could be extended to operate
multiple positioning axes for an optical alignment system.

## 13. Conclusion

This project gave me practical experience combining programming,
electrical circuits, motion control, and experimental data analysis
into a single embedded system.

Starting with basic motor rotation, I gradually added position
tracking, homing, serial communication, non-blocking motion
control, and fault handling.

Using a logic analyzer also allowed me to investigate the
controller's timing performance and compare the recorded signals
with theoretical predictions.

The most valuable part of this project was learning how to
break a larger engineering problem into smaller tasks, test
individual components, troubleshoot problems, and improve
the design through multiple iterations.

Although the project was completed in simulation, it provides
a foundation for developing and testing physical embedded
motion-control systems in the future.

## References

- Wokwi A4988 documentation:
  https://docs.wokwi.com/parts/wokwi-a4988

- Wokwi logic analyzer documentation:
  https://docs.wokwi.com/parts/wokwi-logic-analyzer

- Arduino micros() documentation:
  https://docs.arduino.cc/language-reference/en/functions/time/micros/

- Allegro MicroSystems A4988 datasheet

- Project simulation:
  https://wokwi.com/projects/482438840631669761

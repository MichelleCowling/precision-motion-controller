
# Arduino-Based Precision Motion Controller

An independent embedded systems project inspired by
precision positioning applications in optical alignment
and laboratory automation.

Developed as a second-year Engineering Physics student
at the University of British Columbia.

**Technologies:** Arduino C++, Python, A4988, Wokwi,
serial communication, digital signal analysis.

## Project Overview

This project implements a stepper motor positioning
controller with non-blocking firmware, limit-switch
homing, serial communication, and fault handling.

The objective was to design, simulate, and quantitatively
verify an embedded motion-control system while developing
practical experience in firmware development,
electrical integration, and systematic troubleshooting.

[Launch Interactive Wokwi Simulation](https://wokwi.com/projects/482438840631669761)

## Circuit Design

![Simulated motion controller circuit](media/circuit.png)

### Components

- Arduino Uno microcontroller
- A4988 stepper motor driver
- 200-step bipolar stepper motor
- Pushbutton simulating a home limit switch
- Eight-channel virtual logic analyzer

### Pin Assignments

| Signal | Arduino Pin |
|---|---|
| STEP | D3 |
| DIR | D4 |
| ENABLE | D5 |
| Home switch | D2 |

## Key Features

- Absolute and relative positioning
- Adjustable speed from 20 to 400 steps/s
- Three-stage limit-switch homing
- Software switch debouncing
- Commanded position tracking
- Non-blocking motion scheduling
- Finite state machine architecture
- Serial command parsing and input validation
- Software-defined travel limits
- Motion interruption and fault recovery
- Python-based waveform analysis

## Firmware Architecture

The firmware uses cooperative scheduling to service
serial commands, monitor the home switch, and generate
STEP pulses without waiting for entire movements
to complete.

The controller operates in five primary states:

- UNHOMED
- HOMING
- READY
- MOVING
- FAULT

### Homing Algorithm

1. Approach the home switch at 100 steps/s.
2. Reverse at 50 steps/s until the switch releases.
3. Re-approach at 20 steps/s.
4. Establish the zero-position reference.

The algorithm incorporates a 20 ms debounce interval
and a 15-second timeout per homing stage.

## Serial Command Interface

| Command | Function |
|---|---|
| HOME | Establish position reference |
| MOVE n | Move to absolute position n |
| JOG n | Execute relative movement |
| SPEED n | Set speed in steps/s |
| STATUS | Report position and controller state |
| STOP | Interrupt motion |
| HELP | Display available commands |

### Running the Simulation

1. Open the Wokwi simulation.
2. Start the simulation.
3. Enter HOME in the Serial Monitor.
4. Press, release, and press the home switch
   according to the displayed prompts.
5. Release the switch after homing completes.
6. Send positioning commands.

Example command sequence:

    SPEED 100
    MOVE 500
    JOG -100
    STATUS

The controller should report a final commanded
position of 400 steps.

## Quantitative Verification

STEP, DIR, ENABLE, and home-switch signals were
recorded using Wokwi's virtual logic analyzer.

The recorded VCD data was processed using Python
to calculate pulse counts, mean pulse periods,
timing error, pulse width, and jitter.

### Experimental Results

| Speed (steps/s) | Recorded Pulses | Mean Period Error | Peak-to-Peak Jitter |
|---:|---:|---:|---:|
| 100 | 200 | 0.0427% | 22.001 us |
| 200 | 200 | 0.0790% | 21.376 us |
| 400 | 200 | 0.2525% | 21.376 us |
| 400 (reverse) | 200 | 0.2857% | 14.625 us |

![STEP signal timing analysis](media/step_timing_analysis.png)

### Key Findings

- Recorded all 800 expected positioning pulses.
- Observed a maximum mean step-period error of 0.286%.
- Verified direction reversal.
- Recorded STEP HIGH pulse widths exceeding
  the A4988 minimum requirement.
- Observed simulated switch contact bounce.
- Verified homing, motion interruption, and fault recovery
  through functional simulation tests.

These results characterize simulated digital signals,
not physical positioning accuracy.

## Engineering Challenges and Design Decisions

### Non-Blocking Motion Control

Initial firmware used blocking loops that prevented
serial command processing during movement.

The firmware was redesigned using microsecond-based
step scheduling and a finite state machine, enabling
status reporting and motion interruption while moving.

### Limit-Switch Troubleshooting

An initial wiring fault caused the home-switch input
to remain permanently LOW.

Isolated subsystem testing identified incorrect
pushbutton terminal connections. The wiring was
corrected and successfully retested.

### Signal Verification

A virtual logic analyzer was used to verify electrical
signal timing and pulse counts independently of
the firmware's reported position.

## Reproducing the Analysis

From the repository root, run:

    python3 analysis/analyze_timing.py "tests/wokwi-logic (2).vcd"

The program exports quantitative timing statistics
to a CSV file.

Optional graph generation requires Matplotlib:

    python3 -m pip install matplotlib

    python3 analysis/analyze_timing.py "tests/wokwi-logic (2).vcd" --plot

The analysis is configured for the recorded
experimental movement sequence.

## Repository Structure

    firmware/     Arduino C++ firmware
    simulation/   Wokwi circuit definition
    analysis/     Python signal analysis
    tests/        Recorded VCD data and timing results
    media/        Circuit images and experimental graphs

## Limitations

- All development and testing were conducted in simulation.
- Position is estimated through commanded step counting.
- No encoder-based position feedback is implemented.
- Limit-switch activation is manually simulated.
- Acceleration and deceleration are not implemented.
- Physical motor performance, mechanical backlash,
  and positioning accuracy have not been characterized.
- STOP is a software interruption command, not a
  safety-rated emergency stop.

## Future Development

- Physical hardware implementation
- Acceleration and deceleration profiles
- Encoder-based position feedback
- Python host control interface
- Multi-axis positioning
- Mechanical accuracy and repeatability testing

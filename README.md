# ESP32 FreeRTOS System Controller

A resume-ready embedded C project for ESP32 using ESP-IDF. It combines interrupt-driven input, FreeRTOS tasks, a queue, a software timer, non-volatile storage, GPIO control, and a UART command shell in one understandable firmware application.

## Features

- Three LED modes: `OFF`, `ON`, and `BLINK`
- BOOT-button interrupt with software debouncing
- Thread-safe event queue between interrupt, timer, console, and controller
- UART commands for live control and diagnostics
- Blink period configurable from 100 ms to 60 seconds
- Settings preserved across resets using NVS flash
- Runtime status including free heap memory
- GPIO and timing options available through `menuconfig`

## Architecture

```text
Button ISR ───────┐
                  ├──> FreeRTOS event queue ──> Controller task ──> GPIO + NVS
Software timer ───┤
UART console task ┘
```

Only the controller task owns and changes application state. Other execution contexts send small events, avoiding shared-state races and keeping the interrupt handler short.

## Hardware

- ESP32 development board
- USB data cable
- Built-in LED and BOOT button, or external equivalents

Defaults are LED GPIO 2 and active-low button GPIO 0. Verify your board pinout before wiring external components. Avoid holding GPIO 0 during reset because it is a boot-strapping pin.

## Build and flash

Install ESP-IDF, open an ESP-IDF terminal, and run:

```sh
idf.py set-target esp32
idf.py menuconfig
idf.py build
idf.py -p COM3 flash monitor
```

Replace `COM3` with your serial port. Open **Resume Project Configuration** in `menuconfig` to select pins and default timings. Press `Ctrl+]` to exit the monitor.

## UART commands

```text
status
mode off
mode on
mode blink
period 500
help
```

Pressing the button cycles through `OFF → ON → BLINK`. Mode and period survive power cycles.

## Engineering concepts demonstrated

| Concept | Implementation |
|---|---|
| Interrupt safety | ISR performs no blocking work and sends an event with `xQueueSendFromISR()` |
| Concurrency | Tasks communicate through a typed FreeRTOS queue |
| State ownership | One controller task owns all mutable application state |
| Timing | A FreeRTOS software timer generates blink events |
| Debouncing | Controller delays briefly, then confirms the pin remains active |
| Persistence | NVS stores validated mode and timing values |
| Diagnostics | UART status reports state and remaining heap |
| Defensive programming | Range checks, queue checks, assertions, and ESP-IDF error handling |

## Documentation

- [Architecture and interview notes](docs/ARCHITECTURE.md)
- [Source walkthrough](docs/SOURCE_WALKTHROUGH.md)

## Resume description

> Developed an event-driven ESP32 firmware controller in embedded C using ESP-IDF and FreeRTOS; implemented GPIO interrupts, debouncing, queue-based inter-task communication, software timers, UART CLI diagnostics, and NVS configuration persistence.

## Possible extensions

- Add unit tests for command parsing and state transitions
- Add watchdog recovery and fault counters
- Replace LED output with a relay or motor-driver abstraction
- Publish telemetry through Wi-Fi and MQTT
- Add ADC sensor sampling with filtering

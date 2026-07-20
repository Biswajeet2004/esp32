# Source Walkthrough

This guide follows `main/main.c` from top to bottom.

## Headers

- `stdbool.h`, `stdint.h`, and `inttypes.h` provide predictable C types and portable integer formatting.
- `stdio.h` and `string.h` support the UART shell and command parsing.
- `driver/gpio.h` exposes ESP32 GPIO configuration, reads, writes, and interrupts.
- `esp_err.h` and `esp_log.h` provide consistent error handling and diagnostic logs.
- FreeRTOS headers provide tasks, queues, and software timers.
- NVS headers provide persistent flash-backed key-value storage.
- `sdkconfig.h` exposes values selected through `idf.py menuconfig`.

## Constants and types

- `TAG` labels log messages so output can be filtered.
- `NVS_NAMESPACE` groups the application's saved keys.
- `led_mode_t` defines the only valid operating modes; `LED_MODE_COUNT` also acts as a range limit.
- `event_type_t` lists every message the controller accepts.
- `app_event_t` combines an event type with an optional integer value.
- `app_state_t` contains all mutable application state in one object.
- `event_queue` and `blink_timer` hold handles created during startup.

## Small helper functions

- `mode_name()` converts an enum into readable text and safely handles invalid values.
- `set_led()` writes the configured GPIO and checks the ESP-IDF return code.
- `save_state()` opens NVS, writes both settings, commits them to flash, reports errors, and closes the handle.
- `load_state()` starts with safe defaults, attempts to read saved values, then validates them before returning.

## Applying state

`apply_mode()` translates logical state into hardware behavior. BLINK mode changes the timer to half the requested full period and starts it. Fixed modes stop the timer and drive the GPIO immediately. Keeping this logic in one function prevents inconsistent transitions.

## Asynchronous producers

- `blink_timer_callback()` creates a timer event and performs a non-blocking queue send.
- `button_isr()` is placed in instruction RAM with `IRAM_ATTR`, sends an event using the ISR-safe queue API, and requests a context switch if a higher-priority task woke up.

## Controller task

`controller_task()` loads saved state, applies it, and waits indefinitely for events. Its `switch` statement is the state machine:

- Button: wait for bounce to settle, confirm the active-low input, advance the mode, apply it, and save it.
- Timer: toggle the LED only when still in BLINK mode.
- Set mode: validate the enum value before applying and saving it.
- Set period: accept only 100–60000 ms before applying and saving it.
- Status: print mode, timing, output state, and free heap.

## Console task

`console_task()` reads one bounded line at a time. It removes newline characters, recognizes commands with `strcmp()` and `sscanf()`, validates arguments, and sends typed events. It never edits controller state directly.

## Hardware setup

`initialize_hardware()` configures the LED as an output and the button as a pulled-up, falling-edge interrupt input. It installs the GPIO ISR service and attaches `button_isr()` to the chosen pin.

## Startup

`app_main()` initializes NVS and repairs it if its partition format is incompatible. It then creates the queue and timer, asserts both allocations succeeded, configures hardware, starts the controller and console tasks, and logs the selected pins. After `app_main()` returns, FreeRTOS continues scheduling the created tasks.

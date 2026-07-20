# ESP32 LED Blink — Embedded C

A minimal ESP32 project written in C using the official ESP-IDF framework. It configures a GPIO as an output, flashes an LED continuously, and prints the current LED state to the serial monitor.

## What this demonstrates

- ESP-IDF project structure
- GPIO output configuration
- FreeRTOS task delays
- Error handling and serial logging
- Build-time configuration through `menuconfig`

## Hardware

- ESP32 development board
- USB data cable
- Built-in LED, or an external LED with a 220–330 ohm resistor

The default LED pin is GPIO 2. Check your board documentation because some models use a different pin. For an external LED, connect its anode to the configured GPIO through a resistor and its cathode to GND.

## Build and run

Install [ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/get-started/index.html), then open an ESP-IDF terminal and run:

```sh
idf.py set-target esp32
idf.py build
idf.py -p COM3 flash monitor
```

Replace `COM3` with your board's serial port. On Linux it may be `/dev/ttyUSB0`. Press `Ctrl+]` to exit the monitor.

To change the LED pin or blink period, run `idf.py menuconfig` and open **ESP32 Blink Configuration**.

## How it works

ESP-IDF calls `app_main()` when the device starts. The program configures the selected GPIO as a digital output. Its loop then:

1. Inverts the LED state.
2. Writes that state using `gpio_set_level()`.
3. Logs `LED ON` or `LED OFF` over serial.
4. suspends the task for half a blink period using `vTaskDelay()`.

Two transitions form one full blink period. FreeRTOS delays let other system tasks run instead of wasting CPU time in a busy loop. `ESP_ERROR_CHECK()` stops with diagnostic output if a GPIO operation fails.

## Structure

```text
esp32/
├── CMakeLists.txt
├── sdkconfig.defaults
├── README.md
└── main/
    ├── CMakeLists.txt
    ├── Kconfig.projbuild
    └── main.c
```

## Next ideas

- Add a push button
- Control LED brightness with PWM
- Read a temperature sensor
- Send data over Wi-Fi or MQTT
- Add multiple FreeRTOS tasks and a message queue

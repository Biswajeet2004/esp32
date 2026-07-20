# Architecture and Interview Notes

## Why the design uses events

GPIO interrupts, timer callbacks, and the UART console can run in different execution contexts. Directly modifying shared state from all three would require careful locking and could make the ISR unsafe. Instead, each producer creates a small `app_event_t` message and sends it to a FreeRTOS queue. The controller task consumes messages sequentially, making state transitions deterministic.

## Execution contexts

1. **Button ISR:** captures the falling edge and immediately queues `EVENT_BUTTON_PRESSED`. It never logs, allocates memory, accesses flash, or waits.
2. **Software-timer callback:** queues `EVENT_BLINK_TIMER`. It also avoids blocking work because timer callbacks share the FreeRTOS timer-service task.
3. **Console task:** blocks on serial input, validates human-readable commands, and converts them into typed events.
4. **Controller task:** owns mode, period, and LED state. It drives GPIO, controls the timer, debounces the button, and persists settings.

## State machine

```text
          button           button
 OFF ----------------> ON ---------> BLINK
  ^                                   |
  └────────────── button ─────────────┘
```

UART `mode` commands can move directly to any state. In BLINK mode, timer events toggle the output. In ON or OFF mode, the timer is stopped and the output is driven to a fixed level.

## Persistence

NVS is a key-value flash store. The application stores `mode` as an unsigned byte and `period` as an unsigned 32-bit value. Loaded values are range-checked before use because flash data may come from older firmware or become invalid.

## Interview questions to prepare

- Why should an ISR be short and non-blocking?
- What is the difference between a queue and a mutex?
- Why does a single state owner reduce race conditions?
- Why debounce after the interrupt rather than delay inside the ISR?
- Why use `vTaskDelay()` or a timer instead of a busy loop?
- What happens if the queue fills?
- Why must NVS writes be committed, and why should flash writes be limited?
- What makes GPIO 0 special during ESP32 boot?

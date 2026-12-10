# Arduino Nano Multi-Mode Sensor Monitor

Non-blocking (`millis()`) 6-mode embedded project on **Arduino Nano (ATmega328P)** combining **DHT11**, **HC-SR04** (proximity displayed in **mm**), a **vibration sensor (`D9`)**, a **TM1637 4-digit display**, **green and white LEDs**, a **buzzer (`D8`)**, and a **single push button (`A2`)**.

* **Live Project Page (GitHub Pages):** `https://your-username.github.io/arduino-nano-multi-sensor-monitor/`

## Operating Modes (`A2` Button)
* **Short press:** cycles modes `0 -> 1 -> 2 -> 3 -> 4 -> 5 -> 0`
* **Long press (~800 ms):** resets the vibration counter in Mode `2` or the stopwatch in Mode `4`

| Mode | Name | Display & Behavior |
| :--- | :--- | :--- |
| `0` | Climate | Displays temperature (`°C`) from DHT11 (humidity is logged to Serial Monitor) |
| `1` | Proximity (`mm`) | Filtered distance from HC-SR04 converted to millimeters (e.g., `6.7 cm` -> `67`) |
| `2` | Vibration | Counts pulses on `D9`, briefly lights the white LED, and plays a short tone on the buzzer (`D8`) |
| `3` | Auto-scan | Cycles through temperature, proximity (`mm`), and vibration count on the display |
| `4` | Stopwatch | Counts elapsed seconds (long press on `A2` resets to `0`) |
| `5` | Clock (`MM:SS`) | Demo minute/second counter with colon separator on the TM1637 display |

## Pinout
* **HC-SR04:** `TRIG = D2`, `ECHO = D3`
* **TM1637 Display:** `CLK = D4`, `DIO = D5`
* **Green LED:** `D6`
* **DHT11:** `D7`
* **Buzzer:** `D8` (triggered only on vibration detection)
* **Vibration Sensor:** `D9` (polled every `loop()` iteration)
* **White LED:** `D11`
* **Mode Button:** `A2` (`INPUT_PULLUP` to `GND`)

## Hardware & Software Notes
* **No blocking `delay()` in main logic:** button debouncing, display updates, sensor polling, and counters rely on `millis()`.
* **Arduino Nano analog-only pins:** `A6` and `A7` are analog-only inputs without internal pull-up resistors, so the button is wired to `A2`.
* **Buzzer policy:** configured to sound only when a vibration event is detected on `D9`, staying silent during mode changes.

## Setup Photo & Demo Video
![Arduino Nano Breadboard Setup](docs/setup.jpg)

* **Demo Video:** [Watch project demo (docs/demo.mp4)](docs/demo.mp4)

# ESP32 Scoreboard

An ESP32 DevKit drives two independent two-digit addressable-pixel scores and hosts a mobile-friendly control page. It creates its own Wi-Fi network, so no router or Internet connection is required.

## Display layout

The display follows the mapping from `TestLED.ino`:

- WS2812/NeoPixel data: GPIO 4
- 3 pixels per segment
- 7 segments per digit
- 21 pixels per digit
- 4 daisy-chained digits, 84 pixels total

The expected chain order is:

1. Team A tens
2. Team A ones
3. Team B tens
4. Team B ones

These positions and all pixel-count constants are near the top of `src/main.cpp`. If the physical digits are chained differently, change `TEAM_A_TENS`, `TEAM_A_ONES`, `TEAM_B_TENS`, and `TEAM_B_ONES` rather than rewiring segment logic.

Power the pixels from a suitable external 5 V supply and connect the supply ground to ESP32 ground. Do not attempt to power 84 pixels from the ESP32 board. A 330-470 ohm resistor on the data line and a large capacitor across the LED supply are recommended.

## Build, upload, and use

```text
pio run
pio run --target upload
pio device monitor
```

1. Connect a phone or computer to Wi-Fi network `ESP32-Scoreboard`.
2. Enter password `scoreboard`.
3. Open `http://192.168.4.1`.
4. Control Team A and Team B independently with their **+**, **-**, and reset buttons.

Both scores range from 00 to 99. Browser pages poll the ESP32 every two seconds and stay synchronized. Scores reset to zero when the board restarts.

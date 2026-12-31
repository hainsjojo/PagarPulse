# Pagar Pulse

**Your neighbourhood at a glance.** Pagar Pulse is a small Wi-Fi display for Tanjong Pagar, Singapore. Check the next two buses in either direction and see which nearby bottle and can return machines are running before you head out.

| Bus arrivals | ReturnRight machines |
| :---: | :---: |
| ![Both Tanjong Pagar bus stops with the next two arrivals for 80 and 145](docs/bus-view.png) | ![Four nearby BCRS machines and their operating status](docs/BCRS-view.png) |

These examples were captured from the ESP32 framebuffer during testing. Times and machine states in the screenshots are historical.

## What it shows

The screen changes every **five seconds**. The ESP32 fetches updates over HTTPS in the background and runs independently of a computer after setup.

- **Bus arrivals** refresh every 30 seconds. The display shows services 80 and 145 at Tanjong Pagar Plaza (05411) and The Amara (05419). NEXT and THEN are minutes to arrival. Arr means the bus is due, and two dashes mean no usable estimate.
- **Beverage Container Return Scheme (BCRS)** status refreshes every two minutes. Checked shows the last successful check in Singapore time. RUNNING describes the machine. The building may have separate opening hours.

| On screen | Location | ReturnRight ID |
| --- | --- | --- |
| FairPrice | FairPrice Tanjong Pagar | 1184 |
| Plaza Blk 4 | Tanjong Pagar Plaza (Blk 4) | 3446 |
| Blk 6 Market | Blk 6 Tanjong Pagar Plaza Market and Food Centre | 2755 |
| Donki 100AM | Don Don Donki (100AM) | 1175 |

## Hardware and wiring

The prototype uses an ESP32 DevKit V1, a 1.8-inch 128 × 160 ST7735S SPI TFT with an eight-pin header, jumper wires, a breadboard and a USB data cable. The firmware rotates the screen to landscape.

Disconnect power before wiring. Read the labels on the **back** of the display with the header at the top. Use 3.3 V logic. The SDA and SCL labels on this module refer to SPI data and clock.

| TFT | ESP32 | Purpose |
| --- | --- | --- |
| BLK | D32 | Active-high backlight control |
| CS | D27 | Chip select |
| DC | D26 | Data or command |
| RST | D25 | Display reset |
| SDA | **D22** | SPI MOSI |
| SCL | D18 | SPI clock |
| VDD | 3V3 | Display supply |
| GND | GND | Common ground |

This build uses D22 for MOSI. The tested breakout has onboard backlight circuitry and accepts PWM on BLK. Check your module before connecting D32. Only connect it directly to a compatible logic input. A bare LED backlight needs a suitable driver and current limiting. Keep BLK separate from 3V3 when using PWM.

## Build and upload

Clone into a folder named `bus_tracker` so Arduino can find the matching sketch.

```sh
git clone https://github.com/hainsjojo/PagarPulse.git bus_tracker
cd bus_tracker
```

1. In Arduino IDE, install **esp32 by Espressif Systems 2.0.11** through Boards Manager. This sketch uses the 2.x LEDC API.
2. Install the libraries listed below through Library Manager, including their dependencies.
3. Open [bus_tracker.ino](bus_tracker.ino). Leave the three header files beside it.
4. Choose **ESP32 Dev Module** and **Huge APP (3 MB No OTA)**, select the board's serial port and upload.

With the same dependencies installed, Arduino CLI users can compile and upload from the sketch directory. Replace COM7 with the port reported by `arduino-cli board list`.

```sh
arduino-cli compile --fqbn esp32:esp32:esp32:PartitionScheme=huge_app .
arduino-cli upload --fqbn esp32:esp32:esp32:PartitionScheme=huge_app -p COM7 .
```

## First connection and controls

On a fresh board, wait for DEMO. Hold BOOT for two seconds and release. Join **TgPagar-05411** on a phone with the password displayed on the TFT. Open [192.168.4.1](http://192.168.4.1), select **Configure WiFi** and save a 2.4 GHz network. The setup portal expires after four minutes. The board saves the settings locally and restarts. No home Wi-Fi credentials are needed in the source.

| BOOT action after startup | Result |
| --- | --- |
| Tap while bright | Cycle 100%, 50% and 20% brightness |
| Tap while dim or dark | Wake the display |
| Hold for one second and release | Cycle display profiles for colour or alignment issues |
| Hold for two seconds and release | Open Wi-Fi setup again |

The backlight dims after 30 seconds and switches off after 60 seconds. Network updates continue. If the screen stays white, check the D22 data connection, D18 clock and both ends of the control wires.

## Failures and diagnostics

A failed request hides the affected values. The other bus stop can still display valid arrivals. Bus estimates expire after 90 seconds and machine readings expire after 155 seconds. MISSING means a location was absent or had no status. Wi-Fi and clock synchronisation issues have separate messages.

| Simulated bus failure | Simulated BCRS failure |
| :---: | :---: |
| ![Bus fetch failed for one stop while the other continues to display arrivals](docs/test-bus-error.png) | ![BCRS fetch failed with stale values hidden](docs/test-rr-error.png) |

For optional USB tests, install Python 3.11 and run `python -m pip install -r requirements.txt`. Close the serial monitor first. These tools use 115200 baud and default to COM7.

- `python bench.py COM7` tests parsing and rendering before Wi-Fi setup.
- `python check_views.py COM7` restarts a configured board and captures both pages and the two simulated failures. Local captures are ignored by Git.
- `python probe.py COM7` starts a ten-minute wiring diagnostic on a configured board. Use a spare jumper from D21 to one of the five LCD signal rows at a time. Keep the probe away from power pins. Reset the board after closing the tool to resume tracking.

To adapt the display, edit the stop codes, names, services and destinations together in [bus_tracker.ino](bus_tracker.ino). The four machine IDs and short labels live in [returnright.h](returnright.h). The layout assumes two stops, two services and four machines.

## Acknowledgements and credits

### Data and reference projects

- **[Chee Aun](https://github.com/cheeaun)** created [ArriveLah](https://github.com/cheeaun/arrivelah). Pagar Pulse uses his hosted bus arrival proxy at `arrivelah2.busrouter.sg`. Singapore's [Land Transport Authority (LTA) DataMall](https://datamall.lta.gov.sg/) supplies the underlying bus predictions.
- **Chee Aun's [returnright-data](https://github.com/cheeaun/returnright-data)** provided the location records and the reference [map request flow](https://github.com/cheeaun/returnright-data/blob/main/scripts/fetch_locations.mjs). Pagar Pulse adapts that flow to C++ and reads the [ReturnRight public map](https://returnright.sg/px/) directly, processing one location at a time to fit ESP32 memory. The repository's daily snapshots are useful for looking up machine IDs.
- **[Beverage Container Return Scheme (BCRS) Ltd.](https://returnright.sg/)** provides the ReturnRight map and machine statuses. Pagar Pulse is an independent project. The external services can change or become unavailable.

### Firmware and tooling

| Dependency | Tested version | Credit |
| --- | --- | --- |
| [Arduino core for ESP32](https://github.com/espressif/arduino-esp32) | 2.0.11 | Espressif Systems and contributors |
| [ST7735 and ST7789](https://github.com/adafruit/Adafruit-ST7735-Library) | 1.12.0 | Adafruit |
| [GFX](https://github.com/adafruit/Adafruit-GFX-Library) | 1.13.0 | Adafruit |
| [BusIO](https://github.com/adafruit/Adafruit_BusIO) | 1.17.4 | Adafruit |
| [WiFiManager](https://github.com/tzapu/WiFiManager) | 2.0.17 | tzapu and contributors |
| [ArduinoJson](https://github.com/bblanchon/ArduinoJson) | 6.21.5 | Benoît Blanchon and contributors |

The USB tools use [pySerial](https://github.com/pyserial/pyserial), [Requests](https://github.com/psf/requests) and [Pillow](https://github.com/python-pillow/Pillow). HTTPS verification uses public trust anchors from [Let's Encrypt / ISRG Root X1](https://letsencrypt.org/certs/isrgrootx1.pem) and [DigiCert Global Root G2](https://cacerts.digicert.com/DigiCertGlobalRootG2.crt.pem). Third-party projects and data remain subject to their respective licences and terms.

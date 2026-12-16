# ESP32-C3 Super Mini — Telegram WoL Bot

Remote power control for a PC through Telegram: Wake-on-LAN, shutdown and reboot. An ESP32-C3 Super Mini board connects to Wi-Fi and talks to a Windows agent over UDP.

## Features

- Wake-on-LAN (magic packet)
- Shutdown and reboot of a PC by MAC address
- PC status (on, uptime)
- Interactive menu with inline buttons in Telegram
- Web page for Wi-Fi, PC MAC, bot token and Chat ID setup
- Access point when Wi-Fi is missing (SSID `ESP-WOL-Setup`, password `wolbot123`)
- Reset Wi-Fi settings with a button (hold 10 seconds)
- Status indication with three LEDs
- Single-file flasher `AcetoneWolBotFlasher.exe` (no dependencies)

## Hardware

- ESP32-C3 Super Mini board
- 3 LEDs on GPIO5, GPIO6, GPIO7 (one common 330 ohm resistor to GND)
- Button on GPIO3 to GND (hold 10 s to reset Wi-Fi settings)
- Power and flashing over USB

### LED indication

- GPIO5 (LED_OK): on when link is healthy (Wi-Fi + Telegram)
- GPIO6 (LED_CMD): blinks 0.3 s when a Telegram command arrives
- GPIO7 (LED_ERR): blinks when link is down

## Flashing

1. Connect the board over USB.
2. Run `AcetoneWolBotFlasher.exe`.
3. The program finds the ESP32-C3 board by itself.
4. Click "Flash" and wait.

Or build from source with PlatformIO: `pio run -t upload --upload-port COM11`.

## Setup

1. After flashing, the board starts an access point `ESP-WOL-Setup` (password `wolbot123`).
2. Connect to it and open `http://192.168.4.1/`.
3. Enter Wi-Fi SSID and password, PC name, PC MAC, bot token and Chat ID.
4. Click "Save and reboot".

Bot token and Chat ID are not cleared by the Wi-Fi reset button.

## PC agent

On the managed PC run `install_pc_agent.cmd` (or the button in the flasher). The script installs the `WOLBotAgent` service, which listens on UDP port 8766 and runs commands by MAC address. To remove it run `install_pc_agent.cmd uninstall`.

## Bot usage

Commands: `/start`, `/menu`, `/wake`, `/shutdown`, `/reboot`, `/status`, `/id`, `/help`.

## Security

Bot token and Chat ID are set by the user. Do not publish your token in public.

## Build from source

- Platform: PlatformIO, Arduino, board `esp32-c3-devkitm-1`
- Dependency: `bblanchon/ArduinoJson@^7.0.0`
- Flasher: Python + PyInstaller (`flasher_gui.py`)
- Manual: `make_pdf.py` (reportlab + pillow)

## Files

- `src/main.cpp` — main firmware
- `include/config.h` — config with your data
- `include/config_generic.h` — config for flasher (no data)
- `platformio.ini` — build
- `install_pc_agent.cmd` — PC agent installer
- `flasher_gui.py` — flasher source
- `AcetoneWolBotFlasher.exe` — ready flasher
- `make_pdf.py` — manual generator
- `AcetoneWolBot_Instruction.pdf` — manual

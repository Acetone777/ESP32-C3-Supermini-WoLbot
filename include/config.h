#pragma once

// ---------- Wi-Fi fix ----------
// Fix for ESP32-C3 Super Mini Wi-Fi problem (ESP3D issue #1009):
// some boards cannot work at the default TX power.
// If 15 dBm does not work, use WIFI_POWER_8_5dBm or WIFI_POWER_5dBm.
#define ESP32_WIFI_TX_POWER WIFI_POWER_15dBm

// Wi-Fi setup access point (used when Wi-Fi is not configured yet).
#define AP_SSID "ESP-WOL-Setup"
#define AP_PASSWORD "wolbot123"

// ---------- Telegram ----------
// Token from @BotFather.
#define TELEGRAM_BOT_TOKEN "9239572528:AAFeNKDUBulRU417eVobDSv3RIk1z-4P20w"

// Chat IDs that can use the bot. Send /id to the bot to learn your chat ID.
#define TELEGRAM_ALLOWED_CHATS { 416343354LL }

// ---------- PC agent (shutdown / reboot) ----------
// Shared secret, must be the same in install_pc_agent.cmd ($Token).
#define PC_AGENT_TOKEN "wolbot-agent-key"
// UDP port of the Windows service (WOLBotAgent) on the PC.
#define PC_AGENT_UDP_PORT 8766

// Wait time for Wi-Fi connection before the setup access point starts.
#define WIFI_CONNECT_TIMEOUT_MS 20000

// ---------- Status LEDs ----------
// Connect LED + resistor (220-330 Ohm) from pin to GND (active HIGH).
// Avoid GPIO2, GPIO8, GPIO9 (strapping pins) and GPIO20/21 (USB).
#define LED_ACTIVE_HIGH 1
#define LED_OK_PIN 5   // on: Wi-Fi connected and Telegram works
#define LED_CMD_PIN 6  // pulse: a command came from Telegram
#define LED_ERR_PIN 7  // on: no Wi-Fi or no Telegram connection

// ---------- Reset button ----------
// Button from pin to GND (INPUT_PULLUP). Hold 10 s to clear Wi-Fi and PC MAC
// settings and start the setup access point again.
#define BUTTON_PIN 3
#define BUTTON_HOLD_RESET_MS 10000

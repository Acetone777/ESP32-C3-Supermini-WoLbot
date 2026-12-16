#pragma once

// Generic firmware for AcetoneWolBotFlasher: no personal data.
// Wi-Fi, MAC, PC name, bot token and chat ID are configured later
// through the device web page.

#define ESP32_WIFI_TX_POWER WIFI_POWER_15dBm
#define AP_SSID "ESP-WOL-Setup"
#define AP_PASSWORD "wolbot123"

#define TELEGRAM_BOT_TOKEN ""
#define TELEGRAM_ALLOWED_CHATS {}

#define PC_AGENT_TOKEN "wolbot-agent-key"
#define PC_AGENT_UDP_PORT 8766

#define WIFI_CONNECT_TIMEOUT_MS 20000

#define LED_ACTIVE_HIGH 1
#define LED_OK_PIN 5
#define LED_CMD_PIN 6
#define LED_ERR_PIN 7

#define BUTTON_PIN 3
#define BUTTON_HOLD_RESET_MS 10000

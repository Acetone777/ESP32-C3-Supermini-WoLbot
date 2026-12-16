#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <ctype.h>
#if defined(GENERIC_BUILD)
#include "config_generic.h"
#else
#include "config.h"
#endif

struct Settings {
  String ssid;
  String pass;
  String pcName;
  String mac;
  String tgToken;
  String tgChat;
};

static const int64_t kAllowedChats[] = TELEGRAM_ALLOWED_CHATS;
static const size_t kAllowedChatCount = sizeof(kAllowedChats) / sizeof(kAllowedChats[0]);

static WiFiClientSecure tgClient;
static WebServer server(80);
static Preferences prefs;
static Settings gSettings;
static bool gPortalMode = false;
static long long gOffset = 0;
static bool gPollOk = false;
static unsigned long gCmdLedUntil = 0;
static String gPendingCmd;
static unsigned long gPendingAt = 0;
static const unsigned long kPendingTimeoutMs = 60000;
static unsigned long gBtnDownAt = 0;
static bool gBtnWasDown = false;
static bool gBtnResetDone = false;

// ---------- LEDs ----------
static void ledWrite(int pin, bool on) {
#if LED_ACTIVE_HIGH
  digitalWrite(pin, on ? HIGH : LOW);
#else
  digitalWrite(pin, on ? LOW : HIGH);
#endif
}

static void ledsInit() {
  pinMode(LED_OK_PIN, OUTPUT);
  pinMode(LED_CMD_PIN, OUTPUT);
  pinMode(LED_ERR_PIN, OUTPUT);
  ledWrite(LED_OK_PIN, false);
  ledWrite(LED_CMD_PIN, false);
  ledWrite(LED_ERR_PIN, false);
}

static void pulseCmdLed() {
  gCmdLedUntil = millis() + 300;
  ledWrite(LED_CMD_PIN, true);
}

static void ledsUpdate() {
  bool online = !gPortalMode && WiFi.status() == WL_CONNECTED && gPollOk;
  ledWrite(LED_OK_PIN, online);
  // Error LED blinks (200 ms on / 200 ms off) while there is no connection.
  bool errOn = !online && ((millis() / 200) % 2 == 0);
  ledWrite(LED_ERR_PIN, errOn);
  if (gCmdLedUntil && (long)(millis() - gCmdLedUntil) >= 0) {
    gCmdLedUntil = 0;
    ledWrite(LED_CMD_PIN, false);
  }
}

static String botToken() {
  return gSettings.tgToken.length() ? gSettings.tgToken : String(TELEGRAM_BOT_TOKEN);
}

static String apiUrl(const char* method) {
  return String("https://api.telegram.org/bot") + botToken() + "/" + method;
}

// ---------- Reset button ----------
static void resetWifiSettings();

static void buttonUpdate() {
  bool down = digitalRead(BUTTON_PIN) == LOW;
  if (down && !gBtnWasDown) {
    gBtnDownAt = millis();
    gBtnResetDone = false;
  }
  if (down && !gBtnResetDone) {
    unsigned long held = millis() - gBtnDownAt;
    // Blink the command LED while the button is held.
    ledWrite(LED_CMD_PIN, (held / 250) % 2 == 0);
    if (held >= BUTTON_HOLD_RESET_MS) {
      gBtnResetDone = true;
      resetWifiSettings();
    }
  } else if (!down && gBtnWasDown && !gBtnResetDone) {
    ledWrite(LED_CMD_PIN, false);
  }
  gBtnWasDown = down;
}

// ---------- Settings storage ----------
static void loadSettings() {
  prefs.begin("wolbot", true);
  gSettings.ssid = prefs.getString("ssid", "");
  gSettings.pass = prefs.getString("pass", "");
  gSettings.pcName = prefs.getString("pcname", "pc");
  gSettings.mac = prefs.getString("mac", "");
  gSettings.tgToken = prefs.getString("tgtoken", "");
  gSettings.tgChat = prefs.getString("tgchat", "");
  prefs.end();
}

static void saveSettings() {
  prefs.begin("wolbot", false);
  prefs.putString("ssid", gSettings.ssid);
  prefs.putString("pass", gSettings.pass);
  prefs.putString("pcname", gSettings.pcName);
  prefs.putString("mac", gSettings.mac);
  prefs.putString("tgtoken", gSettings.tgToken);
  prefs.putString("tgchat", gSettings.tgChat);
  prefs.end();
}

// Clears Wi-Fi and PC MAC settings only. Bot token and allowed chats are
// compiled into the firmware, so they do not change.
static void resetWifiSettings() {
  Serial.println("Button reset: clearing Wi-Fi and MAC settings");
  prefs.begin("wolbot", false);
  prefs.remove("ssid");
  prefs.remove("pass");
  prefs.remove("mac");
  prefs.end();
  gSettings.ssid = "";
  gSettings.pass = "";
  gSettings.mac = "";
  ledWrite(LED_OK_PIN, true);
  ledWrite(LED_CMD_PIN, true);
  ledWrite(LED_ERR_PIN, true);
  delay(600);
  ESP.restart();
}

// ---------- Wi-Fi ----------
static bool connectWiFi() {
  if (gSettings.ssid.length() == 0) return false;
  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(ESP32_WIFI_TX_POWER);
  WiFi.setAutoReconnect(true);
  WiFi.begin(gSettings.ssid.c_str(), gSettings.pass.c_str());
  Serial.print("Wi-Fi connecting to ");
  Serial.print(gSettings.ssid);
  int tries = WIFI_CONNECT_TIMEOUT_MS / 500;
  for (int i = 0; i < tries && WiFi.status() != WL_CONNECTED; i++) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Wi-Fi OK, IP: ");
    Serial.println(WiFi.localIP());
    return true;
  }
  Serial.println("Wi-Fi failed");
  return false;
}

static void startPortal() {
  WiFi.disconnect(true);
  delay(200);
  WiFi.mode(WIFI_AP);
  delay(200);
  WiFi.softAP(AP_SSID, AP_PASSWORD);
  WiFi.setTxPower(ESP32_WIFI_TX_POWER);
  gPortalMode = true;
  Serial.printf("Setup AP: %s, password: %s, open http://%s/\n",
                AP_SSID, AP_PASSWORD, WiFi.softAPIP().toString().c_str());
}

// ---------- Wake-on-LAN ----------
static bool parseMac(const char* str, uint8_t out[6]) {
  unsigned int b[6];
  if (sscanf(str, "%x:%x:%x:%x:%x:%x", &b[0], &b[1], &b[2], &b[3], &b[4], &b[5]) != 6 &&
      sscanf(str, "%x-%x-%x-%x-%x-%x", &b[0], &b[1], &b[2], &b[3], &b[4], &b[5]) != 6) {
    return false;
  }
  for (int i = 0; i < 6; i++) {
    if (b[i] > 0xFF) return false;
    out[i] = (uint8_t)b[i];
  }
  return true;
}

static bool sendWol(const char* macStr) {
  uint8_t mac[6];
  if (!parseMac(macStr, mac)) return false;

  uint8_t packet[102];
  memset(packet, 0xFF, 6);
  for (int i = 0; i < 16; i++) {
    memcpy(packet + 6 + i * 6, mac, 6);
  }

  IPAddress ip = WiFi.localIP();
  IPAddress mask = WiFi.subnetMask();
  IPAddress bcast((uint8_t)(ip[0] | (uint8_t)~mask[0]),
                  (uint8_t)(ip[1] | (uint8_t)~mask[1]),
                  (uint8_t)(ip[2] | (uint8_t)~mask[2]),
                  (uint8_t)(ip[3] | (uint8_t)~mask[3]));
  IPAddress global(255, 255, 255, 255);

  WiFiUDP udp;
  bool ok = false;
  for (int attempt = 0; attempt < 3; attempt++) {
    if (udp.beginPacket(bcast, 9)) {
      udp.write(packet, sizeof(packet));
      ok = udp.endPacket() || ok;
    }
    if (udp.beginPacket(global, 9)) {
      udp.write(packet, sizeof(packet));
      ok = udp.endPacket() || ok;
    }
    delay(100);
  }
  udp.stop();
  return ok;
}

// ---------- PC agent (shutdown / reboot / status by MAC) ----------
// Sends a UDP broadcast addressed to the PC MAC. The WOLBotAgent service on
// the PC checks the MAC and the token, then acts and sends back an OK reply.
// Returns true when the PC replied.
static bool sendPcUdp(const char* action, char* reply, size_t replySize, unsigned long waitMs) {
  if (reply && replySize) reply[0] = 0;
  uint8_t mac[6];
  if (!parseMac(gSettings.mac.c_str(), mac)) return false;
  char macHex[13];
  snprintf(macHex, sizeof(macHex), "%02X%02X%02X%02X%02X%02X",
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  String packet = String("WOLBOT1 ") + action + " " + macHex + " " + PC_AGENT_TOKEN;

  IPAddress ip = WiFi.localIP();
  IPAddress mask = WiFi.subnetMask();
  IPAddress bcast((uint8_t)(ip[0] | (uint8_t)~mask[0]),
                  (uint8_t)(ip[1] | (uint8_t)~mask[1]),
                  (uint8_t)(ip[2] | (uint8_t)~mask[2]),
                  (uint8_t)(ip[3] | (uint8_t)~mask[3]));
  IPAddress global(255, 255, 255, 255);

  WiFiUDP udp;
  udp.begin(PC_AGENT_UDP_PORT);
  bool sent = false;
  for (int attempt = 0; attempt < 3; attempt++) {
    if (udp.beginPacket(bcast, PC_AGENT_UDP_PORT)) {
      udp.write((const uint8_t*)packet.c_str(), packet.length());
      sent = udp.endPacket() || sent;
    }
    if (udp.beginPacket(global, PC_AGENT_UDP_PORT)) {
      udp.write((const uint8_t*)packet.c_str(), packet.length());
      sent = udp.endPacket() || sent;
    }
    delay(80);
  }
  bool got = false;
  if (sent && waitMs > 0) {
    unsigned long t0 = millis();
    while (millis() - t0 < waitMs) {
      int sz = udp.parsePacket();
      if (sz > 0) {
        char rbuf[64];
        int n = udp.read(rbuf, sizeof(rbuf) - 1);
        if (n < 0) n = 0;
        rbuf[n] = 0;
        if (strncmp(rbuf, "OK", 2) == 0) {
          if (reply && replySize) {
            strncpy(reply, rbuf, replySize - 1);
            reply[replySize - 1] = 0;
          }
          got = true;
          break;
        }
      }
      delay(20);
    }
  }
  udp.stop();
  return got;
}

static String pcStatusText() {
  char rbuf[64];
  if (sendPcUdp("STATUS", rbuf, sizeof(rbuf), 1500) && strncmp(rbuf, "OK STATUS", 9) == 0) {
    String s = "включён";
    const char* p = rbuf + 9;
    while (*p == ' ') p++;
    if (*p) s += ", работает " + String(atoi(p)) + " мин";
    return s;
  }
  return "не отвечает (выключен или служба WOLBotAgent не запущена)";
}

static String actionResultText(const char* action) {
  bool isShutdown = strcmp(action, "SHUTDOWN") == 0;
  char rbuf[64];
  bool replied = sendPcUdp(action, rbuf, sizeof(rbuf), 1500);
  String verb = isShutdown ? "выключения" : "перезагрузки";
  if (replied) {
    return "Команда " + verb + " отправлена ПК: " + gSettings.pcName + " (" + gSettings.mac + ")";
  }
  return "Команда " + verb + " отправлена на " + gSettings.mac +
         ", но ПК не ответил. Проверьте, что ПК включён и служба WOLBotAgent установлена.";
}

static void sendMessage(long long chatId, const String& text);
static bool isAllowed(long long chatId);

static void runPcAction(long long chatId, const char* action) {
  sendMessage(chatId, actionResultText(action));
}

// ---------- Web UI ----------
static String htmlEscape(const String& s) {
  String out;
  out.reserve(s.length());
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '&') out += "&amp;";
    else if (c == '<') out += "&lt;";
    else if (c == '>') out += "&gt;";
    else if (c == '"') out += "&quot;";
    else out += c;
  }
  return out;
}

static void handleRoot() {
  String page = R"HTML(<!DOCTYPE html><html lang="ru"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESP WOL</title>
<style>
body{font-family:sans-serif;max-width:420px;margin:24px auto;padding:0 16px}
label{display:block;margin-top:12px}
input{width:100%;padding:8px;box-sizing:border-box;margin-top:4px}
button{margin-top:16px;width:100%;padding:10px;font-size:16px}
</style></head><body>
<h2>Настройка Wi-Fi будильника</h2>
<form method="POST" action="/save">
<label>Wi-Fi SSID<input name="ssid" value="%SSID%" required></label>
<label>Пароль Wi-Fi<input name="pass" type="password" placeholder="%PASSHINT%"></label>
<label>Имя ПК<input name="pcname" value="%PCNAME%" required></label>
<label>MAC ПК<input name="mac" value="%MAC%" placeholder="AA:BB:CC:DD:EE:FF" required></label>
<h3>Telegram (не сбрасываются кнопкой)</h3>
<label>Токен бота<input name="tgtoken" value="%TOKEN%" placeholder="оставьте пустым, чтобы не менять"></label>
<label>Chat ID<input name="tgchat" value="%TGCHAT%" placeholder="416343354"></label>
<button type="submit">Сохранить и перезагрузить</button>
</form></body></html>)HTML";
  page.replace("%SSID%", htmlEscape(gSettings.ssid));
  page.replace("%PCNAME%", htmlEscape(gSettings.pcName));
  page.replace("%MAC%", htmlEscape(gSettings.mac));
  page.replace("%TOKEN%", htmlEscape(gSettings.tgToken));
  page.replace("%TGCHAT%", htmlEscape(gSettings.tgChat));
  page.replace("%PASSHINT%", gSettings.pass.length() ? "оставьте пустым, чтобы не менять" : "пароль Wi-Fi");
  server.send(200, "text/html; charset=utf-8", page);
}

static void handleSave() {
  String ssid = server.arg("ssid");
  String pass = server.arg("pass");
  String pcName = server.arg("pcname");
  String mac = server.arg("mac");
  String tgToken = server.arg("tgtoken");
  String tgChat = server.arg("tgchat");
  ssid.trim();
  pcName.trim();
  mac.trim();
  tgToken.trim();
  tgChat.trim();

  uint8_t tmp[6];
  if (ssid.length() == 0 || pcName.length() == 0 || !parseMac(mac.c_str(), tmp)) {
    server.send(400, "text/plain; charset=utf-8",
                "Ошибка: заполните SSID, имя ПК и корректный MAC (AA:BB:CC:DD:EE:FF).");
    return;
  }
  if (tgChat.length() > 0) {
    for (size_t i = 0; i < tgChat.length(); i++) {
      if (!isdigit((unsigned char)tgChat[i])) {
        server.send(400, "text/plain; charset=utf-8", "Ошибка: Chat ID должен быть числом.");
        return;
      }
    }
  }

  gSettings.ssid = ssid;
  if (pass.length() > 0) gSettings.pass = pass;
  gSettings.pcName = pcName;
  gSettings.mac = mac;
  if (tgToken.length() > 0) gSettings.tgToken = tgToken;
  if (tgChat.length() > 0) gSettings.tgChat = tgChat;
  saveSettings();

  server.send(200, "text/plain; charset=utf-8",
              "Сохранено. Плата перезагружается. Подключитесь к Wi-Fi сети и смотрите IP платы в роутере.");
  delay(1000);
  ESP.restart();
}

// ---------- Telegram ----------
static int apiPost(const char* method, const String& body) {
  HTTPClient http;
  http.begin(tgClient, apiUrl(method));
  http.addHeader("Content-Type", "application/json");
  http.setTimeout(15000);
  int code = http.POST(body);
  http.end();
  return code;
}

static void sendMessage(long long chatId, const String& text) {
  JsonDocument doc;
  doc["chat_id"] = chatId;
  doc["text"] = text;
  String body;
  serializeJson(doc, body);
  int code = apiPost("sendMessage", body);
  if (code != 200) {
    Serial.printf("sendMessage failed: %d\n", code);
  }
}

static void answerCallback(const String& cbId, const String& text) {
  JsonDocument doc;
  doc["callback_query_id"] = cbId;
  if (text.length()) doc["text"] = text;
  String body;
  serializeJson(doc, body);
  apiPost("answerCallbackQuery", body);
}

static void addButton(JsonArray row, const char* text, const char* data) {
  JsonObject b = row.add<JsonObject>();
  b["text"] = text;
  b["callback_data"] = data;
}

static void addMenuKeyboard(JsonDocument& doc) {
  JsonArray kb = doc["reply_markup"]["inline_keyboard"].to<JsonArray>();
  JsonArray r1 = kb.add<JsonArray>();
  addButton(r1, "🔄 Обновить статус", "menu");
  JsonArray r2 = kb.add<JsonArray>();
  addButton(r2, "⏻ Разбудить", "wake");
  addButton(r2, "🔁 Перезагрузить", "reb");
  addButton(r2, "⛔ Выключить", "off");
}

static String menuText(const String& note) {
  String t;
  if (note.length()) t += note + "\n\n";
  t += "ПК: " + gSettings.pcName + " (" + gSettings.mac + ")\n";
  t += "Статус ПК: " + pcStatusText() + "\n";
  t += "ESP: " + WiFi.localIP().toString() + ", RSSI " + String(WiFi.RSSI()) + " dBm";
  return t;
}

static void sendMenu(long long chatId) {
  JsonDocument doc;
  doc["chat_id"] = chatId;
  doc["text"] = menuText("");
  addMenuKeyboard(doc);
  String body;
  serializeJson(doc, body);
  if (apiPost("sendMessage", body) != 200) Serial.println("sendMenu failed");
}

static void editMenu(long long chatId, long long msgId, const String& note) {
  JsonDocument doc;
  doc["chat_id"] = chatId;
  doc["message_id"] = msgId;
  doc["text"] = menuText(note);
  addMenuKeyboard(doc);
  String body;
  serializeJson(doc, body);
  apiPost("editMessageText", body);
}

static void editConfirm(long long chatId, long long msgId, const char* action) {
  bool off = strcmp(action, "SHUTDOWN") == 0;
  JsonDocument doc;
  doc["chat_id"] = chatId;
  doc["message_id"] = msgId;
  doc["text"] = String("Точно ") + (off ? "выключить" : "перезагрузить") + " ПК " + gSettings.pcName + "?";
  JsonArray kb = doc["reply_markup"]["inline_keyboard"].to<JsonArray>();
  JsonArray r = kb.add<JsonArray>();
  addButton(r, "✅ Да", off ? "yes_off" : "yes_reb");
  addButton(r, "❌ Отмена", "cancel");
  String body;
  serializeJson(doc, body);
  apiPost("editMessageText", body);
}

static void handleCallback(const String& cbId, long long chatId, long long msgId, String data) {
  pulseCmdLed();
  data.trim();
  Serial.printf("callback from %lld: %s\n", chatId, data.c_str());
  if (data == "menu") {
    answerCallback(cbId, "Обновляю статус...");
    editMenu(chatId, msgId, "");
  } else if (data == "wake") {
    bool ok = sendWol(gSettings.mac.c_str());
    answerCallback(cbId, ok ? "Magic packet отправлен" : "Не удалось отправить");
    editMenu(chatId, msgId, ok ? (String("Magic packet отправлен: ") + gSettings.pcName)
                               : String("Не удалось отправить magic packet"));
  } else if (data == "off") {
    answerCallback(cbId, "");
    editConfirm(chatId, msgId, "SHUTDOWN");
  } else if (data == "reb") {
    answerCallback(cbId, "");
    editConfirm(chatId, msgId, "REBOOT");
  } else if (data == "cancel") {
    answerCallback(cbId, "Отменено");
    editMenu(chatId, msgId, "Отменено.");
  } else if (data == "yes_off" || data == "yes_reb") {
    const char* action = (data == "yes_off") ? "SHUTDOWN" : "REBOOT";
    answerCallback(cbId, "Отправляю команду...");
    editMenu(chatId, msgId, actionResultText(action));
  }
}

static bool isAllowed(long long chatId) {
  for (size_t i = 0; i < kAllowedChatCount; i++) {
    if (kAllowedChats[i] == chatId) return true;
  }
  if (gSettings.tgChat.length() > 0) {
    char* endp = nullptr;
    long long v = strtoll(gSettings.tgChat.c_str(), &endp, 10);
    if (endp && *endp == 0 && v == chatId) return true;
  }
  return false;
}

static String helpText() {
  String s = "Команды:\n";
  s += "/wake — разбудить ПК\n";
  s += "/shutdown — выключить ПК (с подтверждением)\n";
  s += "/reboot — перезагрузить ПК (с подтверждением)\n";
  s += "/menu — кнопочное меню и статус ПК\n";
  s += "/status — состояние ESP и ПК\n";
  s += "/id — ваш chat ID\n";
  s += "/help — эта справка\n\n";
  s += "ПК: " + gSettings.pcName + " (" + gSettings.mac + ")\n";
  s += "Настройка Wi-Fi и ПК: http://" + WiFi.localIP().toString() + "/";
  return s;
}

static void handleMessage(long long chatId, String text) {
  pulseCmdLed();
  text.trim();
  Serial.printf("cmd from %lld: %s\n", chatId, text.c_str());
  if (!isAllowed(chatId)) {
    sendMessage(chatId, "Доступ запрещён. Ваш chat ID: " + String(chatId));
    return;
  }

  String lower = text;
  lower.toLowerCase();

  // Confirmation step for /shutdown and /reboot.
  if (gPendingCmd.length() > 0) {
    if (millis() - gPendingAt > kPendingTimeoutMs) {
      gPendingCmd = "";
    } else if (lower == "да" || lower == "yes" || lower == "подтверждаю") {
      String action = gPendingCmd;
      gPendingCmd = "";
      runPcAction(chatId, action.c_str());
      return;
    } else {
      gPendingCmd = "";
      if (text.length() == 0 || text[0] != '/') {
        sendMessage(chatId, "Отменено.");
        return;
      }
    }
  }

  int space = text.indexOf(' ');
  String cmd = (space < 0) ? text : text.substring(0, space);
  cmd.toLowerCase();
  int at = cmd.indexOf('@');
  if (at >= 0) cmd = cmd.substring(0, at);

  if (cmd == "/start" || cmd == "/menu") {
    sendMenu(chatId);
  } else if (cmd == "/help") {
    sendMessage(chatId, helpText());
  } else if (cmd == "/id") {
    sendMessage(chatId, "Ваш chat ID: " + String(chatId));
  } else if (cmd == "/status") {
    String s = "ESP32-C3 Wi-Fi будильник\n";
    s += "IP: " + WiFi.localIP().toString() + "\n";
    s += "RSSI: " + String(WiFi.RSSI()) + " dBm\n";
    s += "ПК: " + gSettings.pcName + " (" + gSettings.mac + ")\n";
    s += "Статус ПК: " + pcStatusText() + "\n";
    s += "Время работы: " + String(millis() / 1000 / 60) + " мин";
    sendMessage(chatId, s);
  } else if (cmd == "/wake" || cmd == "/wol") {
    if (sendWol(gSettings.mac.c_str())) {
      sendMessage(chatId, "Magic packet отправлен: " + gSettings.pcName + " (" + gSettings.mac + ")");
    } else {
      sendMessage(chatId, "Не удалось отправить magic packet. Проверьте MAC в веб-настройках.");
    }
  } else if (cmd == "/shutdown" || cmd == "/off") {
    gPendingCmd = "SHUTDOWN";
    gPendingAt = millis();
    sendMessage(chatId, "Точно выключить ПК " + gSettings.pcName + "?\nОтветьте «да» в течение 60 секунд. Любой другой ответ отменит команду.");
  } else if (cmd == "/reboot" || cmd == "/restart") {
    gPendingCmd = "REBOOT";
    gPendingAt = millis();
    sendMessage(chatId, "Точно перезагрузить ПК " + gSettings.pcName + "?\nОтветьте «да» в течение 60 секунд. Любой другой ответ отменит команду.");
  } else if (text.length() > 0 && text[0] == '/') {
    sendMessage(chatId, "Неизвестная команда.\n\n" + helpText());
  }
}

static void pollTelegram() {
  String url = apiUrl("getUpdates");
  url += "?timeout=5&limit=10&allowed_updates=[\"message\",\"callback_query\"]";
  url += "&offset=";
  url += String(gOffset);

  HTTPClient http;
  http.setTimeout(15000);
  http.setConnectTimeout(10000);
  if (!http.begin(tgClient, url)) {
    gPollOk = false;
    Serial.println("HTTP begin failed");
    return;
  }
  int code = http.GET();
  if (code == 200) {
    gPollOk = true;
    String payload = http.getString();
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, payload);
    if (!err && doc["ok"].as<bool>()) {
      for (JsonObject upd : doc["result"].as<JsonArray>()) {
        long long updateId = upd["update_id"].as<long long>();
        if (updateId >= gOffset) gOffset = updateId + 1;

        JsonObject cb = upd["callback_query"];
        if (!cb.isNull()) {
          String cbId = cb["id"] | "";
          String data = cb["data"] | "";
          JsonObject cmsg = cb["message"];
          long long chatId = cmsg["chat"]["id"].as<long long>();
          long long msgId = cmsg["message_id"].as<long long>();
          if (isAllowed(chatId)) handleCallback(cbId, chatId, msgId, data);
          else answerCallback(cbId, "Доступ запрещён");
          continue;
        }

        JsonObject msg = upd["message"];
        if (msg.isNull()) continue;
        const char* text = msg["text"] | "";
        if (text[0] == 0) continue;
        long long chatId = msg["chat"]["id"].as<long long>();
        handleMessage(chatId, String(text));
      }
    } else if (err) {
      Serial.printf("JSON error: %s\n", err.c_str());
    }
  } else if (code < 0) {
    gPollOk = false;
    Serial.printf("GET error: %s\n", http.errorToString(code).c_str());
    delay(2000);
  } else {
    gPollOk = false;
    Serial.printf("Telegram HTTP %d\n", code);
    delay(3000);
  }
  http.end();
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\nESP32-C3 Wake-on-LAN Telegram bot");
  ledsInit();
  tgClient.setInsecure();

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  loadSettings();
  if (!connectWiFi()) {
    startPortal();
  }

  server.on("/", HTTP_GET, handleRoot);
  server.on("/save", HTTP_POST, handleSave);
  server.begin();
}

void loop() {
  server.handleClient();
  buttonUpdate();
  ledsUpdate();

  if (gPortalMode) {
    return;
  }

  if (WiFi.status() != WL_CONNECTED) {
    gPollOk = false;
    Serial.println("Wi-Fi lost, reconnecting");
    if (!connectWiFi()) {
      startPortal();
    }
    return;
  }

  pollTelegram();
  ledsUpdate();
}

# ESP32-C3 Super Mini — Telegram WoL Bot

English version: [README.en.md](README.en.md)

Удалённое управление питанием ПК через Telegram: Wake-on-LAN, выключение и перезагрузка. Плата ESP32-C3 Super Mini подключается к Wi-Fi и общается с Windows-агентом по UDP.

## Возможности

- Wake-on-LAN (magic packet)
- Выключение и перезагрузка ПК по MAC-адресу
- Статус ПК (включён, время работы)
- Интерактивное меню с inline-кнопками в Telegram
- Веб-страница для настройки Wi-Fi, MAC ПК, токена и Chat ID
- Точка доступа при отсутствии Wi-Fi (SSID `ESP-WOL-Setup`, пароль `wolbot123`)
- Сброс настроек Wi-Fi кнопкой (удержание 10 секунд)
- Индикация тремя светодиодами
- Прошивальщик `AcetoneWolBotFlasher.exe` (один файл, без зависимостей)

## Аппаратная часть

- Плата ESP32-C3 Super Mini
- 3 светодиода на GPIO5, GPIO6, GPIO7 (общий резистор 330 Ом на GND)
- Кнопка на GPIO3 к GND (сброс настроек Wi-Fi при удержании 10 с)
- Питание и прошивка по USB

### Индикация

- GPIO5 (LED_OK): горит при рабочей связи (Wi-Fi + Telegram)
- GPIO6 (LED_CMD): мигает 0.3 с при получении команды из Telegram
- GPIO7 (LED_ERR): мигает при отсутствии связи

## Прошивка

1. Подключите плату по USB.
2. Запустите `AcetoneWolBotFlasher.exe`.
3. Программа сама найдёт плату ESP32-C3.
4. Нажмите «Прошить».

Или соберите из исходников через PlatformIO: `pio run -t upload --upload-port COM11`.

## Настройка

1. После прошивки плата поднимает точку доступа `ESP-WOL-Setup` (пароль `wolbot123`).
2. Подключитесь и откройте `http://192.168.4.1/`.
3. Введите SSID и пароль Wi-Fi, имя ПК, MAC ПК, токен бота Telegram и Chat ID.
4. Нажмите «Сохранить и перезагрузить».

Токен и Chat ID не сбрасываются кнопкой сброса Wi-Fi.

## Агент на ПК

На управляемом ПК запустите `install_pc_agent.cmd` (или кнопку в прошивальщике). Скрипт установит службу `WOLBotAgent`, которая слушает UDP-порт 8766 и выполняет команды по MAC-адресу. Для удаления запустите `install_pc_agent.cmd uninstall`.

## Использование бота

Команды: `/start`, `/menu`, `/wake`, `/shutdown`, `/reboot`, `/status`, `/id`, `/help`.

## Безопасность

Токен бота и Chat ID зашиты/настраиваются пользователем. Не публикуйте свои токены в открытом виде.

## Сборка из исходников

- Платформа: PlatformIO, Arduino, плата `esp32-c3-devkitm-1`
- Зависимость: `bblanchon/ArduinoJson@^7.0.0`
- Прошивальщик: Python + PyInstaller (`flasher_gui.py`)
- Инструкция: `make_pdf.py` (reportlab + pillow)

## Файлы

- `src/main.cpp` — основная прошивка
- `include/config.h` — конфигурация (ваши данные)
- `include/config_generic.h` — конфигурация для прошивальщика (без данных)
- `platformio.ini` — сборка
- `install_pc_agent.cmd` — установщик агента ПК
- `flasher_gui.py` — исходник прошивальщика
- `AcetoneWolBotFlasher.exe` — готовый прошивальщик
- `make_pdf.py` — генератор инструкции
- `AcetoneWolBot_Instruction.pdf` — инструкция

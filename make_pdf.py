import os
from PIL import Image, ImageDraw, ImageFont
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import getSampleStyleSheet, ParagraphStyle
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.platypus import SimpleDocTemplate, Paragraph, Spacer, Image as RLImage, ListFlowable, ListItem
from reportlab.lib.units import cm

OUT = r"C:\Users\Jedi\Desktop\wolbot"
os.makedirs(OUT, exist_ok=True)

# Register Cyrillic-capable font
pdfmetrics.registerFont(TTFont("Arial", r"C:\Windows\Fonts\arial.ttf"))

# ---------- Image 1: wiring ----------
W, H = 900, 520
img = Image.new("RGB", (W, H), "white")
d = ImageDraw.Draw(img)
font = ImageFont.load_default()

bx, by, bw, bh = 120, 120, 260, 280
d.rectangle([bx, by, bx+bw, by+bh], outline="black", width=3)
d.text((bx+70, by+10), "ESP32-C3 Super Mini", fill="black")

pins = [(5, "GPIO5", 150), (6, "GPIO6", 190), (7, "GPIO7", 230), (3, "GPIO3", 300)]
for p, name, y in pins:
    d.ellipse([bx-8, y-8, bx+8, y+8], fill="black")
    d.text((bx+15, y-6), name, fill="black")

# USB
d.rectangle([bx+90, by+bh, bx+170, by+bh+20], outline="black", width=2)
d.text((bx+95, by+bh+2), "USB-C (power/flash)", fill="black")

# LEDs
led_y = [150, 190, 230]
lx = 620
for i, y in enumerate(led_y):
    d.ellipse([lx-18, y-18, lx+18, y+18], outline="black", width=2)
    d.text((lx-12, y-6), "LED", fill="black")
    d.line([(bx, y), (lx-18, y)], fill="black", width=2)

# common cathode line + resistor to GND
common_x = 660
for y in led_y:
    d.line([(lx+18, y), (common_x, y)], fill="black", width=2)
# vertical common line
d.line([(common_x, led_y[0]), (common_x, led_y[-1])], fill="black", width=2)
# resistor
ry = 260
d.line([(common_x, led_y[-1]), (common_x, ry-8)], fill="black", width=2)
d.rectangle([common_x-30, ry-8, common_x+30, ry+8], outline="black", width=2)
d.text((common_x-22, ry-6), "330", fill="black")
d.line([(common_x, ry+8), (common_x, 320)], fill="black", width=2)
d.text((common_x+5, 315), "GND", fill="black")

# button
bty = 300
btx = 620
d.ellipse([btx-18, 360-18, btx+18, 360+18], outline="black", width=2)
d.text((btx-20, 360-6), "BTN", fill="black")
d.line([(bx, bty), (btx-18, 360)], fill="black", width=2)
d.line([(btx, 360+18), (btx, 400)], fill="black", width=2)
d.text((btx+5, 395), "GND", fill="black")

d.text((40, 470), "Схема: LED GPIO5/6/7 -> аноды, общая земля через один резистор 330 Ом. Кнопка GPIO3 к GND. Питание и прошивка по USB.", fill="black")
img.save(os.path.join(OUT, "wiring.png"))

# ---------- Image 2: web form mock ----------
W2, H2 = 700, 420
img2 = Image.new("RGB", (W2, H2), "white")
d2 = ImageDraw.Draw(img2)
d2.rectangle([40, 30, 660, 390], outline="black", width=2)
d2.text((260, 40), "ESP WOL - настройка", fill="black")
fields = ["Wi-Fi SSID", "Пароль Wi-Fi", "Имя ПК", "MAC ПК (AA:BB:CC:DD:EE:FF)", "Токен бота (не сбрасывается)", "Chat ID (не сбрасывается)"]
y = 80
for f in fields:
    d2.text((60, y), f, fill="black")
    d2.rectangle([60, y+18, 600, y+42], outline="black", width=1)
    y += 55
d2.rectangle([60, y+5, 600, y+35], fill="lightgray", outline="black")
d2.text((250, y+12), "Сохранить и перезагрузить", fill="black")
img2.save(os.path.join(OUT, "webui.png"))

# ---------- PDF ----------
pdf_path = os.path.join(OUT, "AcetoneWolBot_Instruction.pdf")
doc = SimpleDocTemplate(pdf_path, pagesize=A4)
styles = getSampleStyleSheet()
title = ParagraphStyle("title", parent=styles["Title"], fontName="Arial", fontSize=18, spaceAfter=12)
h = ParagraphStyle("h", parent=styles["Heading2"], fontName="Arial", spaceBefore=10, spaceAfter=4)
normal = ParagraphStyle("normal", parent=styles["BodyText"], fontName="Arial", fontSize=11, leading=14)

story = []
story.append(Paragraph("AcetoneWolBot - инструкция", title))
story.append(Paragraph("Плата ESP32-C3 Super Mini. Бот Telegram для Wake-on-LAN, выключения и перезагрузки ПК.", normal))
story.append(Spacer(1, 0.3*cm))

story.append(Paragraph("1. Что понадобится", h))
story.append(ListFlowable([
    ListItem(Paragraph("Плата ESP32-C3 Super Mini", normal)),
    ListItem(Paragraph("3 светодиода", normal)),
    ListItem(Paragraph("Один резистор 330 Ом (общий на землю)", normal)),
    ListItem(Paragraph("Кнопка (тактовая) для сброса настроек Wi-Fi", normal)),
    ListItem(Paragraph("Провода, макетная плата", normal)),
    ListItem(Paragraph("Компьютер с Windows для прошивки", normal)),
], bulletType="bullet"))
story.append(Spacer(1, 0.2*cm))

story.append(Paragraph("2. Подключение (что куда паять)", h))
story.append(RLImage(os.path.join(OUT, "wiring.png"), width=16*cm, height=9.3*cm))
story.append(Paragraph("GPIO5, GPIO6, GPIO7 - к анодам светодиодов. Общая земля светодиодов - через один резистор 330 Ом к GND. GPIO3 - кнопка к GND. Питание и прошивка - по USB.", normal))
story.append(Spacer(1, 0.2*cm))

story.append(Paragraph("3. Прошивка", h))
story.append(ListFlowable([
    ListItem(Paragraph("Подключите плату по USB к ПК.", normal)),
    ListItem(Paragraph("Запустите AcetoneWolBotFlasher.exe.", normal)),
    ListItem(Paragraph("Программа сама найдёт плату ESP32-C3.", normal)),
    ListItem(Paragraph("Нажмите «Прошить» и дождитесь окончания.", normal)),
], bulletType="1"))
story.append(Spacer(1, 0.2*cm))

story.append(Paragraph("4. Настройка через веб-страницу", h))
story.append(RLImage(os.path.join(OUT, "webui.png"), width=14*cm, height=8.4*cm))
story.append(ListFlowable([
    ListItem(Paragraph("После прошивки плата поднимет точку доступа ESP-WOL-Setup, пароль wolbot123.", normal)),
    ListItem(Paragraph("Подключитесь к ней и откройте http://192.168.4.1/", normal)),
    ListItem(Paragraph("Введите SSID и пароль Wi-Fi, имя ПК, MAC ПК, токен бота и Chat ID.", normal)),
    ListItem(Paragraph("Нажмите «Сохранить и перезагрузить».", normal)),
    ListItem(Paragraph("Токен и Chat ID не сбрасываются удержанием кнопки.", normal)),
], bulletType="1"))
story.append(Spacer(1, 0.2*cm))

story.append(Paragraph("5. Установка агента на ПК", h))
story.append(ListFlowable([
    ListItem(Paragraph("На ПК, которым нужно управлять, запустите install_pc_agent.cmd (или кнопку в прошивальщике).", normal)),
    ListItem(Paragraph("Скрипт запросит права администратора и установит службу WOLBotAgent.", normal)),
    ListItem(Paragraph("Служба слушает UDP-порт 8766 и выполняет выключение/перезагрузку по MAC.", normal)),
], bulletType="1"))
story.append(Spacer(1, 0.2*cm))

story.append(Paragraph("6. Использование бота", h))
story.append(Paragraph("В Telegram отправьте /start или /menu. Кнопки: обновить статус, разбудить, перезагрузить, выключить. Команды: /wake, /shutdown, /reboot, /status, /id, /help.", normal))
story.append(Spacer(1, 0.2*cm))

story.append(Paragraph("7. Сброс настроек Wi-Fi", h))
story.append(Paragraph("Удерживайте кнопку GPIO3 не менее 10 секунд. Сотрутся только SSID, пароль и MAC. Токен и Chat ID сохранятся. Плата перезагрузится и снова поднимет точку доступа.", normal))
story.append(Spacer(1, 0.2*cm))

story.append(Paragraph("8. Индикация светодиодов", h))
story.append(ListFlowable([
    ListItem(Paragraph("GPIO5 (LED_OK): горит, когда Wi-Fi подключён и Telegram работает.", normal)),
    ListItem(Paragraph("GPIO6 (LED_CMD): мигает 0.3 с при получении команды из Telegram (текст или кнопка меню).", normal)),
    ListItem(Paragraph("GPIO7 (LED_ERR): мигает, когда нет связи (Wi-Fi или Telegram).", normal)),
    ListItem(Paragraph("При удержании кнопки сброса GPIO6 мигает; после сброса все три светодиода горят 0.6 с.", normal)),
], bulletType="bullet"))

doc.build(story)
print("PDF saved to", pdf_path)

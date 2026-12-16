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

pdfmetrics.registerFont(TTFont("Arial", r"C:\Windows\Fonts\arial.ttf"))

# wiring image
W, H = 900, 520
img = Image.new("RGB", (W, H), "white")
d = ImageDraw.Draw(img)
bx, by, bw, bh = 120, 120, 260, 280
d.rectangle([bx, by, bx+bw, by+bh], outline="black", width=3)
d.text((bx+70, by+10), "ESP32-C3 Super Mini", fill="black")
pins = [(5, "GPIO5", 150), (6, "GPIO6", 190), (7, "GPIO7", 230), (3, "GPIO3", 300)]
for p, name, y in pins:
    d.ellipse([bx-8, y-8, bx+8, y+8], fill="black")
    d.text((bx+15, y-6), name, fill="black")
d.rectangle([bx+90, by+bh, bx+170, by+bh+20], outline="black", width=2)
d.text((bx+95, by+bh+2), "USB-C (power/flash)", fill="black")
led_y = [150, 190, 230]
lx = 620
for y in led_y:
    d.ellipse([lx-18, y-18, lx+18, y+18], outline="black", width=2)
    d.text((lx-12, y-6), "LED", fill="black")
    d.line([(bx, y), (lx-18, y)], fill="black", width=2)
common_x = 660
for y in led_y:
    d.line([(lx+18, y), (common_x, y)], fill="black", width=2)
d.line([(common_x, led_y[0]), (common_x, led_y[-1])], fill="black", width=2)
ry = 260
d.line([(common_x, led_y[-1]), (common_x, ry-8)], fill="black", width=2)
d.rectangle([common_x-30, ry-8, common_x+30, ry+8], outline="black", width=2)
d.text((common_x-22, ry-6), "330", fill="black")
d.line([(common_x, ry+8), (common_x, 320)], fill="black", width=2)
d.text((common_x+5, 315), "GND", fill="black")
btx = 620
d.ellipse([btx-18, 360-18, btx+18, 360+18], outline="black", width=2)
d.text((btx-20, 360-6), "BTN", fill="black")
d.line([(bx, 300), (btx-18, 360)], fill="black", width=2)
d.line([(btx, 360+18), (btx, 400)], fill="black", width=2)
d.text((btx+5, 395), "GND", fill="black")
d.text((40, 470), "Wiring: LEDs GPIO5/6/7 anodes, common ground through one 330 ohm resistor. Button GPIO3 to GND. Power and flashing over USB.", fill="black")
img.save(os.path.join(OUT, "wiring_en.png"))

# webui image
W2, H2 = 700, 420
img2 = Image.new("RGB", (W2, H2), "white")
d2 = ImageDraw.Draw(img2)
d2.rectangle([40, 30, 660, 390], outline="black", width=2)
d2.text((230, 40), "ESP WOL - setup", fill="black")
fields = ["Wi-Fi SSID", "Wi-Fi password", "PC name", "PC MAC (AA:BB:CC:DD:EE:FF)", "Bot token (not reset)", "Chat ID (not reset)"]
y = 80
for f in fields:
    d2.text((60, y), f, fill="black")
    d2.rectangle([60, y+18, 600, y+42], outline="black", width=1)
    y += 55
d2.rectangle([60, y+5, 600, y+35], fill="lightgray", outline="black")
d2.text((250, y+12), "Save and reboot", fill="black")
img2.save(os.path.join(OUT, "webui_en.png"))

# pdf
pdf_path = os.path.join(OUT, "AcetoneWolBot_Instruction_EN.pdf")
doc = SimpleDocTemplate(pdf_path, pagesize=A4)
styles = getSampleStyleSheet()
title = ParagraphStyle("title", parent=styles["Title"], fontName="Arial", fontSize=18, spaceAfter=12)
h = ParagraphStyle("h", parent=styles["Heading2"], fontName="Arial", spaceBefore=10, spaceAfter=4)
normal = ParagraphStyle("normal", parent=styles["BodyText"], fontName="Arial", fontSize=11, leading=14)

story = []
story.append(Paragraph("AcetoneWolBot - manual", title))
story.append(Paragraph("ESP32-C3 Super Mini board. Telegram bot for Wake-on-LAN, shutdown and reboot of a PC.", normal))
story.append(Spacer(1, 0.3*cm))

story.append(Paragraph("1. What you need", h))
story.append(ListFlowable([
    ListItem(Paragraph("ESP32-C3 Super Mini board", normal)),
    ListItem(Paragraph("3 LEDs", normal)),
    ListItem(Paragraph("One 330 ohm resistor (common to ground)", normal)),
    ListItem(Paragraph("Button (tactile) for Wi-Fi settings reset", normal)),
    ListItem(Paragraph("Wires, breadboard", normal)),
    ListItem(Paragraph("Windows PC for flashing", normal)),
], bulletType="bullet"))
story.append(Spacer(1, 0.2*cm))

story.append(Paragraph("2. Wiring", h))
story.append(RLImage(os.path.join(OUT, "wiring_en.png"), width=16*cm, height=9.3*cm))
story.append(Paragraph("GPIO5, GPIO6, GPIO7 to LED anodes. Common ground of LEDs through one 330 ohm resistor to GND. GPIO3 button to GND. Power and flashing over USB.", normal))
story.append(Spacer(1, 0.2*cm))

story.append(Paragraph("3. Flashing", h))
story.append(ListFlowable([
    ListItem(Paragraph("Connect the board over USB.", normal)),
    ListItem(Paragraph("Run AcetoneWolBotFlasher.exe.", normal)),
    ListItem(Paragraph("The program finds the ESP32-C3 board by itself.", normal)),
    ListItem(Paragraph("Click \"Flash\" and wait.", normal)),
], bulletType="1"))
story.append(Spacer(1, 0.2*cm))

story.append(Paragraph("4. Setup through web page", h))
story.append(RLImage(os.path.join(OUT, "webui_en.png"), width=14*cm, height=8.4*cm))
story.append(ListFlowable([
    ListItem(Paragraph("After flashing the board starts access point ESP-WOL-Setup, password wolbot123.", normal)),
    ListItem(Paragraph("Connect to it and open http://192.168.4.1/", normal)),
    ListItem(Paragraph("Enter Wi-Fi SSID and password, PC name, PC MAC, bot token and Chat ID.", normal)),
    ListItem(Paragraph("Click \"Save and reboot\".", normal)),
    ListItem(Paragraph("Bot token and Chat ID are not cleared by the reset button.", normal)),
], bulletType="1"))
story.append(Spacer(1, 0.2*cm))

story.append(Paragraph("5. PC agent install", h))
story.append(ListFlowable([
    ListItem(Paragraph("On the managed PC run install_pc_agent.cmd (or the button in the flasher).", normal)),
    ListItem(Paragraph("The script asks for admin rights and installs WOLBotAgent service.", normal)),
    ListItem(Paragraph("The service listens on UDP port 8766 and runs commands by MAC address.", normal)),
], bulletType="1"))
story.append(Spacer(1, 0.2*cm))

story.append(Paragraph("6. Bot usage", h))
story.append(Paragraph("In Telegram send /start or /menu. Buttons: refresh status, wake, reboot, shutdown. Commands: /wake, /shutdown, /reboot, /status, /id, /help.", normal))
story.append(Spacer(1, 0.2*cm))

story.append(Paragraph("7. Wi-Fi settings reset", h))
story.append(Paragraph("Hold the GPIO3 button for at least 10 seconds. Only SSID, password and MAC are cleared. Bot token and Chat ID stay. The board reboots and starts the access point again.", normal))
story.append(Spacer(1, 0.2*cm))

story.append(Paragraph("8. LED indication", h))
story.append(ListFlowable([
    ListItem(Paragraph("GPIO5 (LED_OK): on when link is healthy.", normal)),
    ListItem(Paragraph("GPIO6 (LED_CMD): blinks 0.3 s when a command arrives.", normal)),
    ListItem(Paragraph("GPIO7 (LED_ERR): blinks when link is down.", normal)),
    ListItem(Paragraph("When holding the reset button GPIO6 blinks; after reset all three LEDs stay on for 0.6 s.", normal)),
], bulletType="bullet"))

doc.build(story)
print("PDF saved to", pdf_path)

import os
import sys

try:
    import serial.tools.list_ports
except Exception:
    serial = None

import esptool

def base_dir():
    if getattr(sys, "frozen", False):
        return sys._MEIPASS
    return os.path.dirname(os.path.abspath(__file__))

def main():
    print("AcetoneWolBotFlasher - ESP32-C3 firmware flasher")
    print()

    bd = base_dir()
    bootloader = os.path.join(bd, "bootloader.bin")
    partitions = os.path.join(bd, "partitions.bin")
    firmware = os.path.join(bd, "firmware.bin")

    for f in (bootloader, partitions, firmware):
        if not os.path.exists(f):
            print("Missing file: " + f)
            input("Press Enter to exit...")
            return 1

    ports = []
    if serial is not None:
        ports = [p.device for p in serial.tools.list_ports.comports()]
    if not ports:
        print("No COM ports found automatically.")
        manual = input("Enter COM port (e.g. COM3): ").strip()
        if not manual:
            input("Press Enter to exit...")
            return 1
        ports = [manual]

    print("Available COM ports:")
    for i, p in enumerate(ports, 1):
        print("  %d. %s" % (i, p))
    choice = input("Choose port number (default 1): ").strip()
    idx = 0
    if choice:
        try:
            n = int(choice)
            if 1 <= n <= len(ports):
                idx = n - 1
        except ValueError:
            pass
    port = ports[idx]
    print("Using " + port)
    print()

    args = [
        "--chip", "esp32c3",
        "--port", port,
        "--baud", "460800",
        "write_flash", "-z",
        "0x0", bootloader,
        "0x8000", partitions,
        "0x10000", firmware,
    ]

    try:
        esptool.main(args)
    except SystemExit as e:
        if e.code not in (0, None):
            print()
            print("Flashing failed, exit code " + str(e.code))
            input("Press Enter to exit...")
            return 1
    except Exception as e:
        print()
        print("Flashing failed: " + str(e))
        input("Press Enter to exit...")
        return 1

    print()
    print("Flashing completed successfully.")
    input("Press Enter to exit...")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())

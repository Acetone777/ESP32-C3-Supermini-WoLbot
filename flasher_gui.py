import os
import sys
import threading
import queue
import subprocess
import ctypes

try:
    import tkinter as tk
    from tkinter import ttk, messagebox
except Exception as e:
    print("tkinter not available:", e)
    raise

import serial.tools.list_ports
import esptool

def base_dir():
    if getattr(sys, "frozen", False):
        return sys._MEIPASS
    return os.path.dirname(os.path.abspath(__file__))

LOGQ = queue.Queue()

class App:
    def __init__(self, root):
        self.root = root
        root.title("AcetoneWolBotFlasher")
        root.geometry("640x420")

        frm = ttk.Frame(root, padding=10)
        frm.pack(fill="both", expand=True)

        ttk.Label(frm, text="AcetoneWolBotFlasher - ESP32-C3", font=("Segoe UI", 12, "bold")).pack(anchor="w")
        self.status = ttk.Label(frm, text="Готово к поиску платы.")
        self.status.pack(anchor="w", pady=(4, 8))

        btns = ttk.Frame(frm)
        btns.pack(fill="x", pady=4)
        self.btn_find = ttk.Button(btns, text="Найти плату", command=self.find_board)
        self.btn_find.pack(side="left", padx=(0, 6))
        self.btn_flash = ttk.Button(btns, text="Прошить", command=self.flash, state="disabled")
        self.btn_flash.pack(side="left", padx=(0, 6))
        self.btn_agent = ttk.Button(btns, text="Установить агент ПК", command=self.install_agent)
        self.btn_agent.pack(side="left", padx=(0, 6))

        self.text = tk.Text(frm, height=18, wrap="word")
        self.text.pack(fill="both", expand=True, pady=(8, 0))
        self.text.configure(state="disabled")

        self.board_port = None
        self.root.after(100, self._poll_log)
        self.root.after(200, self.find_board)

    def log(self, msg):
        LOGQ.put(msg)

    def _poll_log(self):
        try:
            while True:
                msg = LOGQ.get_nowait()
                self.text.configure(state="normal")
                self.text.insert("end", msg + "\n")
                self.text.see("end")
                self.text.configure(state="disabled")
        except queue.Empty:
            pass
        self.root.after(100, self._poll_log)

    def find_board(self):
        self.btn_find.configure(state="disabled")
        self.btn_flash.configure(state="disabled")
        self.status.configure(text="Поиск платы...")
        self.log("Поиск ESP32-C3...")
        threading.Thread(target=self._find_worker, daemon=True).start()

    def _find_worker(self):
        ports = [p.device for p in serial.tools.list_ports.comports()]
        esp = None
        try:
            esp = esptool.connect_first_available(ports, None, 3, 115200, "esp32c3")
        except Exception as e:
            self.log("Ошибка поиска: " + str(e))
        if esp is None:
            self.board_port = None
            self.status.configure(text="Плата не найдена.")
            self.log("Плата не найдена. Подключите ESP32-C3 и нажмите «Найти плату».")
        else:
            self.board_port = getattr(esp, "serial_port", None) or getattr(esp, "_port", None)
            if hasattr(self.board_port, "port"):
                self.board_port = self.board_port.port
            try:
                esp._port.close()
            except Exception:
                pass
            self.status.configure(text="Найдена плата: " + str(self.board_port))
            self.log("Найдена плата на " + str(self.board_port))
            self.btn_flash.configure(state="normal")
        self.btn_find.configure(state="normal")

    def flash(self):
        if not self.board_port:
            messagebox.showwarning("Нет платы", "Сначала найдите плату.")
            return
        bd = base_dir()
        bootloader = os.path.join(bd, "bootloader.bin")
        partitions = os.path.join(bd, "partitions.bin")
        firmware = os.path.join(bd, "firmware.bin")
        for f in (bootloader, partitions, firmware):
            if not os.path.exists(f):
                messagebox.showerror("Файл не найден", f)
                return
        self.btn_flash.configure(state="disabled")
        self.status.configure(text="Прошивка...")
        self.log("Начало прошивки на " + str(self.board_port))
        threading.Thread(target=self._flash_worker, args=(self.board_port, bootloader, partitions, firmware), daemon=True).start()

    def _flash_worker(self, port, bootloader, partitions, firmware):
        args = [
            "--chip", "esp32c3",
            "--port", port,
            "--baud", "460800",
            "write_flash", "-z",
            "0x0", bootloader,
            "0x8000", partitions,
            "0x10000", firmware,
        ]
        # capture esptool output
        import io
        old_stdout = sys.stdout
        old_stderr = sys.stderr
        buf = io.StringIO()
        sys.stdout = buf
        sys.stderr = buf
        rc = 0
        try:
            esptool.main(args)
        except SystemExit as e:
            rc = e.code if e.code is not None else 0
        except Exception as e:
            rc = 1
            self.log("Ошибка: " + str(e))
        finally:
            sys.stdout = old_stdout
            sys.stderr = old_stderr
        for line in buf.getvalue().splitlines():
            self.log(line)
        if rc not in (0, None):
            self.status.configure(text="Ошибка прошивки.")
            self.log("Прошивка не удалась, код " + str(rc))
        else:
            self.status.configure(text="Прошивка завершена.")
            self.log("Прошивка завершена успешно.")
        self.btn_flash.configure(state="normal")

    def install_agent(self):
        bd = base_dir()
        src = os.path.join(bd, "install_pc_agent.cmd")
        if not os.path.exists(src):
            messagebox.showerror("Файл не найден", src)
            return
        tmp = os.path.join(os.environ.get("TEMP", "C:\\Temp"), "install_pc_agent.cmd")
        try:
            with open(src, "rb") as f, open(tmp, "wb") as out:
                out.write(f.read())
        except Exception as e:
            messagebox.showerror("Ошибка", str(e))
            return
        self.log("Запуск install_pc_agent.cmd (запрос прав администратора)...")
        try:
            ctypes.windll.shell32.ShellExecuteW(None, "runas", "cmd.exe", '/c "%s"' % tmp, None, 1)
        except Exception as e:
            messagebox.showerror("Ошибка", str(e))

def main():
    root = tk.Tk()
    App(root)
    root.mainloop()

if __name__ == "__main__":
    main()

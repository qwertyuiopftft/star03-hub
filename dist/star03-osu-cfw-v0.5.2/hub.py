"""Desktop front end. Keep all device operations in star03_flasher."""
import contextlib
import queue
import threading
import tkinter as tk
from tkinter import messagebox, ttk

import star03_flasher as fw


class Hub:
    def __init__(self, root):
        self.root = root
        root.title("Star03 HUB  /  " + fw.VERSION)
        root.configure(bg="#101119", padx=24, pady=20)
        root.minsize(660, 510)
        root.protocol("WM_DELETE_WINDOW", self.close)
        self.events = queue.Queue()
        self.busy = False
        self.checked = False
        self.keys = [p["key"] for p in fw.load_manifest()["profiles"]]
        self.label("STAR 03 V2    /    M708 V2", 11, "#a4ffda")
        self.status = self.label("Check your tablet", 22, "#ffffff")
        self.label("Close tablet drivers and move the pen at least 5 cm away before checking.", 11)
        self.label("Keep USB connected. The check reboots the tablet without writing firmware.", 11)
        row = tk.Frame(root, bg="#101119")
        row.pack(fill="x", pady=16)
        self.check = tk.Button(row, text="Check tablet", command=lambda: self.start(None),
                               bg="#a4ffda", fg="#101119", padx=12, pady=6)
        self.check.pack(side="left")
        self.choice = ttk.Combobox(row, state="readonly", width=36, values=[
            p["key"] + "   /   " + p["title"].split(" — ")[-1]
            for p in fw.load_manifest()["profiles"]])
        self.choice.current(self.keys.index("p8"))
        self.choice.pack(side="left", padx=12, fill="x", expand=True)
        self.write_btn = tk.Button(row, text="Install…", state="disabled", padx=12, pady=6,
                                   command=lambda: self.start(self.keys[self.choice.current()]))
        self.write_btn.pack(side="right")
        self.log = tk.Text(root, bg="#191b26", fg="#e3e5f1", height=14, width=76,
                           relief="flat", padx=10, pady=10, wrap="word", state="disabled")
        self.log.pack(expand=True, fill="both")
        self.label("OpenTabletDriver   /   Restart after reconnecting. Keep your area and rotation.", 10)
        root.after(80, self.poll)

    def label(self, text, size, color="#b9bdd2"):
        label = tk.Label(self.root, text=text, bg="#101119", fg=color, font=("Segoe UI", size),
                         anchor="w", wraplength=610, justify="left")
        label.pack(fill="x", pady=3)
        return label

    def close(self):
        if not self.busy:
            self.root.destroy()
        else:
            messagebox.showinfo("Star03", "Wait for the operation to finish. Keep USB connected.")

    def write(self, text):
        self.events.put(("log", text))
        return len(text)

    def flush(self):
        pass

    def start(self, key):
        if self.busy or (key and not self.checked):
            return
        if key and not messagebox.askokcancel("Install " + key,
                "Replace the current firmware with " + key + "?\n"
                "Move the pen at least 5 cm away. Do not unplug USB.\n"
                "An interrupted update can leave the tablet in recovery mode.", default="cancel"):
            return
        self.busy = True
        self.checked = False
        self.status.config(text="Installing " + key if key else "Checking hardware…")
        for control in (self.check, self.choice, self.write_btn):
            control.config(state="disabled")
        threading.Thread(target=self.run, args=(key,)).start()

    def run(self, key):
        try:
            with contextlib.redirect_stdout(self), contextlib.redirect_stderr(self):
                fw.TOOL = fw.tool_path()
                if key:
                    if fw.flash_profile(key, yes=True):
                        raise RuntimeError("Update incomplete. See the log and keep USB connected.")
                elif fw.check_device()["devid"] != fw.TARGET_DEVID:
                    raise RuntimeError("Unverified hardware")
            self.events.put(("installed" if key else "checked", key))
        except Exception as exc:
            self.events.put(("error", str(exc)))

    def poll(self):
        for _ in range(200):
            try:
                event, value = self.events.get_nowait()
            except queue.Empty:
                break
            if event in ("error", "log"):
                self.log.config(state="normal")
                self.log.insert("end", value + ("\n" if event == "error" else ""))
                self.log.see("end")
                self.log.config(state="disabled")
            if event != "log":
                self.busy = False
                self.checked = event == "checked"
                self.check.config(state="normal")
                self.choice.config(state="readonly")
                self.write_btn.config(state="normal" if self.checked else "disabled")
                self.status.config(text={"checked":"Chip verified  /  0x26A02053",
                                         "installed":"Firmware installed  /  " + str(value),
                                         "error":"Stopped  /  Check the log"}[event])
        self.root.after(80, self.poll)


if __name__ == "__main__":
    window = tk.Tk()
    Hub(window)
    window.mainloop()

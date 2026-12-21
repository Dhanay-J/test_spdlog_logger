import sys
import tkinter as tk
from tkinter import scrolledtext
from pathlib import Path

# Load the compiled extension from build/.
sys.path.insert(0, str(Path(__file__).resolve().parent / "build"))

import logger_module


class LoggerGUI:

    POLL_INTERVAL = 50
    MAX_LOGS_PER_POLL = 200

    def __init__(self, root: tk.Tk):
        self.root = root

        self.root.title("C++ Application")
        self.root.geometry("700x450")
        self.root.protocol("WM_DELETE_WINDOW", self.close)

        self.running = True
        self.poll_job = None

        # Log display
        self.log_area = scrolledtext.ScrolledText(
            root,
            wrap=tk.WORD,
            state=tk.DISABLED
        )
        self.log_area.pack(
            fill=tk.BOTH,
            expand=True,
            padx=8,
            pady=8
        )

        # Controls
        controls = tk.Frame(root)
        controls.pack(fill=tk.X, padx=8, pady=(0, 8))

        tk.Label(controls, text="Number:").pack(side=tk.LEFT)

        self.num_entry = tk.Entry(controls, width=12)
        self.num_entry.insert(0, "42")
        self.num_entry.pack(side=tk.LEFT, padx=5)

        tk.Button(
            controls,
            text="Log",
            command=self.on_log
        ).pack(side=tk.LEFT)

        tk.Button(
            controls,
            text="Clear",
            command=self.clear_log
        ).pack(side=tk.LEFT, padx=5)

        # Initialize C++ logging.
        logger_module.initialize_logging()

        # Start polling.
        self.poll_logs()

    def append_logs(self, messages: list[str]):
        if not messages:
            return

        self.log_area.configure(state=tk.NORMAL)

        self.log_area.insert(
            tk.END,
            "\n".join(messages) + "\n"
        )

        self.log_area.see(tk.END)
        self.log_area.configure(state=tk.DISABLED)

    def poll_logs(self):
        if not self.running:
            return

        messages = logger_module.get_logs(
            self.MAX_LOGS_PER_POLL
        )

        self.append_logs(messages)

        self.poll_job = self.root.after(
            self.POLL_INTERVAL,
            self.poll_logs
        )

    def on_log(self):
        try:
            number = int(self.num_entry.get())
        except ValueError:
            number = 0

        logger_module.log_hello(number)

    def clear_log(self):
        logger_module.clear_logs()

        self.log_area.configure(state=tk.NORMAL)
        self.log_area.delete("1.0", tk.END)
        self.log_area.configure(state=tk.DISABLED)

    def close(self):
        self.running = False

        if self.poll_job is not None:
            self.root.after_cancel(self.poll_job)

        self.root.destroy()


if __name__ == "__main__":
    root = tk.Tk()
    app = LoggerGUI(root)
    root.mainloop()
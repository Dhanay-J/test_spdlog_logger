import sys
import tkinter as tk
from tkinter import scrolledtext

sys.path.insert(0, "build")

import logger_module


class LoggerGUI:
    POLL_INTERVAL = 50       # milliseconds
    MAX_LOGS_PER_POLL = 200

    def __init__(self, root: tk.Tk):
        self.root = root
        self.root.title("spdlog Tkinter Demo")
        self.root.geometry("640x420")

        self.running = True
        self.poll_job = None

        self.root.protocol("WM_DELETE_WINDOW", self.close)

        # Log output area
        self.log_area = scrolledtext.ScrolledText(
            root,
            wrap=tk.WORD,
            state=tk.DISABLED,
            height=15
        )
        self.log_area.pack(
            fill=tk.BOTH,
            expand=True,
            padx=8,
            pady=8
        )

        # Input and buttons
        frame = tk.Frame(root)
        frame.pack(fill=tk.X, padx=8, pady=(0, 8))

        tk.Label(frame, text="Number:").pack(side=tk.LEFT)

        self.num_entry = tk.Entry(frame, width=10)
        self.num_entry.insert(0, "42")
        self.num_entry.pack(side=tk.LEFT, padx=(4, 8))

        tk.Button(
            frame,
            text="Log",
            command=self.on_log
        ).pack(side=tk.LEFT)

        tk.Button(
            frame,
            text="Clear",
            command=self.clear_log
        ).pack(side=tk.LEFT, padx=(4, 0))

        # Initialize the C++ logger.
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

        # Retrieve messages from the C++ queue.
        messages = logger_module.get_logs(
            self.MAX_LOGS_PER_POLL
        )

        self.append_logs(messages)

        self.poll_job = self.root.after(
            self.POLL_INTERVAL,
            self.poll_logs
        )

    def clear_log(self):
        self.log_area.configure(state=tk.NORMAL)
        self.log_area.delete("1.0", tk.END)
        self.log_area.configure(state=tk.DISABLED)

        logger_module.clear_logs()

    def on_log(self):
        try:
            num = int(self.num_entry.get())
        except ValueError:
            num = 0

        # C++ logs are added to the queue.
        # The next polling cycle displays them.
        logger_module.log_hello(num)

    def close(self):
        self.running = False

        if self.poll_job is not None:
            self.root.after_cancel(self.poll_job)

        self.root.destroy()


if __name__ == "__main__":
    root = tk.Tk()
    app = LoggerGUI(root)
    root.mainloop()
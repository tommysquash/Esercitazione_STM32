import serial
import queue
import collections
import tkinter as tk
from tkinter import messagebox
import matplotlib.pyplot as plt
from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg, NavigationToolbar2Tk
import numpy as np
import threading


# ──────────────────────────────────────────────
# LETTURA SERIALE (COM)
# ──────────────────────────────────────────────

class MicrophoneSensor:
    """Gestisce la lettura reale dal microfono tramite seriale (Nucleo STM32)"""

    def __init__(self, port="COM9", baudrate=921600):
        self.port = port
        self.baudrate = baudrate
        self.audio_queue = queue.Queue()
        self.serial_conn = None
        self.running = False
        self.thread = None

    def start(self):
        try:
            self.serial_conn = serial.Serial(self.port, self.baudrate, timeout=1)
            self.running = True
            self.thread = threading.Thread(target=self._read_serial_loop)
            self.thread.daemon = True
            self.thread.start()
            print(f"Connesso alla Nucleo su {self.port} a {self.baudrate} baud.")
        except serial.SerialException as e:
            print(f"ERRORE: Impossibile aprire la porta seriale {self.port}: {e}")
            messagebox.showerror("Errore Seriale",
                                 f"Non riesco ad aprire {self.port}.\n"
                                 f"Controlla che la scheda sia collegata e che la porta sia corretta.")

    def stop(self):
        self.running = False
        if self.serial_conn and self.serial_conn.is_open:
            self.serial_conn.close()
            print("Porta seriale chiusa.")

    def _read_serial_loop(self):
        chunk_size_bytes = 256
        while self.running and self.serial_conn.is_open:
            try:
                raw_data = self.serial_conn.read(chunk_size_bytes)
                if len(raw_data) == chunk_size_bytes:
                    dt = np.dtype('<u2')
                    audio_chunk = np.frombuffer(raw_data, dtype=dt)
                    audio_chunk_float = audio_chunk.astype(np.float32)
                    audio_chunk_centered = audio_chunk_float - np.mean(audio_chunk_float)
                    try:
                        self.audio_queue.put_nowait(audio_chunk_centered)
                    except queue.Full:
                        pass
            except serial.SerialException:
                print("Connessione seriale persa durante la lettura.")
                self.running = False
                break


# ──────────────────────────────────────────────
# FINESTRA OSCILLOSCOPIO
# ──────────────────────────────────────────────

class OscilloscopeApp:
    """Finestra principale con waveform live dei dati grezzi ADC"""

    def __init__(self):
        self.raw_audio_history = collections.deque(maxlen=4000)
        self.mic_sensor = MicrophoneSensor(port="COM9", baudrate=921600)

        self.root = tk.Tk()
        self.root.title("Oscilloscopio - Rumore Ambientale")
        self.root.geometry("1000x700")
        self.root.configure(bg='#1a1a1a')
        self.root.protocol("WM_DELETE_WINDOW", self._on_closing)

        tk.Label(self.root, text="LIVE WAVEFORM - Rumore Ambientale",
                 font=('Consolas', 18, 'bold'), bg='#1a1a1a', fg='#00ff00').pack(pady=10)

        plot_frame = tk.Frame(self.root, bg='#1a1a1a')
        plot_frame.pack(fill='both', expand=True, padx=10, pady=10)

        self.fig, self.ax = plt.subplots(figsize=(10, 5), facecolor='#1a1a1a')
        self.ax.set_facecolor('black')

        self.line, = self.ax.plot([], [], color='#00ff00', linewidth=1)

        self.ax.set_title("Dati Grezzi ADC (Centrati)", color='#00ff00', fontfamily='Consolas')
        self.ax.set_ylabel("Ampiezza (12-bit scala)", color='#00ff00')
        self.ax.set_xlabel("Campioni Time-Domain", color='#00ff00')
        self.ax.set_ylim(-2500, 2500)
        self.ax.tick_params(colors='#00ff00', which='both', labelsize=8)
        self.ax.grid(True, color='#333333', linestyle='--')
        for spine in self.ax.spines.values():
            spine.set_color('#00ff00')

        self.canvas = FigureCanvasTkAgg(self.fig, master=plot_frame)
        self.canvas.get_tk_widget().pack(fill='both', expand=True)

        self.toolbar = NavigationToolbar2Tk(self.canvas, plot_frame)
        self.toolbar.update()
        self.toolbar.pack(side=tk.BOTTOM, fill=tk.X)

    def _poll_microphone(self):
        try:
            while True:
                data_chunk = self.mic_sensor.audio_queue.get_nowait()
                self.raw_audio_history.extend(data_chunk)
        except queue.Empty:
            pass

        data = list(self.raw_audio_history)
        if data:
            x = np.arange(len(data))
            self.line.set_data(x, data)
            self.ax.set_xlim(0, max(10, len(data)))
            self.canvas.draw_idle()

        self.root.after(50, self._poll_microphone)  # ~20 FPS

    def run(self):
        self.root.after(500, self._start)
        self.root.mainloop()

    def _start(self):
        self.mic_sensor.start()
        self._poll_microphone()

    def _on_closing(self):
        self.mic_sensor.stop()
        plt.close(self.fig)
        self.root.destroy()


if __name__ == "__main__":
    app = OscilloscopeApp()
    app.run()
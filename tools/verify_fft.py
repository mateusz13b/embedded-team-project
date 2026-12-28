"""Krok 9a: porovnanie log-spektra jedneho ramca z MCU s referenciou v Pythone.

Protokol: PC posle 'f' -> doska vezme dalsich 512 vzoriek (int16), spocita
log1p(|FFT(Hann * x/32768)|) a posle: 512 x int16 | 257 x float32 | uint32 cykly.
Referencia = rovnaky vypocet ako notebook (tf.signal.stft: frame 512, fft 512,
periodic Hann, bez normalizacie, log1p) – tu cez numpy.
Instalacia: pip install pyserial numpy (matplotlib volitelne)
"""
import sys
import numpy as np
import serial

PORT, BAUD = "COM3", 921600
N, BINS, F_CPU = 512, 257, 64_000_000
SIZE = N * 2 + BINS * 4 + 4


def read_frame():
    with serial.Serial(PORT, BAUD, timeout=3) as s:
        s.reset_input_buffer()
        s.write(b"f")
        return s.read(SIZE)


data = open(sys.argv[1], "rb").read() if len(sys.argv) > 1 else read_frame()
if len(data) != SIZE:
    raise SystemExit(f"Received {len(data)} of {SIZE} bytes - je doska nahrata novym firmverom?")

frame = np.frombuffer(data[:N * 2], "<i2")
spec_mcu = np.frombuffer(data[N * 2:N * 2 + BINS * 4], "<f4")
cycles = int.from_bytes(data[-4:], "little")

x = frame / 32768.0                                  # int16 -> -1..1 (ako notebook)
n = np.arange(N)
w = 0.5 - 0.5 * np.cos(2 * np.pi * n / N)            # periodic Hann
spec_ref = np.log1p(np.abs(np.fft.rfft(x * w, N)))   # 257 hodnot

diff = np.abs(spec_ref - spec_mcu)
print(f"Frame: min {frame.min()} max {frame.max()}")
print(f"Spektrum: max {spec_ref.max():.4f} (bin {spec_ref.argmax()} = {spec_ref.argmax() * 16000 / N:.0f} Hz)")
print(f"Max rozdiel MCU vs Python: {diff.max():.2e} (bin {diff.argmax()})")
print("OK - zhoda" if diff.max() < 1e-3 else "POZOR - rozdiel je velky")
print(f"Cas vypoctu na MCU: {cycles} cyklov = {cycles / F_CPU * 1e3:.2f} ms (rozpocet: 16 ms na ramec)")

try:
    import matplotlib.pyplot as plt
    f = np.arange(BINS) * 16000 / N
    plt.plot(f, spec_ref, label="Python (numpy)")
    plt.plot(f, spec_mcu, "--", label="MCU")
    plt.xlabel("Frekvencia [Hz]"); plt.ylabel("log1p(|FFT|)"); plt.legend(); plt.grid(alpha=.3)
    plt.title("Log-spektrum jedneho ramca")
    plt.show()
except ImportError:
    pass
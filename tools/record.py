"""Nahra zvuk z dosky (NUCLEO-F303K8 + MAX9814) cez UART a ulozi ho ako WAV.

Protokol (musi sediet s firmverom):
  - USART2 921600 Bd, 8N1 (ST-LINK virtualny COM port)
  - PC posle znak 'r' -> doska posle REC_SAMPLES vzoriek int16 little-endian
  - vzorkovanie 16 kHz (TIM2), mono

Instalacia: pip install pyserial numpy
Spustenie:  python record.py            (pred spustenim zatvor terminal, ktory drzi COM port)
"""
import time
import wave

import numpy as np
import serial

PORT, BAUD = "COM3", 921600
SR, SECONDS = 16000, 1          # SECONDS musi sediet s REC_SAMPLES vo firmveri (od kroku 8: 1 s)
N = SR * SECONDS
OUT = "rec.wav"

with serial.Serial(PORT, BAUD, timeout=SECONDS + 2) as s:
    for i in (3, 2, 1):
        print(i)
        time.sleep(1)
    print("HOVOR!")
    s.reset_input_buffer()      # zahod stare bajty, aby prvy prijaty bajt bol zaciatok vzorky
    s.write(b"r")               # prikaz na nahravanie
    data = s.read(N * 2)        # N vzoriek po 2 bajtoch
print("Koniec nahravania")

if len(data) != N * 2:
    raise SystemExit(f"Received only {len(data)} of {N * 2} bytes - je doska nahrata novym firmverom?")

pcm = np.frombuffer(data, dtype="<i2")   # little-endian int16 (Cortex-M je little-endian)

with wave.open(OUT, "wb") as w:
    w.setnchannels(1)       # mono
    w.setsampwidth(2)       # 16 bit
    w.setframerate(SR)      # 16 kHz
    w.writeframes(pcm.tobytes())

print(f"Saved {OUT}: {len(pcm)} samples, min {pcm.min()}, max {pcm.max()}")

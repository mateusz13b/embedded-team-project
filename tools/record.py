import serial, wave, sys
from pathlib import Path
import numpy as np

PORT, BAUD, SR = "COM3", 921600, 16000
N = SR * 1                                    # 1 s, ako REC_SAMPLES

label = sys.argv[1] if len(sys.argv) > 1 else "test"   # napr. forward, left...
out = Path("clips") / label
out.mkdir(parents=True, exist_ok=True)
i = len(list(out.glob("*.wav")))

with serial.Serial(PORT, BAUD, timeout=None) as s:     # timeout=None: cakaj, kym nestlacis
    s.reset_input_buffer()
    try:
        while True:
            print(f"[{label}] Stlac tlacidlo a povedz slovo...")
            data = s.read(N * 2)
            pcm = np.frombuffer(data, dtype="<i2")
            path = out / f"{label}_{i:03d}.wav"
            with wave.open(str(path), "wb") as w:
                w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
                w.writeframes(pcm.tobytes())
            print(f"  Saved {path}  min {pcm.min()} max {pcm.max()}")
            i += 1
    except KeyboardInterrupt:
        print("Koniec")
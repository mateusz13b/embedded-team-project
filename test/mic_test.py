"""Say a command into the microphone and see what the INT8 TFLite model hears.

Setup: python -m pip install sounddevice
Run:   python test/mic_test.py
       python test/mic_test.py --device 1     (list devices: python -m sounddevice)

Recordings stay in memory and are never saved.
"""

import argparse
from array import array
import json
from pathlib import Path

import numpy as np
import sounddevice as sd
import tensorflow as tf

from convert_audio import fit_one_second

ARTIFACTS = Path(__file__).resolve().parent.parent / "artifacts"
RECORD_SECONDS = 2.5
THRESHOLD_DB = -50


class Recognizer:
    def __init__(self):
        self.metadata = json.loads((ARTIFACTS / "metadata.json").read_text(encoding="utf-8"))
        self.interpreter = tf.lite.Interpreter(model_path=str(ARTIFACTS / "voice_commands_int8.tflite"))
        self.interpreter.allocate_tensors()
        self.input = self.interpreter.get_input_details()[0]
        self.output = self.interpreter.get_output_details()[0]

    def model_input(self, samples):
        """Turn a one-second PCM16 clip into the INT8 spectrogram the model expects."""
        settings = self.metadata["features"]
        stft = tf.signal.stft(
            np.asarray(samples, dtype=np.float32) / 32768,
            frame_length=settings["frame_length"],
            frame_step=settings["frame_step"],
            fft_length=settings["fft_length"],
            window_fn=tf.signal.hann_window,
        )
        features = np.log1p(np.abs(stft.numpy()))[np.newaxis, ..., np.newaxis]
        scale, zero_point = self.input["quantization"]
        return np.clip(np.rint(features / scale + zero_point), -128, 127).astype(np.int8)

    def predict(self, samples):
        """Return one score per class for a one-second PCM16 clip."""
        self.interpreter.set_tensor(self.input["index"], self.model_input(samples))
        self.interpreter.invoke()
        result = self.interpreter.get_tensor(self.output["index"])[0].astype(np.float32)
        scale, zero_point = self.output["quantization"]
        return (result - zero_point) * scale


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--device", type=int, help="Microphone number (default: system default).")
    args = parser.parse_args()

    recognizer = Recognizer()
    names = recognizer.metadata["class_names"]
    spoken = recognizer.metadata["spoken_commands"]
    rate = recognizer.metadata["audio"]["sample_rate_hz"]

    while input("\nPress Enter and speak (q + Enter to quit): ").strip().lower() != "q":
        print(f"Recording {RECORD_SECONDS} s...")
        audio = sd.rec(int(RECORD_SECONDS * rate), samplerate=rate, channels=1, dtype="int16", device=args.device)
        sd.wait()
        try:
            # "unknown" makes the trimmer keep the loudest second instead of rejecting long speech.
            clip, _ = fit_one_second(array("h", audio[:, 0].tobytes()), "unknown", THRESHOLD_DB)
        except ValueError:
            print("Nothing heard: speak louder or choose another microphone with --device.")
            continue
        scores = recognizer.predict(clip)
        best = names[int(np.argmax(scores))]
        print(f"==> {spoken[best]} ({best})" if spoken[best] else "==> no command")
        for name, score in zip(names, scores):
            print(f"    {name:10s} {score:5.2f} {'#' * int(score * 30)}")


if __name__ == "__main__":
    main()

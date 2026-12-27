"""Convert OGG files in six class folders to one-second PCM16 WAV files.

Setup: python -m pip install imageio-ffmpeg
Run:   python convert_audio.py
       python convert_audio.py --data-dir "path/to/data"

WAV files are written beside the OGG originals. Existing WAV files are skipped.
Only OGG files successfully converted and verified in this run are deleted.
Speech boundaries use a simple energy threshold; listen to results before training.
"""

import argparse
from array import array
import math
from pathlib import Path
import shutil
import subprocess
import sys
import wave


CLASS_NAMES = ("forward", "backward", "left", "right", "unknown", "noise")
SAMPLE_RATE = 16000
FRAME_SAMPLES = 320
MARGIN_SAMPLES = 640


def find_ffmpeg(explicit_path):
    if explicit_path:
        return explicit_path
    installed = shutil.which("ffmpeg")
    if installed:
        return installed
    try:
        import imageio_ffmpeg
    except ImportError as error:
        raise RuntimeError(
            "FFmpeg not found. Run: python -m pip install imageio-ffmpeg"
        ) from error
    return imageio_ffmpeg.get_ffmpeg_exe()


def decode_audio(path, ffmpeg):
    result = subprocess.run(
        [
            ffmpeg, "-nostdin", "-hide_banner", "-loglevel", "error",
            "-i", str(path), "-map", "0:a:0", "-ac", "1", "-ar", str(SAMPLE_RATE),
            "-c:a", "pcm_s16le", "-f", "s16le", "pipe:1",
        ],
        capture_output=True,
        check=True,
    )
    samples = array("h")
    samples.frombytes(result.stdout)
    if sys.byteorder != "little":
        samples.byteswap()
    if not samples:
        raise ValueError("The recording contains no audio samples.")
    return samples


def fit_one_second(samples, is_noise, threshold_db):
    if is_noise:
        start = max(0, (len(samples) - SAMPLE_RATE) // 2)
        clip = samples[start:start + SAMPLE_RATE]
    else:
        energies = []
        for start in range(0, len(samples), FRAME_SAMPLES):
            frame = samples[start:start + FRAME_SAMPLES]
            energies.append(math.sqrt(sum(value * value for value in frame) / len(frame)))
        threshold = max(32768 * 10 ** (threshold_db / 20), max(energies) * 0.03)
        active = [index for index, rms in enumerate(energies) if rms > threshold]
        if not active:
            raise ValueError("No clear speech detected; check volume or --threshold-db.")
        start = active[0] * FRAME_SAMPLES
        end = min(len(samples), (active[-1] + 1) * FRAME_SAMPLES)
        if end - start > SAMPLE_RATE:
            raise ValueError("Detected speech exceeds one second; trim or re-record manually.")
        margin = min(MARGIN_SAMPLES, (SAMPLE_RATE - (end - start)) // 2)
        clip = samples[max(0, start - margin):min(len(samples), end + margin)]

    padding = SAMPLE_RATE - len(clip)
    return array("h", [0]) * (padding // 2) + clip + array("h", [0]) * (padding - padding // 2)


def save_wav(path, samples):
    if sys.byteorder != "little":
        samples = array("h", samples)
        samples.byteswap()
    with path.open("xb") as output:
        with wave.open(output, "wb") as audio:
            audio.setnchannels(1)
            audio.setsampwidth(2)
            audio.setframerate(SAMPLE_RATE)
            audio.writeframes(samples.tobytes())
    with wave.open(str(path), "rb") as audio:
        if (
            audio.getnchannels() != 1
            or audio.getsampwidth() != 2
            or audio.getframerate() != SAMPLE_RATE
            or audio.getnframes() != SAMPLE_RATE
            or len(audio.readframes(SAMPLE_RATE)) != SAMPLE_RATE * 2
        ):
            raise OSError("Saved WAV verification failed; original OGG retained.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--data-dir", type=Path, default=Path(__file__).resolve().parent / "data")
    parser.add_argument("--ffmpeg", help="FFmpeg executable path, if not installed or bundled.")
    parser.add_argument(
        "--threshold-db", type=float, default=-50,
        help="Minimum speech energy in dBFS (default: -50). Lower for quiet recordings.",
    )
    args = parser.parse_args()
    if not -100 <= args.threshold_db <= 0:
        parser.error("--threshold-db must be between -100 and 0.")
    missing = [name for name in CLASS_NAMES if not (args.data_dir / name).is_dir()]
    if missing:
        parser.error(f"Missing class folders in {args.data_dir}: {', '.join(missing)}")
    try:
        ffmpeg = find_ffmpeg(args.ffmpeg)
    except RuntimeError as error:
        parser.error(str(error))

    converted = skipped = review = errors = 0
    for class_name in CLASS_NAMES:
        folder = args.data_dir / class_name
        recordings = sorted(path for path in folder.iterdir() if path.is_file() and path.suffix.lower() == ".ogg")
        print(f"\n{class_name}: {len(recordings)} OGG files")
        for source in recordings:
            destination = source.with_suffix(".wav")
            if destination.exists():
                print(f"  SKIP {source.name}: {destination.name} already exists")
                skipped += 1
                continue
            try:
                samples = decode_audio(source, ffmpeg)
                clip = fit_one_second(samples, class_name == "noise", args.threshold_db)
                save_wav(destination, clip)
                source.unlink()
            except ValueError as error:
                print(f"  REVIEW {source.name}: {error}")
                review += 1
            except subprocess.CalledProcessError as error:
                print(f"  ERROR {source.name}: {error.stderr.decode(errors='replace').strip()}")
                errors += 1
            except FileExistsError:
                print(f"  SKIP {source.name}: output already exists")
                skipped += 1
            except (OSError, wave.Error) as error:
                print(f"  ERROR {source.name}: {error}")
                errors += 1
            else:
                print(f"  OK {source.name} -> {destination.name}; original OGG deleted")
                converted += 1

    print(f"\nConverted: {converted}; existing: {skipped}; review: {review}; errors: {errors}")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())

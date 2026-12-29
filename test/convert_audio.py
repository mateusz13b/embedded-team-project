"""Convert OGG files in six class folders to one-second PCM16 WAV files.

Setup: python -m pip install imageio-ffmpeg
Run:   python convert_audio.py
       python convert_audio.py --data-dir "path/to/ogg" --output-dir "path/to/wav"

Reads test/data/<class>/*.ogg and writes data/<class>/*.wav by default.
The OGG originals are never changed or deleted. Existing WAV files are skipped;
delete a WAV file to convert its original again. Missing class folders are skipped.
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
# Speech threshold as a share of the loudest frame. Higher values are tried only
# when the detected span exceeds one second (breath, room noise, a quiet tail).
PEAK_SHARES = (0.03, 0.05, 0.08, 0.10)
# Last resort: keep the loudest second if nearly all energy is inside it and
# nothing loud is cut off. Clips made this way are reported as TRIMMED.
MIN_ENERGY_INSIDE = 0.94
MAX_PEAK_OUTSIDE = 0.25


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


def loudest_second(samples, energies, any_part):
    """Return the loudest second, or None if it would cut off audible speech."""
    frames = SAMPLE_RATE // FRAME_SAMPLES
    powers = [rms * rms for rms in energies]
    first = max(
        range(max(1, len(samples) // FRAME_SAMPLES - frames + 1)),
        key=lambda index: sum(powers[index:index + frames]),
    )
    inside = sum(powers[first:first + frames]) / sum(powers)
    outside = max(energies[:first] + energies[first + frames:], default=0) / max(energies)
    if not any_part and (inside < MIN_ENERGY_INSIDE or outside > MAX_PEAK_OUTSIDE):
        return None
    return samples[first * FRAME_SAMPLES:first * FRAME_SAMPLES + SAMPLE_RATE]


def fit_one_second(samples, class_name, threshold_db):
    """Return a one-second clip and whether it is a last-resort trim."""
    trimmed = False
    if class_name == "noise":
        start = max(0, (len(samples) - SAMPLE_RATE) // 2)
        clip = samples[start:start + SAMPLE_RATE]
    else:
        energies = []
        for start in range(0, len(samples), FRAME_SAMPLES):
            frame = samples[start:start + FRAME_SAMPLES]
            energies.append(math.sqrt(sum(value * value for value in frame) / len(frame)))
        for share in PEAK_SHARES:
            threshold = max(32768 * 10 ** (threshold_db / 20), max(energies) * share)
            active = [index for index, rms in enumerate(energies) if rms > threshold]
            if not active:
                raise ValueError("No clear speech detected; check volume or --threshold-db.")
            start = active[0] * FRAME_SAMPLES
            end = min(len(samples), (active[-1] + 1) * FRAME_SAMPLES)
            if end - start <= SAMPLE_RATE:
                break
        else:
            # Any part of an unknown word is still unknown speech.
            clip = loudest_second(samples, energies, any_part=class_name == "unknown")
            if clip is None:
                raise ValueError("Detected speech exceeds one second; trim or re-record manually.")
            trimmed = True
        if not trimmed:
            margin = min(MARGIN_SAMPLES, (SAMPLE_RATE - (end - start)) // 2)
            clip = samples[max(0, start - margin):min(len(samples), end + margin)]

    padding = SAMPLE_RATE - len(clip)
    clip = array("h", [0]) * (padding // 2) + clip + array("h", [0]) * (padding - padding // 2)
    return clip, trimmed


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
            raise OSError("Saved WAV verification failed; delete the WAV file and retry.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--data-dir", type=Path, default=Path(__file__).resolve().parent / "data",
                        help="Folder with OGG class folders (default: test/data).")
    parser.add_argument("--output-dir", type=Path, default=Path(__file__).resolve().parent.parent / "data",
                        help="Folder for WAV class folders (default: data in the project root).")
    parser.add_argument("--ffmpeg", help="FFmpeg executable path, if not installed or bundled.")
    parser.add_argument(
        "--threshold-db", type=float, default=-50,
        help="Minimum speech energy in dBFS (default: -50). Lower for quiet recordings.",
    )
    args = parser.parse_args()
    if not -100 <= args.threshold_db <= 0:
        parser.error("--threshold-db must be between -100 and 0.")
    missing = [name for name in CLASS_NAMES if not (args.data_dir / name).is_dir()]
    if len(missing) == len(CLASS_NAMES):
        parser.error(f"No class folders found in {args.data_dir}")
    try:
        ffmpeg = find_ffmpeg(args.ffmpeg)
    except RuntimeError as error:
        parser.error(str(error))

    converted = skipped = review = errors = 0
    for class_name in CLASS_NAMES:
        if class_name in missing:
            print(f"\n{class_name}: no folder in {args.data_dir}, skipped")
            continue
        folder = args.data_dir / class_name
        output_folder = args.output_dir / class_name
        output_folder.mkdir(parents=True, exist_ok=True)
        recordings = sorted(path for path in folder.iterdir() if path.is_file() and path.suffix.lower() == ".ogg")
        print(f"\n{class_name}: {len(recordings)} OGG files")
        for source in recordings:
            destination = output_folder / f"{source.stem}.wav"
            if destination.exists():
                print(f"  SKIP {source.name}: {destination.name} already exists")
                skipped += 1
                continue
            try:
                samples = decode_audio(source, ffmpeg)
                clip, trimmed = fit_one_second(samples, class_name, args.threshold_db)
                save_wav(destination, clip)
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
                print(f"  {'TRIMMED' if trimmed else 'OK'} {source.name} -> {destination.name}")
                converted += 1

    print(f"\nConverted: {converted}; existing: {skipped}; review: {review}; errors: {errors}")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())

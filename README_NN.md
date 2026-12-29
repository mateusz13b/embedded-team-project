# Dataset and neural network (PC part)

This branch turns voice recordings into a small INT8 TensorFlow Lite model that recognises four Slovak commands. The project as a whole is described in the [README on `main`](https://github.com/mateusz13b/embedded-team-project/blob/main/README.md).

```text
OGG recordings -> convert_audio.py -> 1 s WAV clips -> voice_commands.ipynb -> INT8 model -> mic_test.py / STM32
```

## Model outputs

| Index | Class | Spoken word |
| --- | --- | --- |
| 0 | `forward` | dopredu |
| 1 | `backward` | dozadu |
| 2 | `left` | vľavo |
| 3 | `right` | vpravo |
| 4 | `unknown` | anything else: other words, noise, silence |

There are **five** outputs, not the six listed in the project README: noise and silence are part of `unknown`. Index 4 must not show an arrow; `lcd/arrow.c` draws a sad face for it.

## Files

| File | Purpose |
| --- | --- |
| `test/convert_audio.py` | Prepares recordings for training |
| `voice_commands.ipynb` | Trains the network and exports the model |
| `test/mic_test.py` | Tries the exported model with a PC microphone |
| `artifacts/voice_commands_int8.tflite` | The model for the board |
| `test/make_reference.py` | Creates the reference header below from a WAV file |
| `artifacts/model_reference.h` | Known input and expected output for checking the board, made from a public English clip |
| `lcd/arrow.c`, `lcd/arrow.h` | Draws an arrow or a sad face for a model output |
| `artifacts/metadata.json` | Class order, spectrogram settings, quantization, file split |

The recordings are not in the repository because they are people's voices. Without them you can still run `mic_test.py`, but not the training.

## Setup

Python 3.11 or 3.12:

```text
python -m pip install tensorflow==2.20.0 numpy matplotlib sounddevice imageio-ffmpeg
```

## Try the model

```text
python test/mic_test.py
```

Press Enter, wait for `Recording 2.5 s...` and say one command. The script cuts out the spoken word, computes the same spectrogram as the notebook, runs the INT8 model and prints the result with the score of every class. Recordings are kept in memory only. If it hears nothing, list the microphones with `python -m sounddevice` and pass a number: `--device 1`.

## Prepare recordings

```text
python test/convert_audio.py
```

Reads `test/data/<class>/*.ogg` and writes mono 16 kHz 16-bit WAV clips, exactly one second long, to `data/<class>/`. The OGG originals are never changed. The script finds the word by its loudness and reports each file:

- `OK`: the word fits into one second.
- `TRIMMED`: only the loudest second was kept. Listen to these; a quiet ending may be cut off.
- `REVIEW`: the speech is too long. Trim it by hand or record it again.
- `SKIP`: the WAV already exists. Delete it to convert the recording again.

## Train

Run `voice_commands.ipynb` from top to bottom. It needs at least five WAV files in each class folder.

1. Each clip becomes a log spectrogram of shape (61, 257, 1).
2. A validation run on 80% of the files finds the best number of epochs and shows which commands get confused.
3. A new network is trained on all files for that number of epochs.
4. The network is converted to INT8 and saved to `artifacts/` with its metadata.

The network has three small convolution layers and 10,693 parameters. Classes are weighted because `unknown` has far more files than the commands.

## Current results

Trained for 51 epochs on 577 clips: 187 of our own command recordings, 7 of our own other words, 227 English words from Google Speech Commands, and 156 noise and silence clips.

| Check | Result |
| --- | --- |
| Commands in the validation run | 29 of 36 correct |
| Background noise not used in training | 189 of 195 recognised as `unknown` |
| Other English words not used in training | 173 of 240 recognised as `unknown` |

The first row comes from the validation run, the other two from the exported INT8 model. The split is by file, not by speaker, so expect worse results for new voices. About a quarter of other words still produce an arrow. The model is good enough to integrate on the board and can be retrained later without changing its inputs or outputs.

## Using the model on the STM32

- Import `voice_commands_int8.tflite` into STM32Cube.AI.
- The firmware must compute the same input: 16,000 samples at 16 kHz divided by 32768, periodic Hann window of 512, step 256, FFT 512, then `log(1 + magnitude)`, with no other normalisation.
- Convert the input to INT8 with the scale and zero point from `metadata.json`.
- Before testing with the microphone, include `model_reference.h`: feed `ref_input` to the network and compare the result with `ref_output`. A difference of a few units is normal. `ref_pcm` checks the spectrogram code the same way against `ref_input`.
- To show the result, call `arrow_draw(framebuffer, index)` from `lcd/arrow.c` with the index of the highest output. It needs a 480x272 RGB565 framebuffer; setting up LTDC and the memory for it is not included. Index 4 shows a sad face. Checked on a PC only.
- ST Edge AI Core 4.1 estimate for STM32H7: 10.6 KiB of Flash for the weights, 15.3 KiB of RAM including the input and output buffers, 1.84 million MACC. The runtime library, audio buffer and spectrogram code are extra. On 100 clips the generated C code gave exactly the same output as the TFLite model on a PC.
- Inference time and the total Flash and RAM have not been measured on the board yet.

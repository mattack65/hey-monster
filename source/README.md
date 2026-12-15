# Build Hey Monster!

The only build target is the Waveshare ESP32-S3-Touch-LCD-1.54-EN. For everyday installation, use the [prebuilt file](../firmware/).

## Build the complete image

Use Git, Python 3.11 and [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html). Run these commands from this directory in the PlatformIO Python environment. The first build downloads the board packages, libraries and Espressif speech components.

```sh
python tools/prepare_sr.py
pio run -e voice-waveshare
python tools/package.py
```

The output is `../firmware/hey-monster.bin` plus `../firmware/SHA256SUMS`. None of these commands flashes a device. If the PlatformIO packages directory is outside the default location, set `PLATFORMIO_PACKAGES_DIR` or install `esptool==4.9.0` in the Python environment.

- [prepare_sr.py](tools/prepare_sr.py) checks the ESP-SR revision, normalizes model text line endings and verifies the packed model against the known SHA-256 digest. It also writes [model_info.h](include/model_info.h) for the boot check.
- [build_sr.py](tools/build_sr.py) configures the build and links the ESP-SR libraries.
- [package.py](tools/package.py) checks the partition offsets, ESP image digests, erased gaps and model match before writing the combined file. Build timestamps can change the final binary checksum.

## Modify and relink Arduino-ESP32

The [matching Arduino source archive](arduino-esp32-2.0.17-source.zip) contains the Arduino core, board variant, project libraries and build scripts used for this image. The build used PlatformIO’s `framework-arduinoespressif32` package `3.20017.241212+sha.dcc1105b`, Xtensa ESP32-S3 GCC `8.4.0+2021r2-patch5` and esptool 4.9.0.

For an isolated build, set `PLATFORMIO_CORE_DIR` to a new directory before running the build above. Extract the archive into its `packages/framework-arduinoespressif32` directory, keeping the SDK and other installed files in place. Edit the library sources there, run `pio run -e voice-waveshare -t clean`, then repeat the build and packaging commands. The linker will use your modified library. Keep the resulting binary and checksum separate from the tested download.

## Check the controls

Run the same command and button tests that execute on the board at startup. For example, with a desktop C++ compiler after preparing the model, run the following commands.

```sh
c++ -std=c++11 -Iinclude tests/controls.cpp -o work/controls
./work/controls
```

Both failure counts should be zero. The tests cover wake order, cue timing, stale events, cancellation, cooldown, button bounce and timer wraparound. They cannot verify microphone performance or USB behavior on the actual machine.

## How the controller works

[application.cpp](src/application.cpp) feeds the on-board microphones into Espressif’s audio front end. English MultiNet7 detects three phrases. [CommandGate](include/command_gate.h) decides whether to accept each detection. While paused, the audio front end continues to run but the recognizer skips detection. No microphone audio is saved or sent off the board.

A successful sequence produces a USB Left Arrow press, a 50 ms hold and a release. Only a release can be retried. A pause, USB interruption or audio fault cancels the pending command. USB serial provides diagnostic messages at 115200 baud. The firmware has no serial control commands.

The [screen](include/waveshare_screen.h) uses a 240 × 240 frame buffer. The [audio driver](include/waveshare_audio.h) suppresses recognition during cues. Rotation and sound preferences are stored on the board.

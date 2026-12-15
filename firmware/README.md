# Firmware · 1.0.0-rc.1

For the enclosed **Waveshare ESP32-S3-Touch-LCD-1.54-EN** with 16 MB flash. We tested the [browser installation](../README.md#install-the-firmware) on Windows and confirmed that the controller restarted and appeared as a USB keyboard.

[Download the merged binary](hey-monster.bin?raw=true) · [SHA-256 checksum](SHA256SUMS) · [Build from source](../source/) · [Component notices](../THIRD_PARTY.md)

## Command-line option

Use [Espressif esptool](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/) with Python 3.11 in a virtual environment. Unplug the Waveshare and face the screen toward you with the three buttons along the bottom, as in the [button photo](../README.md#buttons). Hold the **right button** while connecting the USB data cable, then release it. Run these commands from this folder to identify the board’s serial port before writing.

```sh
python -m pip install esptool==4.9.0
python -m serial.tools.list_ports -v
```

Replace `PORT` with the Waveshare port. The following command overwrites the board firmware and resets saved settings.

```sh
python -m esptool --chip esp32s3 --port PORT --baud 460800 write_flash 0x0 hey-monster.bin
```

After the write and verification finish, unplug and reconnect without pressing any buttons. Wait for **Paused**, then run the [keyboard test](../README.md#test-on-the-computer-first).

## What the file contains

| Offset | Contents |
| --- | --- |
| `0x0` | ESP32-S3 bootloader |
| `0x8000` | Partition table |
| `0x10000` | Hey Monster! application |
| `0x400000` | English speech model and phrase list |

The file covers the gaps between parts, including the settings partition. Flash it **once at 0x0**. The application binary from PlatformIO alone leaves out the speech model.

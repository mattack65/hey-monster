"""Assemble the single ESP32-S3 installation image. Never opens a USB port."""
import hashlib
import os
from pathlib import Path
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / '.pio' / 'build' / 'voice-waveshare'
OUT = ROOT.parent / 'firmware'
PIO = Path(os.environ.get('PLATFORMIO_CORE_DIR', Path.home() / '.platformio'))
PACKAGES = Path(os.environ.get('PLATFORMIO_PACKAGES_DIR', PIO / 'packages'))
TOOL = PACKAGES / 'tool-esptoolpy' / 'esptool.py'
PARTS = {
    0: BUILD / 'bootloader.bin',
    0x8000: BUILD / 'partitions.bin',
    0x10000: BUILD / 'firmware.bin',
    0x400000: ROOT / 'work' / 'srmodels.bin',
}


def require(condition, message):
    if not condition:
        raise SystemExit(message)


def verify(image, parts):
    table = parts[0x8000]
    partitions = {}
    for offset in range(0, len(table), 32):
        magic, kind, subtype, start, length, name, flags = struct.unpack_from('<HBBII16sI', table, offset)
        if magic != 0x50aa:
            break
        partitions[name.rstrip(b'\0')] = (start, length)
    require(partitions.get(b'factory') == (0x10000, 0x3f0000), 'Unexpected application partition')
    require(partitions.get(b'model') == (0x400000, 0x600000), 'Unexpected model partition')
    end = 0
    for start, data in parts.items():
        require(data and start >= end, f'Empty or overlapping part at {start:#x}')
        require(image[end:start] == b'\xff' * (start - end), 'Unexpected gap contents')
        end = start + len(data)
        require(image[start:end] == data, f'Image differs from input at {start:#x}')
    require(len(image) == end <= 0xa00000, 'Unexpected image length')
    require(image[0x9000:0xe000] == b'\xff' * 0x5000, 'Nonempty settings')
    digest = hashlib.sha256(parts[0x400000]).digest()
    require(digest in parts[0x10000], 'Firmware and speech model do not match')
    for address in (0, 0x10000):
        data = parts[address]
        require(data[0] == 0xe9 and data[12:14] == b'\x09\x00', 'Expected ESP32-S3')
        require(data[23] == 1 and hashlib.sha256(data[:-32]).digest() == data[-32:],
                f'Invalid ESP image digest at {address:#x}')


def main():
    parts = {address: path.read_bytes() for address, path in PARTS.items()}
    tmp = ROOT / 'work' / 'merged.bin'
    command = [sys.executable, str(TOOL)] if TOOL.exists() else [sys.executable, '-m', 'esptool']
    command += ['--chip', 'esp32s3', 'merge_bin', '-o', str(tmp)]
    for address, path in PARTS.items():
        command += [hex(address), str(path)]
    subprocess.run(command, check=True)
    image = tmp.read_bytes()
    verify(image, parts)
    OUT.mkdir(exist_ok=True)
    target = OUT / 'hey-monster.bin'
    target.write_bytes(image)
    checksum = hashlib.sha256(image).hexdigest()
    (OUT / 'SHA256SUMS').write_text(f'{checksum}  {target.name}\n', encoding='ascii', newline='\n')
    print(f'Verified {len(image)} bytes, SHA256 {checksum}')


if __name__ == '__main__':
    main()

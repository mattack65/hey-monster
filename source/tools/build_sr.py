"""PlatformIO integration of the pinned ESP-SR IDF 4.x libraries."""
from pathlib import Path
import wave
import array
import sys
Import('env')
root = Path(env.subst('$PROJECT_DIR'))
# Keep the builder's home directory out of log messages in the binary.
packages = Path(env.PioPlatform().get_package_dir('framework-arduinoespressif32'))
env.Append(CCFLAGS=[f'-fmacro-prefix-map={packages.as_posix()}=arduino-esp32',
                    f'-fmacro-prefix-map={root.as_posix()}=.'])
if env.subst('$PIOENV') == 'voice-waveshare':
    output = Path(env.subst('$BUILD_DIR')) / 'generated'
    output.mkdir(parents=True, exist_ok=True)
    header = output / 'voice_prompts.h'
    lines = ['#pragma once', '#include <stdint.h>', 'namespace prompts {']
    for name in ('yes', 'okay'):
        with wave.open(str(root / 'assets' / (name + '.wav')), 'rb') as clip:
            if clip.getparams()[:3] != (1, 2, 16000) or not 0 < clip.getnframes() <= 16000:
                raise ValueError(f'{name}.wav must be 16 kHz mono PCM16, at most one second')
            pcm = array.array('h', clip.readframes(clip.getnframes()))
            if sys.byteorder != 'little':
                pcm.byteswap()
        lines.append(f'constexpr int16_t {name}[] = {{')
        for offset in range(0, len(pcm), 20):
            lines.append(','.join(map(str, pcm[offset:offset+20])) + ',')
        lines.append('};')
    lines.append('}')
    content = '\n'.join(lines) + '\n'
    if not header.exists() or header.read_text() != content:
        header.write_text(content, encoding='ascii')
    env.Append(CPPPATH=[str(output)])
sr = root / 'work' / 'esp-sr'
if not (sr / 'src' / 'model_path.c').exists() or not (root / 'work' / 'srmodels.bin').exists():
    raise RuntimeError('Run python tools/prepare_sr.py before building.')
env.Append(CPPPATH=[str(sr / 'include' / 'esp32s3'), str(sr / 'src' / 'include')])
env.Append(LIBPATH=[str(sr / 'lib' / 'esp32s3')])
env.Append(LIBS=['esp_audio_front_end', 'esp_audio_processor', 'multinet',
                'wakenet', 'nsnet', 'dl_lib', 'c_speech_features', 'fst', 'hufzip', 'flite_g2p'])
env.BuildSources('$BUILD_DIR/esp-sr', str(sr / 'src'),
                 src_filter=['+<model_path.c>', '+<esp_mn_speech_commands.c>', '+<esp_process_sdkconfig.c>'])

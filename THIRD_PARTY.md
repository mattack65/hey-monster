# Credits and component notices

## Reusing Hey Monster!

Copyright © 2026 mattack65. The original application code, tests and build scripts are available under the [MIT License](LICENSE). The cradle design, documentation, photographs and original video imagery are available under [Creative Commons Attribution 4.0](licenses/CC-BY-4.0.txt).

For the design and visual material, credit [Hey Monster! by mattack65](https://github.com/mattack65/hey-monster), link to [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) and identify any changes. Both licenses allow commercial use within their scope.

These grants cover only the original work described above. Other assets, third-party software, names and marks retain their respective rights. The combined binary includes separately licensed components. Keep the relevant notices and corresponding source with any redistribution.

## Hardware and firmware

- [Fechinator’s Gym Monster project](https://github.com/Fechinator/gym-monster-voice-control) identified the Left Arrow USB shortcut. Hey Monster! implements it directly on the ESP32-S3.
- [ESP-SR v1.6.0](https://github.com/espressif/esp-sr/tree/34ee0895960729a842486e8bebfd2b52006c51fe) provides the audio front end, English MultiNet7, source helpers and binary libraries. The [Espressif license](licenses/ESP-SR-v1.6.0.txt) specifies use on Espressif Systems products. Individual files also carry their own notices, including the Apache-2.0 speech command helpers.
- PlatformIO espressif32 6.12.0 builds against [Arduino-ESP32 2.0.17](https://github.com/espressif/arduino-esp32/tree/2.0.17) ([license](licenses/Arduino-ESP32.txt)), [ESP-IDF 4.4.7](https://github.com/espressif/esp-idf/tree/v4.4.7) ([license](licenses/ESP-IDF.txt)) and the bundled [TinyUSB stack](licenses/TinyUSB.txt).
- The audio register configuration references Waveshare’s [Arduino audio and speech examples](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-1.54/tree/cf676aa6351b7580c79f6d50a1a296a68e149273/examples/ESP32-S3-Touch-LCD-1.54-demo/Arduino-3.2.0/examples).
- The display uses [Adafruit GFX 1.11.11](licenses/Adafruit-GFX.txt), [Adafruit ST7735 and ST7789 1.11.0](licenses/Adafruit-ST7789.txt), [Adafruit BusIO 1.17.4](licenses/Adafruit-BusIO.txt) and FreeSans 9 pt and FreeSans Bold 18 pt from the GFX font collection.

## Source and relinking

This firmware uses Arduino-ESP32 under the [GNU Lesser General Public License 2.1](licenses/Arduino-ESP32.txt). You may modify the work for your own use and reverse engineer it to debug those modifications. The [matching Arduino source](source/arduino-esp32-2.0.17-source.zip), [application](source/) and [relinking instructions](source/README.md#modify-and-relink-arduino-esp32) accompany the download.

## Additional notices

- The ESP32-S3 bootloader and SDK use [ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/COPYRIGHT.html), © 2015–2022 Espressif Systems. See the [Apache 2.0 text](licenses/ESP-IDF.txt) for ESP-IDF, ESP-DSP and Mbed TLS, and the [FreeRTOS, Xtensa, lwIP, cJSON and net80211 notices](licenses/SDK-notices.txt). Additional notices cover [SPIFFS](licenses/SPIFFS.txt), [wpa_supplicant](licenses/WPA.txt), [Newlib](licenses/Newlib.txt) and the [GCC Runtime Library Exception](licenses/GCC-runtime-exception.txt) to [GPLv3](licenses/GPL-3.0.txt).
- ESP-SR supplies the FST and pronunciation libraries as compiled archives. See the [ESP-SR terms](licenses/ESP-SR-v1.6.0.txt), [Flite](licenses/Flite.txt), [CMU lexicon](licenses/CMU-lexicon.txt), [CMUdict](licenses/CMUdict.txt) and [C speech features](licenses/c_speech.txt) notices. The upstream package does not identify a separate revision for each embedded library.
- [ES7210 and ES8311 driver notices](licenses/Codec-notices.txt) accompany the register configuration references. The application writes the settings directly over I²C.
- Adafruit’s bitmap headers contain glyphs from [GNU FreeFont](licenses/FreeFont.txt), © 2002–2012 GNU FreeFont contributors. See [GPLv3](licenses/GPL-3.0.txt), the font exception in the notice and [the upstream font sources](https://savannah.gnu.org/projects/freefont/).

# Hey Monster!

**Switch the weights on or off with your voice while both hands are on the handles.**

Hey Monster! stays on your Gym Monster and runs entirely over USB. You can leave your phone in another room. The controller needs no app, Wi-Fi or Bluetooth.

[Fechinator’s Gym Monster Voice Control project](https://github.com/Fechinator/gym-monster-voice-control) showed that the Speediance Gym Monster recognizes a USB keyboard. Pressing the **Left Arrow** key switches the weights on or off.

In the original setup, a Raspberry Pi listened for the wake word through a USB microphone. It then sent a Bluetooth signal to an M5Stack AtomS3U, which acted as the keyboard.

We replaced that whole setup with **one Waveshare touchscreen**, which costs **about US$20 on AliExpress**. It uses its built-in microphone to recognize your commands offline and acts as a USB keyboard to send the same Left Arrow keypress to the Gym Monster.

<p align="center">
  <img src="media/demo.gif" width="780" alt="The mounted controller responds to Hey Monster and Let’s go, then displays Weights on/off.">
</p>

<p align="center">
  <strong><a href="https://github.com/mattack65/hey-monster/raw/refs/heads/main/media/demo.mp4">Download the demo with sound (MP4, 8 seconds)</a></strong> ·
  <a href="#install-the-firmware">Install</a> ·
  <a href="3d-print/">Magnetic cradle</a> ·
  <a href="source/">Source code</a>
</p>

## How it works

Hey Monster! starts **Paused**. Tap the small screen once to start listening.

<p align="center">
  <img src="media/paused.jpg" width="23%" alt="Paused — tap to listen">
  <img src="media/listening.jpg" width="23%" alt="Listening — say Hey Monster">
  <img src="media/lets-go.jpg" width="23%" alt="Say Let’s go! within five seconds">
  <img src="media/weights.jpg" width="23%" alt="Weights on/off — command sent, returning to listening">
</p>

1. When the display says **Listening**, say **“Hey Monster”**.
2. Wait for the prompt, then say **“Let’s go!”** within **five seconds**.
3. The controller sends one Left Arrow keypress and release over USB. After three seconds it returns to **Listening**.

If you say nothing after the prompt, the controller goes back to listening without sending a key. Tap the screen at any time to pause.

> **Check the Gym Monster screen before every lift.** “Weights on/off” means the controller sent a toggle. It cannot tell whether the machine accepted it or which state the weights are in. Speech recognition can miss a command or trigger unexpectedly. Keep the machine’s controls within reach and never rely on voice control as an emergency stop.

## What you need

- [Waveshare ESP32-S3-Touch-LCD-1.54-EN](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.54) (SKU **33868**), the touchscreen version with enclosure, 16 MB flash and 8 MB PSRAM.
- A USB-C **data** cable. A short USB-A to USB-C cable works for the Gym Monster.
- A computer with desktop Chrome or Edge for installation.

The [3D-printed magnetic cradle](3d-print/) is optional. The microphone and speaker are built in.

## Install the firmware

Installation replaces the firmware on the **Waveshare** and resets its settings. Back up the existing firmware first if you want to restore it later. Leave the Gym Monster disconnected during installation.

1. [Download hey-monster.bin](https://raw.githubusercontent.com/mattack65/hey-monster/main/firmware/hey-monster.bin). This single file contains the complete installation. [Checksum and component notices](firmware/)
2. Face the screen toward you with the three buttons along the bottom, as in the [button photo](#buttons). Hold the **right button** while plugging the Waveshare into your computer, then release it. A blank screen during this step is normal.
3. Open [Espressif’s ESP Tool](https://espressif.github.io/esptool-js/). In the **Program** section, click **Connect** and select **USB JTAG/serial debug unit**. Windows may call it **USB Serial Device** with a COM number. Check that the tool identifies an **ESP32-S3**.
4. Select `hey-monster.bin` in a single row. If there’s no row, click **Add File**.
5. **Replace the default Flash Address `0x1000` with `0x0`.** Leave **Erase all** unchecked and leave flash mode, frequency and size set to **keep**.
6. Click **Program**. Wait until the log says **Hash of data verified** and the tool finishes resetting the board.
7. Unplug the Waveshare and reconnect it **without holding any buttons**. It should show **Paused**.

If the port is missing or you see **Gym Monster Voice Control**, close the port picker and repeat step 2 with a USB data cable connected directly to the computer. Then click **Connect** again. See the [Waveshare download-mode instructions](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.54/Instructions-For-Use) or the [command-line option](firmware/).

## Test on the computer first

Open a blank text editor, type `ABC` and leave the cursor after the C. Tap the Waveshare to start listening. “Hey Monster” alone should leave the cursor still. Wait for the prompt and say “Let’s go!” once. The cursor should move **one place left**, between B and C. Tap again to pause.

## Connect to the Gym Monster

Plug the controller into the machine and open your usual workout. **On our Gym Monster, the first weight activation after each full power-on has to be done on the machine’s touchscreen.** After that, the voice toggle works for the rest of the session.

Check the machine’s display before repeating a command. Each successful command reverses the current state.

<p align="center">
  <img src="media/gym-monster.jpg" width="60%" alt="Hey Monster! mounted to the left of the Gym Monster touchscreen during Free Lift">
  <img src="media/installed.jpg" width="34%" alt="Close-up of the controller in the magnetic cradle with its USB cable routed upward">
</p>

## Buttons

<p align="center">
  <img src="media/buttons.jpg" width="42%" alt="Three physical buttons along the bottom edge of the Waveshare, directly below the rotate, speech and pause icons">
</p>

With the **USB socket at the top**, the **right button** you hold during installation is directly below the play or pause icon. The icons stay beside their buttons when you rotate the display.

| Button | What it does |
| --- | --- |
| **Left** | While paused, rotate the display by 90°. |
| **Middle** | While paused, switch between speech and beeps. |
| **Right** | Start or pause listening, just like tapping the screen. |

The controller remembers rotation and sound preferences. After a restart or USB interruption, wait for **Paused** and tap to resume. **Waiting** means the keyboard connection is unavailable.

---

Independent DIY project, unaffiliated with Speediance or Waveshare. Original code uses the [MIT License](LICENSE). The cradle, documentation and original visual media use [CC BY 4.0](licenses/CC-BY-4.0.txt). See [credits and component licenses](THIRD_PARTY.md) before redistributing the firmware.

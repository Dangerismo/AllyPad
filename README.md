# AllyPad

Use your ROG Ally or ROG Xbox Ally as a wireless controller for your Windows PC. Includes desktop controls, live performance monitoring and optional game streaming.

![AllyPad running on a ROG Xbox Ally X20 with touchpad controls and live PC metrics](media/ally-touchpad.jpg)

## Download

**[Download AllyPad 1.10](https://github.com/Dangerismo/AllyPad/releases/download/v1.10/AllyPad_1.10.exe)** · Windows x64 · Portable EXE · 1.75 MB

Run the same file on both devices.

## Features

- Xbox controller emulation with direct XInput forwarding and adjustable send rates.
- Remote desktop input with touchpad, keyboard, mouse and volume controls.
- Local network pairing, Bluetooth Classic support and automatic reconnection.
- Live ping, send rate, GPU/CPU/RAM/VRAM metrics, FPS and frametime history with 1% and 0.1% lows.
- Optional video and audio streaming with Sunshine and Moonlight.
- Steam shortcut integration. English and German interface.

## Screenshots

| Handheld performance view | PC receiver |
| --- | --- |
| [![Live FPS and frametime chart on the handheld](media/ally-performance.jpg)](media/ally-performance.jpg) | [![PC-side controller monitor with an active Wi-Fi connection](media/pc-gaming.png)](media/pc-gaming.png) |

*Device name anonymized in the handheld photos.*

## Setup

1. Start AllyPad on the handheld and the PC. For the first pairing, connect both to the same trusted local network.
2. Select the PC on the handheld and confirm pairing on both devices. If Windows prompts for network access, allow it on your private network.
3. Choose **Gaming** on the PC for gamepad input or **Remote only** for desktop controls. Enable Gamepad mode on the Ally when playing.

Gaming mode may require a one-time [ViGEmBus](https://github.com/nefarius/ViGEmBus/releases/tag/v1.22.0) driver installation on the PC. FPS monitoring and streaming are optional.

For streaming, AllyPad downloads [Sunshine](https://github.com/SunshineStream/Sunshine) and [Moonlight](https://github.com/moonlight-stream/moonlight-qt) (GPL-3.0) directly from their respective projects.

## Release information

The EXE is unsigned. Verify its SHA-256 against [SHA256SUMS.txt](SHA256SUMS.txt). Third-party software is listed in [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt).

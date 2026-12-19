# Voice_Pulse_Modulation_Project

**Voice Communication System Using Analog and Digital Pulse Modulation**

A communication-systems project that sends a voice recording through five pulse-modulation schemes, simulates a power-normalised AWGN channel, reconstructs the voice at the receiver, and compares the schemes by MSE, output SNR, BER and listening quality.

- **Analog pulse modulation:** PAM, PWM, PPM
- **Digital pulse modulation:** PCM, DM (delta modulation)
- **Voice preparation:** 3.4 kHz anti-alias filtering, sampled at Fs = 8 kHz
- **Primary test point:** channel SNR = 9 dB, with a 0–30 dB noise sweep
- **Digital rate:** PCM and DM are compared at an equal 64 kbps

**Live presentation:** https://anwar-1001.github.io/Voice_Pulse_Modulation_Project/

## Repository layout

| Folder | Contents |
|---|---|
| [`01-matlab/`](01-matlab/) | MATLAB simulation (`voice_pulse_modulation_P.m`), the MATLAB GUI app (`pulse_mod_app.m`) and its launcher |
| [`02-audio-output/`](02-audio-output/) | Original recording and the reconstructed voice after processing for each technique |
| [`03-presentation/`](03-presentation/) | Project defence presentation (PDF) |
| [`04-windows-app/`](04-windows-app/) | Standalone Windows app (no MATLAB needed) plus its C++ source |
| [`05-android-app/`](05-android-app/) | Android app (APK + Kotlin source in `source/`) implementing the same project without MATLAB |
| [`docs/`](docs/) | Live presentation website (GitHub Pages) |

## Results at 9 dB channel SNR

| Technique | Type | MSE | Output SNR | BER | Bit rate | Listening quality |
|---|---|---:|---:|---:|---:|---|
| **PCM** | Digital | 5.65e-6 | **37.96 dB** | 0 | 64.0 kbps | Crystal clear, matches original |
| **PPM** | Analog | 8.43e-5 | 26.22 dB | N/A | N/A | Very clean, quiet background |
| **PAM** | Analog | 2.04e-3 | 12.38 dB | N/A | N/A | Intelligible, steady hiss |
| **DM** | Digital | 5.47e-3 | 8.10 dB | 0 | 64.0 kbps | Quiet pauses, muffled peaks |
| **PWM** | Analog | 6.30e-3 | 7.49 dB | N/A | N/A | Loudest continuous hiss |

## Key findings

- **8-bit PCM at 64 kbps gives the best voice quality** for channel SNR ≥ 3 dB, reaching 37.96 dB output SNR with BER = 0 at 9 dB.
- **Matched-filter PPM is the best analog scheme** and the strongest in extreme noise (25.89 dB at 0 dB), at the cost of high bandwidth and strict frame synchronisation.
- **PAM beats PWM by about 5 dB** and ranks second at 30 dB channel SNR.
- At an equal 64 kbps, **fixed-step DM trails PCM** because loud transients clip from slope overload (Δ = 0.03).

## How to run

### MATLAB simulation
Open MATLAB in `01-matlab/`, keep `my_voice.wav` from `02-audio-output/` next to the script (or edit `wavFile` in the script), then run:

```matlab
voice_pulse_modulation_P
```

For the interactive GUI instead:

```matlab
pulse_mod_app
```

### Windows app (no MATLAB)
Download [`VoicePulse-Windows.exe`](https://github.com/anwar-1001/Voice_Pulse_Modulation_Project/releases/download/v1.1/VoicePulse-Windows.exe) from the [latest release](https://github.com/anwar-1001/Voice_Pulse_Modulation_Project/releases/latest) and run it on Windows 10/11. Nothing to install. (Also kept in `04-windows-app/`.)

### Android app (no MATLAB)
Download [`VoicePulse-1.1.apk`](https://github.com/anwar-1001/Voice_Pulse_Modulation_Project/releases/download/v1.1/VoicePulse-1.1.apk) from the [latest release](https://github.com/anwar-1001/Voice_Pulse_Modulation_Project/releases/latest) and install it on an Android phone. (Also kept in `05-android-app/`.)

## Team & supervision

Beni-Suef University · Faculty of Engineering · Department of Electronics & Communication Engineering · Academic year 2026/2027

Team: Rana Abdelazeem, Soaad Mohamed, Habiba Hatem, Omar Magdy, Fatma Ayman, Mahmoud Ahmed Anwar, Ali Mohamed Helal

Supervisors: Dr. Mohamed Faisal · Eng. Eman Mohamed

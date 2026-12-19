# VoicePulse for Windows

A Windows program for the pulse modulation lab: it loads a speech recording, runs five pulse modulation techniques on it (PAM, PWM, PPM, PCM, delta modulation), draws the waveforms and the reconstructions, and compares the techniques in one table.

It does not need MATLAB, Python, or any runtime: everything it uses is part of Windows 10 or Windows 11. There is nothing to install — just run `VoicePulse-Windows.exe`.

## How to use

1. Load a file, or record from the microphone.
2. Set the parameters on the left, then Run for the current technique or Run all five.
3. Each technique has its own tab with transmitted/received waveforms, the reconstruction, and buttons to play the original, play the reconstruction, or save it as WAV.
4. The Comparison tab shows the error table and the noise-sweep plots.

Audio formats: WAV always works. MP3, M4A, WMA and AAC need Windows Media Foundation (included in normal Windows 10/11; Windows N editions ship without it — use WAV there).

## Source (`src/`)

- `VoicePulse.cpp` — the whole program: window, drawing, audio in/out, file loading, comparison page.
- `pulse_dsp.h` — signal processing: resampling, filtering, the five techniques with demodulators and error measures.
- `app.rc` / `app.manifest` / `VoicePulse.ico` — resource script, manifest and icon.

See `BUILD.md` to compile it yourself.

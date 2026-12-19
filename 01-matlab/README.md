# MATLAB

- `voice_pulse_modulation_P.m` — the main simulation: stages 1–7 for PAM, PWM, PPM, PCM and DM, including the AWGN channel, reconstruction, performance table and multi-SNR sweep. It reads `my_voice.wav`, so copy that file from `../02-audio-output/` next to the script before running, or edit `wavFile` in the script.
- `pulse_mod_app.m` — interactive MATLAB GUI for the same five techniques: load or record audio, set parameters, view waveforms/reconstructions, play and save results.
- `PulseApp.bat` — Windows launcher that starts MATLAB and opens `pulse_mod_app`.

# Voice Pulse — Android app

Pulse-modulation voice simulator. Package `com.anwar.voicepulse`, version 1.1 (versionCode 2).

## Build

Requirements: Android Studio (Ladybug or newer) with JDK 17, Android SDK 34.

- Open the folder in Android Studio and press Run, or
- from a terminal: `./gradlew assembleRelease`
- the signed APK lands in `app/build/outputs/apk/release/app-release.apk`

The signing keystore is not included in this repository. To build a signed release,
place your own keystore at `keystore/voicepulse.jks` (alias `voicepulse`) and set the
`VOICEPULSE_KEYSTORE_PASSWORD` and `VOICEPULSE_KEY_PASSWORD` environment variables.
Debug builds work without it if you remove the signing config, or use Android Studio's
default debug signing.

## Layout

```
app/src/main/java/com/anwar/voicepulse/
  MainActivity.kt          activity, file picker and microphone permission
  AppState.kt              screen state, actions, metrics table data
  dsp/Params.kt            L, NB, R, PW, P0, P1, SNR, delta, W0, W1, noise
  dsp/Signals.kt           FIR, filtfilt, resampling
  dsp/Engine.kt            PAM / PWM / PPM / PCM / DM chains, metrics, noise sweep
  dsp/Wav.kt               WAV read and write (16-bit PCM, 8 kHz out)
  dsp/Player.kt            AudioTrack playback
  dsp/Recorder.kt          AudioRecord capture, 44.1 kHz, 10 s
  ui/Plot.kt               chart drawing
  ui/Screens.kt            signal, technique and comparison screens
  ui/Controls.kt           buttons, fields, toggle
  ui/AppRoot.kt            phone and tablet layout
```

## Tests

`./gradlew test` runs the DSP tests. They check every technique against the numbers produced by
the Windows build's C++ engine on the same input, plus a WAV round trip.

# Dynamic Automation Generator (DAG)

**Kefren Productions | Beta 1 | Version 0.8.7 | Windows x64 VST3**

## What Is DAG?

DAG converts the dynamics of a stereo audio signal into editable DAW parameter automation. Use it to control effects, sends, volume or other automatable parameters by copying the generated curve to the desired lane. DAG leaves the audio signal unchanged and reports zero plugin latency. It is designed for musical automation, not audio-rate modulation.

## Installation

1. Close your DAW.
2. Extract the ZIP and copy the entire `Dynamic Automation Generator.vst3` bundle to `C:\Program Files\Common Files\VST3\`
3. Open your DAW and rescan VST3 plugins if necessary.
4. Insert Dynamic Automation Generator (Kefren Productions) as a stereo audio effect. No separate graphics files or Reaktor are required.

This build is for Windows x64 only. If the plugin fails to load because
of missing runtime libraries, install the Microsoft Visual C++ x64
Redistributable: [Microsoft Visual C++ x64 Redistributable](https://aka.ms/vc14/vc_redist.x64.exe)
Use a 64-bit VST3-compatible DAW. macOS and Linux are not supported
by this package.

## Quick Start

1. Insert DAG on the stereo track whose dynamics you want to follow.
2. Start with RMS, Universal, 60 Hz, Threshold -60 dB, Attack 10 ms, Hold 0 ms, Release 150 ms, Output Gain 1 and Output Offset 0.
3. Create an automation lane for DAG's Automation Value parameter.
4. Set the lane to an appropriate automation writing mode in your DAW.
5. Ensure Enable is on and start playback. Adjust Threshold and scaling to obtain the desired curve.
6. Stop playback, turn Enable off and return the lane to Read.
7. Copy the recorded automation to your target parameter using your DAW's automation editing tools, if supported.

## Controls

- **Measurement:** Peak follows the largest absolute stereo sample amplitude; RMS follows stereo signal energy; LUFS-M and LUFS-S measure K-weighted loudness over 400 ms and 3 seconds respectively. Attack, Hold and Release are inactive in LUFS modes.
- **Automation Rate:** 30, 60, 100 or 200 Hz; requested automation update rate.
- **Transmission:** Universal uses host parameter notifications; High Precision uses VST3 sample-offset parameter updates. Host support varies.
- **Attack:** rise time of the Peak/RMS automation envelope (0.1-1000 ms).
- **Hold:** time before the envelope begins to fall (0-1000 ms).
- **Release:** fall time of the envelope (5-5000 ms).
- **Threshold:** lower measurement limit mapped to zero (-100 to -5 dB/LUFS). The upper measurement limit is 0 dB/LUFS.
- **Output Gain:** scales the normalized envelope (0-4).
- **Output Offset:** shifts the scaled envelope (-1 to +1).
- **Invert:** reverses the scaled and offset value. Output is limited to 0-1.
- **Enable:** allows automation transmission during playback. On by default for new instances; saved projects and presets restore their stored state.
- **Dark/Silver:** selects the appearance of the front panel.
- **Help:** opens the built-in English user manual.

## Display

The grey area shows measured input dynamics on a scale from Threshold to zero. The orange line shows the generated automation value (0-1). The LED meter shows input level independently of Threshold.

## Performance And Host Compatibility

Start with Universal at 60 Hz. Try High Precision at 200 Hz if your host supports recording VST3 sample-offset parameter updates. A moving graph or successful submission does not guarantee that the host records points. If High Precision fails to record, try Universal. Prefer a processing buffer of 3 ms or less; disable dropout protection if it enlarges the processing block. For example, 128 samples at 48 kHz or 256 at 96 kHz correspond to approximately 2.67 ms. Actual timing and point density are host-dependent. Attack below 10 ms and Release below 150 ms may introduce sampling-related artifacts. Red zones (Attack below 5 ms, Release below 50 ms) indicate particularly fast settings.

## Important

Enable is on by default. If your DAW is already in Write mode, automation may be recorded immediately during playback. Use a test project first and keep backups. This is beta software. Licensed under [GNU AGPL v3.0](LICENSE).

## Beta Feedback

Please report your Windows version, DAW and version, sample rate, processing buffer, transmission mode, automation rate, and steps to reproduce any problem. Include screenshots where useful. In particular, check whether Automation Value is recorded, whether the curve can be copied to another parameter, and whether settings survive project reload.

## Source and development

[Italian manual](README_IT.txt) · [Build instructions](BUILD_AND_DISTRIBUTE.txt) · [Contributing](CONTRIBUTING.md) · [Third-party notices](THIRD_PARTY_NOTICES.md)

The repository contains source code. Obtain the Windows binary from Releases when available, or build it locally. Other operating systems are not yet validated.

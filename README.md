# Gold Opto — Dead Gold Plugins

![Gold Opto](docs/screenshot.png)

An optical leveling amplifier in the classic T4B style, with parallel MIX, sidechain HF emphasis and a triode-flavoured output stage.
Formats: **VST3, AU, Standalone**. Platforms: **macOS 10.13 → current (Apple Silicon + Intel, universal)**, **Windows 10/11 x64**, Linux.

## For your customers: installing (no code)

| OS | Download | What it does |
|---|---|---|
| macOS | `Gold Opto 1.0.0 Installer.pkg` | Double-click → Continue → Install. Optional *Customize* to pick VST3 / AU / Standalone. |
| Windows | `Gold Opto 1.0.0 Setup.exe` | Double-click → Next → Install. |
| Linux | `Gold Opto 1.0.0 Linux.tar.gz` | Extract, run `install.sh`. |

Where it lands, so DAWs list it under **Dead Gold Plugins**:

| | macOS | Windows |
|---|---|---|
| VST3 | `/Library/Audio/Plug-Ins/VST3/Dead Gold Plugins/Gold Opto.vst3` | `C:\Program Files\Common Files\VST3\Dead Gold Plugins\Gold Opto.vst3` |
| AU | `/Library/Audio/Plug-Ins/Components/Gold Opto.component` (macOS only scans the top level; Logic groups it by manufacturer *Dead Gold Plugins*) | — |
| App | `/Applications/Dead Gold Plugins/Gold Opto.app` | `C:\Program Files\Dead Gold Plugins\Gold Opto\Gold Opto.exe` |

The plug-in's manufacturer name is *Dead Gold Plugins*, so Ableton, Logic, Cubase, Studio One, FL Studio, Reaper and Bitwig all file it under that vendor.

## Getting the installers built (GitHub Actions)

You don't need a Mac and a PC. Push this folder to a GitHub repository, and `.github/workflows/build.yml` will:

1. build on macOS (universal), Windows and Linux;
2. run the DSP test, **pluginval** at strictness 10, and Apple's **auval** on the AU;
3. produce the `.pkg`, `Setup.exe` and `.tar.gz` (download them from the run's *Artifacts*).

Push a tag such as `v1.0.0` and they are also attached to a GitHub Release.

### Removing the security warnings (recommended before selling)
Unsigned installers work, but macOS says *"unidentified developer"* (customers must right-click → Open, or use *System Settings → Privacy & Security → Open Anyway*), and Windows SmartScreen shows *"More info → Run anyway"*.

- **macOS:** join the Apple Developer Program ($99/yr). Create *Developer ID Application* and *Developer ID Installer* certificates, export both into one `.p12`, then add these repository secrets: `MAC_CERTS_P12` (base64 of the .p12), `MAC_CERTS_PASSWORD`, `DG_APP_SIGN_ID`, `DG_INSTALLER_SIGN_ID`, `DG_NOTARY_APPLE_ID`, `DG_NOTARY_TEAM_ID`, `DG_NOTARY_PASSWORD` (an app-specific password). The workflow then signs, notarizes and staples automatically.
- **Windows:** buy an OV/EV code-signing certificate and sign `Setup.exe` (e.g. with Azure Trusted Signing or `signtool`).

## Building locally

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

On macOS you can add `-G Xcode`; on Windows the Visual Studio 2022 generator is used by default. JUCE 8 is fetched automatically.

### DSP test (no JUCE needed)
```bash
g++ -std=c++17 -O2 -ISource tests/test_dsp.cpp -o test_dsp && ./test_dsp
```
It prints the static curve, compares the release after a 0.1 s and a 4 s hold, and checks that MIX 0 % and POWER off are bit-identical to the input.

## Controls

| Control | Range | Notes |
|---|---|---|
| PEAK REDUCTION | 0–100 (40) | Sidechain drive into the fixed-threshold opto cell |
| GAIN | 0–40 dB (6) | Makeup gain |
| COMPRESS / LIMIT | toggle | ~3:1 with a 12 dB knee / ~20:1 with a 6 dB knee and +3 dB drive, crossfaded over 40 ms |
| MIX | 0–100 % (100) | Parallel blend, zero latency, 0 % is bit-identical to the input |
| HF EMPHASIS | 0–100 (0) | Up to +10 dB shelf above ~2.5 kHz, **sidechain only** |
| TUBE | 0–100 (50) | Asymmetric tanh (2nd harmonic). Only the distortion is DC-blocked, so the clean path has no phase shift |
| OUTPUT | ±24 dB (0) | Final trim after the mix |
| POWER | on/off | Bypass with a 20 ms crossfade |
| METER | GR / +10 / +4 | VU ballistics. Output +10: 0 VU = −12 dBFS RMS; Output +4: 0 VU = −18 dBFS RMS |

Double-click any knob to reset it. Drag the window corner to resize the GUI from 50 % to 200 %.

## Opto model (`Source/dsp/GoldOptoDSP.h`)
- Stereo-linked peak detector (0.5 ms / 20 ms) on the HF-emphasized sidechain → soft-knee static curve.
- Cell attack ≈ 10 ms.
- Release, stage 1: ≈ 60 ms, down to 50 % of a *phosphor memory*.
- Memory charges toward the current GR over ≈ 350 ms, then decays with a time constant of 0.5–5 s.
- That time constant follows a *charge* variable, which builds over ≈ 3 s while the program demands more than 1 dB of GR and fades over ≈ 10 s.
- Measured at about 9 dB GR: after a 0.1 s hit it recovers to under 0.5 dB in **0.9 s**; after a 4 s hold it takes **6.4 s**.
- Every parameter goes through a one-pole smoother (30 ms).

## Legal notes
- **JUCE licence:** JUCE 8 is dual-licensed (AGPLv3, or a commercial licence). To sell closed-source plug-ins you need a JUCE licence. The free *Starter* tier covers you below the revenue limit; see juce.com.
- **VST** is a trademark of Steinberg Media Technologies GmbH.
- The faceplate follows the general layout of vintage rack leveling amps, but all branding, artwork and names are Dead Gold's own. The product makes no use of third-party trademarks.

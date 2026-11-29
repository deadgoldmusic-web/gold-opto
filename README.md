# Gold Opto — Dead Gold Plugins

![Gold Opto](docs/screenshot.png)

A gold-plated, two-unit rack processor:

- **Top unit:** an **AI Multiband** compressor (Low / Low-Mid / High-Mid / High) and a **Vocal Rider**, with a real-time **Map Meter**.
- **Bottom unit:** an optical leveling amplifier in the classic T4B style, with parallel MIX, sidechain HF emphasis and a triode-flavoured output stage.

Signal flow: input → Vocal Rider → AI Multiband → opto → tube → MIX → output. Zero latency throughout.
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
It prints the static curve and compares the release after a 0.1 s and a 4 s hold. It also checks that:
- MIX 0 % and POWER off are bit-identical to the input, and POWER switching doesn't click;
- the Vocal Rider lands every input level on target and holds during pauses;
- the idle AI engine is bit-transparent;
- each band level knob only moves its own band;
- the AI compresses the band that is misbehaving and leaves the others alone.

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

Double-click any knob to reset it. Drag the window corner to resize the GUI from 50 % to 200 % (it opens at 90 % so it fits a 13" laptop screen).

## AI Multiband and Vocal Rider (top unit)

| Control | Range | Notes |
|---|---|---|
| AI on/off | toggle | Bypasses the multiband with a 30 ms crossfade |
| AI AMOUNT | 0–100 % (50) | 0 = transparent, 100 = full adaptive control |
| LOW / LO-MID / HI-MID / HIGH | ±12 dB (0) | Band levels, applied on top of the AI |
| Crossovers | 40–400 Hz / 300 Hz–3 kHz / 2–12 kHz | Drag the gold diamonds on the Map Meter; double-click to reset. Automatable |
| RIDE on/off | toggle | Vocal Rider |
| TARGET | −40 to −6 dBFS RMS (−18) | The level the rider aims for |
| RANGE | 0–12 dB (6) | Maximum fader movement, up or down |
| SPEED | slow (≈2 s) to fast (≈50 ms) | How quickly the fader rides |

**How the "AI" works.** It is an adaptive analysis engine, not a trained neural network. If you market it as AI, describe it accurately, as adaptive or intelligent processing. Each band keeps measuring its own loudness, its typical peak level and its crest factor, plus its share of the overall tonal balance. From those it sets, continuously:
- a **threshold** under that band's typical peaks;
- a **ratio** from 1:1 to 5:1 (peakier bands get more control);
- **attack and release** (per-band defaults, slowed down for transient material);
- **auto makeup**;
- a gentle **tonal-balance correction** (±6 dB) toward a vocal-friendly balance.

For the first 1.5 s it learns faster; the Map Meter shows *AI LEARNING* while it does.

**Zero-latency design.** Detection uses clean Linkwitz-Riley 24 dB/oct band splits. The gain is applied by a minimum-phase dynamic EQ (low shelf, two bells, high shelf). At 0 dB that EQ is mathematically the identity, so when the AI has nothing to do, the output is bit-identical to the input.

**Vocal Rider.** It measures loudness over a 60 ms window (rumble below 100 Hz ignored) and moves a virtual fader toward TARGET, never further than ±RANGE. It holds still in pauses, on breaths and room noise, and while notes decay, so silence never gets pumped up.

**Map Meter.** In real time it shows:
- the input spectrum (grey) and output spectrum (gold);
- the four band zones, each with its live gain reduction (GR bar) and AI gain;
- the exact EQ curve the AI is applying right now;
- the crossovers;
- a scrolling history of the rider's moves.

Beside it, the **Rider fader** moves with the rider, next to an input meter showing the target and the working window.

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

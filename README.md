# WaveSketch

**Draw the waveform. Hear it.**

WaveSketch is a drawable-wavetable synthesizer for Windows (VST3, 64-bit), built with JUCE 8.
Every sound starts as a 2048-point cycle you paint with the mouse — no preset browsing required,
but there are six factory patches if you just want to play.

![WaveSketch UI](docs/wavesketch-ui.png)

## Highlights

- **Hand-drawn wavetable** — left-drag draws with linear interpolation, right-drag erases,
  the loop edges are sealed so the cycle never clicks. Per-slot undo (24 steps).
- **Four slots, one morph knob** — A/B/C/D blend continuously from the editor or from a DAW automation lane.
- **Real band-limiting** — the drawing is analysed with an FFT and resynthesised at 11 harmonic
  limits (mip-mapped tables), so high notes stay clean instead of turning into alias hash.
- **Unison up to 8 voices** with detune and constant-power stereo spread, plus a sine sub oscillator.
- **TPT state-variable filter** (LP/BP/HP) with resonance, key tracking, envelope amount and drive.
- **ADSR amp envelope, LFO** (pitch / cutoff / tremolo) and a live output scope.
- **Factory patches** — Init Sine, Sketch Saw, Rubber Bass, Air Pad, Glass Bell, Noise Wash.

## Install

1. Download `WaveSketch-Setup.exe` from [Releases](../../releases).
2. Run it. The VST3 bundle is installed to `C:\Program Files\Common Files\VST3\WaveSketch.vst3`.
3. Rescan plugins in your DAW. The instrument appears as **WaveSketch** (manufacturer *Seater Saturn*).

Portable install: drop the `WaveSketch.vst3` bundle into any VST3 folder your host scans.

## Controls

| Section | Control | What it does |
| --- | --- | --- |
| CYCLE EDITOR | canvas | Left drag draws, right drag erases, `Ctrl+Z` undoes |
| | SMOOTH / NORMALISE | Round the edges / scale the cycle to full level |
| | REVERSE / CLEAR | Mirror the cycle / flat line |
| WAVE SLOTS | A B C D | Which slot the canvas edits |
| | SHAPES | Sine, triangle, saw, square, pulse, noise |
| | MORPH | Crossfades A → B → C → D |
| OSC | UNISON / DETUNE / SPREAD | Up to 8 detuned voices, stereo width |
| | SUB / PITCH | Sine one octave down / transpose ±24 st |
| FILTER | CUTOFF / RESO / ENV AMT | TPT SVF, resonance, envelope depth |
| | KEY TRK / DRIVE | Key tracking / post-filter saturation |
| AMP ENV | A D S R | Amplitude envelope |
| LFO | RATE / DEPTH / target | Pitch vibrato, cutoff wobble or tremolo |
| MASTER | LEVEL | Output gain |

## Build from source

Requirements: CMake ≥ 3.22, a C++17 compiler, JUCE 8.0.10 (a checkout next to the project at
`../_deps/juce` is picked up automatically, otherwise CMake fetches it).

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

Artefacts: `build/WaveSketch_artefacts/Release/VST3/WaveSketch.vst3` and
`build/WaveSketch_artefacts/Release/Standalone/WaveSketch.exe`.

Windows installer: `installer\build_setup.cmd` (NSIS 3.11) → `dist/WaveSketch-Setup.exe`.

## License

AGPL-3.0 — see [LICENSE](LICENSE). JUCE 8 is used under its AGPLv3 terms.

Made by **Seater Saturn**.

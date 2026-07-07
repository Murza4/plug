# O2 FX

O2 FX is a JUCE/CMake multi-effect plugin and standalone application scaffold based on the supplied Serum-style visual reference.

## Targets

- VST3
- AU on macOS
- Standalone desktop application

## Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

If JUCE is not installed as a CMake package, the project fetches JUCE automatically.

## Current Implementation

- 12-module FX rack: Distort, Filter, Chorus, Delay, Reverb, Compressor, EQ, Flanger, Phaser, Convolve, Utility, Bode
- Top-down DSP processing that follows the visible rack order
- Per-module enable/bypass controls and module-specific parameter panels
- 8 macro controls plus global Dry/Wet, Width, Input Gain, and Output Gain
- LFO controls routed into the FX chain, with LFO modulation currently affecting Filter FX
- Standalone audio file load/play/stop/export support, including MP3 input and WAV export
- Light technical UI matching the supplied O2 FX visual reference

## Known Gaps

- Drag-and-drop rack reorder is not implemented yet
- Full modulation matrix assignment UI is not implemented yet
- Convolve is currently a lightweight multi-tap/IR-style effect, not partitioned FFT convolution
- Splitters, Bus A/B routing, and Lock FX Busses are planned for a later pass

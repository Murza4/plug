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

- Fixed six-slot FX rack: Distort, Filter, Chorus, Delay, Reverb, Compressor
- Realtime-safe DSP processing with JUCE DSP modules
- LFO source routed to filter cutoff
- Four macros and global controls
- Standalone audio file load/play/stop/export support
- Light technical UI matching the provided reference layout

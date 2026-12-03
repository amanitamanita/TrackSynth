# TrackSynth

A monophonic **bass/guitar tracking synth** effect plug-in (VST3 / AU / Standalone), inspired by the
control layouts of bass-synth and modular-style synth pedals. Original code, not a circuit model.

Play ONE note at a time. The plug-in detects the pitch of your input (YIN tracker) and plays a synth voice.

## Get the finished plug-in (no coding needed)
1. Create a free GitHub account, make a new repo, upload this whole folder (keep the `.github` folder).
2. Open the **Actions** tab -> wait for "Build plug-in" to finish (~10-15 min).
3. Open the finished run -> download the **Artifacts** (Windows VST3, macOS VST3 + AU).

## Install
* **Windows**: copy `TrackSynth.vst3` to `C:\Program Files\Common Files\VST3\`
* **macOS**: copy `TrackSynth.vst3` to `/Library/Audio/Plug-Ins/VST3/` and `TrackSynth.component` to
  `/Library/Audio/Plug-Ins/Components/`. If macOS blocks it, run in Terminal:
  `xattr -cr /Library/Audio/Plug-Ins/VST3/TrackSynth.vst3` (same for the .component).
* In Ableton Live: Settings -> Plug-ins -> turn on VST3 (Windows) / rescan. Put it on an **audio track** that has your bass.

## Build locally
Requires CMake 3.22+, and Visual Studio 2022 (Windows) or Xcode (Mac).
    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release
(Downloads JUCE automatically; copies the plug-in into your system plug-in folder.)

## Controls
Row 1: Mix, Sub Mix, Cutoff, Reso, Envelope (filter follows your playing dynamics, +/-), Mod (LFO depth), Level.
Row 2: Sensitivity (gate threshold - raise if notes don't trigger), Glide, Pulse W, Drive, LFO Rate, Attack, Release.
Row 3: Shape (saw/square/tri), Octave, Filter type, Distortion (soft clip / foldback / gated fuzz),
LFO shape, LFO target (cutoff / pitch / amp / PWM), Voice toggle (adds octave-up + detuned oscillators).
8 presets in the preset menu.

## Known limits
* Monophonic. Chords will confuse the tracker.
* Tracking latency is roughly 30-60 ms on the lowest notes; the dry signal is not delayed to match.
* Distortion is not oversampled (some aliasing on extreme Drive).

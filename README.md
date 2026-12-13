# Digi Dream Drums

This is DigiDream Drums, a plugin for VCV rack. It is a digital drum machine. For a long time I wanted to have access to the kinds of sounds that digital drum modules and digital drum synthesis produced. With the advent of rack access and VCV rack becoming accessible to blind users, I thought I would have a go at making one of the digital drum machines I've always wanted. This is the result of that. It is fully compatible with the Rack Access accessibility solution and should be fully usable by blind users using screen readers. It was vibe coded with AI, open code specifically. I am not a software developer and I do not claim to be. If you are a user then feel free to enjoy this plugin. And if you are a developer and feel that you can meaningfully improve this plugin in any way, then feel free to submit your contributions for review.

An accessible digital percussion synthesizer for VCV Rack, inspired by
Volca Drum-style sound generation and built RackAccess-first around a
selected-part focused editor. Six parts, two layers per part (sine, saw, or
filtered noise sources with pitch modulation and three amp envelope types),
per-part bit reduction, wave fold, and drive, a global waveguide resonator
(Tube/Strings) with per-part sends, and a master warming/saturation plus
compressor stage. No sequencer and no sampling — pure synthesized drums.

## Using Digi Dream Drums with VoiceOver and RackAccess

**Focused part editor:** **Selected part** (1–6) chooses the part;
**Selected layer** (Layer 1 / Layer 2 / Both) chooses which layer the layer
controls edit. Part controls: **Selected part level** (percent),
**Selected part pan**, **Selected part resonator send** (percent),
**Selected part bit reduction**, **Selected part wave fold**,
**Selected part drive** (all percent), **Selected part mute**, and
**Selected part solo**.

**Layer controls:** **Selected layer source** (Sine, Saw, HPF noise, LPF
noise, BPF noise), **Selected layer pitch** (semitones), **Selected layer
level** (percent), **Selected layer pitch mod source** (Rise envelope, Fall
envelope, Sine, Random) with pitch mod amount (semitones) and rate (Hz),
**Selected layer amp envelope type** (Linear AR, Exponential AR, Multi-peak
AR) with Attack and Release (seconds).

**Waveguide resonator (global):** **Resonator mode** (Tube / Strings),
**Resonator decay** and **Resonator body** (percent), **Resonator tune**
(semitones). Each part sends into it with its resonator send knob.

**Master section:** **Master saturation** and **Master compressor**
(percent), **Master mix level**, and **Part outputs mode** (Pre master (dry)
/ Post saturation and compressor) choosing whether the part outputs tap
before or after the master stage.

**CV modulation:** two assignable CV Mod slots (**CV Mod 1/2 destination**
and amount, percent) routed to layer/part destinations, plus per-part
**trigger**, **V/Oct**, and **mute CV** inputs. Outputs: **Part 1–6 outputs**,
**Mix left/right outputs**, and a **Polyphonic output** (parts on channels).

## Controls reference (selected-part editor unless noted)

| Control | Range | Default | Spoken value |
|---|---|---|---|
| Selected part / layer | 1–6 / Layer 1, 2, Both | 1 / Layer 1 | part/layer name |
| Layer source | Sine/Saw/HPF/LPF/BPF noise | Sine | label |
| Layer pitch / pitch mod amount | ±48 st | 0 st | semitones |
| Pitch mod rate | 0.1–50 Hz | 4 Hz | Hz |
| Amp attack / release | seconds | 0.005 s / 0.2 s | seconds |
| Bit reduction / wave fold / drive / resonator send | 0–100% | 0% | percent |
| Resonator tune | ±24 st | 0 st | semitones |
| Master saturation / compressor | 0–100% | 0% | percent |

## Ports

Per part (×6): Trigger Input, V/Oct Input, Mute CV Input, Audio Output.
Shared: CV Mod 1–2 Inputs; Mix Left/Right Outputs; Polyphonic Output.

## Building from source

Requirements: [VCV Rack](https://vcvrack.com/) 2.x and the
[Rack SDK](https://vcvrack.com/downloads/) for your platform, plus GNU Make and a
C++11 compiler. This plugin has no extra dependencies.

```
export RACK_DIR=/path/to/Rack-SDK
make            # build plugin.dylib / plugin.dll / plugin.so
make dist       # create dist/DigiDreamDrums-<version>-<os>-<cpu>.vcvplugin
make install    # build and install into your Rack user plugins folder
```

On Windows, build inside MSYS2 (mingw64 shell) with the Windows Rack SDK.
GitHub Actions builds all four packages (macOS x64 and ARM64, Windows x64,
Linux x64) on every push; pushing a tag such as `v2.0.0` publishes them as a
GitHub Release (the tag must match the version in `plugin.json`).

Design notes live in `Digital_Percussion_Synth_Design_Spec.md` with its
companion control spec, implementation plan, and poly-output amendment.

## Installation

Manual install: unzip the `.vcvplugin` package into Rack’s user plugins folder
(`Documents/Rack2/plugins-mac-arm64/` on macOS ARM64, `plugins-win-x64/` on
Windows, `plugins-lin-x64/` on Linux), then restart Rack. Or use `make install`
when building from source.

## Licence and origins

Digi Dream Drums is free software under the **GNU General Public License
v3.0 or later** (see the `LICENSE` file). Original implementation inspired by
Volca Drum-style sound-generation concepts; no third-party code or content is
included.

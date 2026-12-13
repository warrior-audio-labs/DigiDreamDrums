# Digital Percussion Synth Design Spec (working name)

## Summary
A new, separate VCV Rack digital percussion synthesizer module (plugin name/module name TBD).
Focused on sound generation (no sequencer, no sampling).

Inspiration/reference: Korg Volca Drum sound-generation concepts (researched), adapted into an accessible RackAccess-first VCV module.

## Confirmed decisions
- Completely new, separate module/plugin.
- 6 parts.
- 2 layers per part.
- Selected-part layout (RackAccess-friendly focused editor) instead of showing all 6 part controls at once.
- Include waveguide resonator as part of sound engine (core character).
- Trigger input per part.
- V/Oct input per part.
- Audio output per part.
- Main stereo mix output (L/R) in addition to 6 part outputs.
- Analog-style warming/saturation stage included (saturation stage).
- Basic compressor at end of sound stage included.
- No sequencer. No sampling. No effects beyond the engine’s shaping/resonator and the requested warming/compressor.

## Sound architecture (v1 target)

### Per part (6 parts)
- Part enable/mute (clear naming)
- Part level
- Part pan
- Part output (individual)
- Part send to resonator
- 2 layers per part

### Per layer (2 layers)
Each layer has:
- **Source**: sine, saw, HPF noise, LPF noise, BPF noise
- **Pitch** (base pitch)
- **Pitch mod source**: rise envelope, fall envelope, sine, random
- **Pitch mod amount**
- **Pitch mod rate/speed**
- **Amp envelope type**: linear AR, exponential AR, multi-peak AR
- **Amp attack**
- **Amp release**
- **Layer level** (or mix balance)

### Per-part shaping (Volca-style character)
- Bit reduction
- Wave fold
- Drive/overdrive

### Waveguide resonator (global, key Volca character)
- Mode: Tube / Strings (or equivalent clear names)
- Decay
- Body
- Tune
- Per-part send amount (in part controls)

### End-of-chain processing
- Analog-style warming/saturation (amount/drive)
- Basic compressor (simple controls, e.g. amount/threshold+makeup style kept accessible)

## Controls / layout (RackAccess-first)
Use selected-part focused layout:
- `Selected part` (1-6)
- `Selected layer` (1-2 / both? TBD)
- Part controls group (trigger/voice settings for selected part)
- Layer controls group (source/mod/env for selected layer)
- Part shaping group (bit reduction, fold, drive, level, pan, resonator send)
- Global resonator group
- Global output/master group (warming, compressor, mix level)

## Ports
### Inputs
- `Part 1 trigger` ... `Part 6 trigger`
- `Part 1 V/Oct` ... `Part 6 V/Oct`

### Outputs
- `Part 1 output` ... `Part 6 output`
- `Mix left output`
- `Mix right output`

## Accessibility / reliability notes
- Standard Rack params/ports only.
- No hidden menus required for core sound design.
- Clear labels with part/layer numbers.
- Contiguous param order by group.
- Safe DSP (clamp/NaN guards), sensible defaults, no crashes on extreme settings.

## Open questions (next)
- `Selected layer` will be a selector: Layer 1 / Layer 2 / Both (confirmed).
- V/Oct tracking: full melodic tracking (confirmed).
- Compressor: one-knob simple (confirmed).
- Trigger inputs support velocity (0-10V trigger level) (confirmed).

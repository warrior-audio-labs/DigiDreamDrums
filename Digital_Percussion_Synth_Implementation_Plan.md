# Digital Percussion Synth Implementation Plan (working name)

## Status
Co-design locked enough to scaffold. Name/slug TBD (use temporary working slug for scaffold).

## Phase 1 - Scaffold
- [ ] Create separate plugin skeleton (`plugin.json`, `Makefile`, `src/`, `res/`, `.gitignore`)
- [ ] Temporary working slug/name, version `2.0.0`, license GPL-3.0-or-later
- [ ] Compile empty module

## Phase 2 - Data model and IDs
- [ ] Stable param/input/output IDs in RackAccess order
- [ ] Part/layer data structures (6 parts x 2 layers)
- [ ] Selected-part/layer editor state
- [ ] JSON save/load

## Phase 3 - Core DSP engine
- [ ] Trigger detection + velocity per part
- [ ] V/Oct full melodic tracking per part
- [ ] Layer source generation (sine/saw/HPF-LPF-BPF noise)
- [ ] Pitch mod (rise/fall env, sine, random)
- [ ] Amp env (linear AR, exponential AR, multi-peak AR)
- [ ] Layer mix per part

## Phase 4 - Character shaping
- [ ] Bit reduction
- [ ] Wave fold
- [ ] Drive/overdrive
- [ ] Waveguide resonator (Tube/Strings), per-part send, decay/body/tune

## Phase 5 - Master stage
- [ ] Saturation stage (analog-style warming)
- [ ] One-knob compressor
- [ ] Mix level + stereo mix output
- [ ] Per-part outputs

## Phase 6 - UI/accessibility
- [ ] Selected part/layer controls
- [ ] Clear labels and contiguous groups
- [ ] Panel layout matches tab order
- [ ] Status/readout behavior if needed

## Phase 7 - Quality pass
- [ ] Build/dist
- [ ] NaN/Inf/clamp safety
- [ ] CPU/performance sanity
- [ ] RackAccess naming/order review
- [ ] Docs/memory update

## Risks
- Waveguide resonator stability/tuning (must clamp/guard).
- Noise filters need stable/simple implementation.
- CPU with 6x2 voices + resonator (keep efficient).
- Avoid hidden menus for core sound design.

# Memory Writes - Digi Dream Drums (working name decided by user)

## 2026-12-06 - Initial co-design

### Project
- New, separate VCV Rack plugin/module: **Digi Dream Drums** (user-named).
- Digital percussion synthesizer inspired by Korg Volca Drum sound generation concepts.
- No sequencer, no sampling, no effects beyond engine shaping/resonator and requested warming/compressor.

### Confirmed by user
- 6 parts.
- 2 layers per part.
- Selected-part layout (RackAccess-friendly focused editor).
- Selected layer selector: Layer 1 / Layer 2 / Both.
- Include waveguide resonator (core sound character).
- Trigger input per part (velocity supported, 0-10V).
- V/Oct input per part (full melodic tracking).
- Audio output per part.
- Main stereo mix output (L/R) in addition to part outputs.
- Analog-style warming = saturation stage.
- Basic one-knob compressor at end of sound stage.

### Research notes
- Volca Drum: 6 parts, 2 layers each. Layer = source + pitch mod + amp env.
- Sources: sine, saw, HPF noise, LPF noise, BPF noise.
- Pitch mod: rise/fall env, sine, random; amount/rate.
- Amp env: linear AR, exponential AR, multi-peak AR.
- Per-part shaping: bit reduction, wave fold, drive/overdrive.
- Waveguide resonator (Tube/Strings), decay/body/tune, per-part send.

### Next step
- Lock remaining control details and scaffold plugin.


## 2026-12-06 - Docs added
- Added `Digital_Percussion_Synth_Control_Spec.md`.
- Added `Digital_Percussion_Synth_Implementation_Plan.md`.
- Ready to scaffold with temporary working name/slug when user confirms.


## 2026-12-06 - Scaffold/build pass
- Name confirmed by user: `digi dream drums` (display name). Slug remains `DigiDreamDrums`.
- Scaffolded plugin files and first-pass module implementation (`src/DigiDreamDrums.cpp`).
- Implemented: 6 parts x 2 layers data model, selected part/layer editor sync, all declared params/ports, trigger+velocity+V/Oct, basic sources (sine/saw/HPF-LPF-BPF noise), pitch mod, AR/multi-peak envelopes, bit reduction/fold/drive, simple resonator, saturation + one-knob compressor, stereo mix + per-part outputs, JSON save/load.
- Build passes (`make -j4 RACK_DIR=$HOME/Rack-SDK`).
- Not finished/refinement needed: resonator is simple approximation (needs tuning/stability listening), selected-part editor UX needs real RackAccess testing, no dist/test build yet, needs full QA sweep and sound tuning.


## 2026-12-06 - Refinement pass (no user-testing gate)
- Fixed resonator delay buffer to be sample-rate aware (supports high sample rates).
- Added NaN/finite guards on resonator/part output.
- Tuned master saturation/compressor for "make drums sound big" goal.
- Added more usable default drum starting patches per part (kick/snare/perc/tom/hat/metallic).
- Added context menu: Reset selected part, Reset all parts.
- Confirmed no requested features left unimplemented in v1 spec.
- Remaining work is only user-driven sound/tuning feedback after test.


## 2026-12-06 - Deep sweep/cleanup pass
- Bug fixes:
  - Added onReset() to reset internal part/layer state + engine state + sync editor params (previously Rack reset left internal state stale).
  - Added onRandomize() as safe reset-to-defaults (avoids broken random state).
  - Made resonator delay buffer sample-rate aware and re-init on sample-rate change.
  - Added finite/NaN guards for resonator and output path.
  - Fixed minor multi-peak envelope end-state logic.
  - Removed unused code (dbToGain, unused variable/include).
- Accessibility/usability/stability improvements:
  - Context menu: Copy selected part, Paste to selected part, Reset selected part, Reset all parts.
  - Better default per-part drum starting patches.
  - Master saturation/compressor tuned for "big drums".
- Build/dist clean pass completed.
- Test build copied to: `/Users/studiomac/Desktop/test builds/mac/Digi dream drums/DigiDreamDrums-mac-arm64.vcvplugin`


## 2026-12-06 - Tab order + part output mode
- Adjusted RackAccess tab order: master mix outputs moved into master group (after Mix level / Part outputs mode) before per-part ports.
- Added `Part outputs mode` param: Pre master (dry) / Post saturation and compressor. Default pre-master.
- Post-master mode applies saturation+compressor+mix level to individual part outputs too (for sending warmed parts to FD16).
- Rebuilt and copied test build.


## 2026-12-06 - Save/load state bug fix
- User reported: module not saving state between VCV Rack sessions.
- Cause (likely): selected-part editor sync could conflict with patch-load timing (process applying/syncing at wrong moment around param/data restore).
- Fix: on load/reset/constructor, invalidate selection (`lastSelectedPart/layer = -1`) so next process syncs internal state -> editor params; added one-frame `justSynced` guard to avoid overwriting restored internal state.
- Rebuilt/dist/copied test build.


## 2026-12-06 - Save/load refactor (reliable backing params)
- User reported state still not saving. Debug showed edits applied and autosave saved, but on reload the running instance got defaults (dataFromJson not applied to the running instance in observed sequence).
- Refactor: added backing Rack params for every part/layer field (144 params) as persistent storage (Rack saves/restores params reliably).
- Editor params remain the focused RackAccess UI. Edits write to internal state + backing params. On first sync/load, internal state is restored from backing params, then editor synced.
- dataToJson/dataFromJson kept as backup.
- Clean build/dist/test build updated.

## 2026-12-07 - DSP deep-dive/tightening pass
- Reviewed DSP/helpers/process path (envelopes, noise, fold/bitcrush/drive, resonator, master saturation/compressor, output routing).
- Saturation: removed wet-mix jump (was jumping to 40% wet when enabled); now wet mix scales smoothly with saturation amount.
- Compressor: tightened behavior to avoid below-threshold boost; compression now acts on signal above threshold with gentler makeup gain (more predictable).
- Added finite checks for master/mix outputs and DC blocker on stereo mix outputs.
- Added mix DC state reset on module reset.
- Kept existing save/load, selected-editor sync, CV mod, resonator, and part-output mode behavior intact.
- Build verified clean after DSP pass (`make -j4 RACK_DIR="$HOME/Rack-SDK"`, normal macOS SDK libc++ warning only). No test build made.
- Added gentle soft limiting (tanh) to final stereo mix outputs and part outputs to avoid harsh digital clipping at hot levels.

## 2026-12-09 — Tab-order review corrections and fixes
- Correction to the earlier entry above ("master mix outputs moved ... before per-part ports"): that move is not in the shipped code. Actual widget/tab order is ports (22-39), CV mod (40-51), then master params and Mix L/R outputs last (52-57). This order is retained deliberately; the stale claim is superseded by this entry and by the Control Spec stops 22-57 listing.
- RackAccess naming: editor params now carry context (`Selected part ...`, `Selected layer ...`, `Master saturation/compressor/mix level`); CV destination labels likewise say Selected part/layer for per-part targets and keep `(global)` for global targets. Param IDs unchanged. `Selected part` quantity now speaks `Part 1`..`Part 6` (underlying range stays 1-6 for patch compatibility).
- Panel: Resonator Tune knob moved from the Saturation/Compressor row (18,260) to (138,230) in the resonator row; SVG rewritten with per-knob labels, part numbers aligned to the actual port rows (y50-140), and the Mix L/R label placed above the mix outputs.
- Control Spec extended with tab stops 22-57 (per-part ports, CV mod slots, master/output group). Build verified clean (`make -j4 RACK_DIR="$HOME/Rack-SDK"`, SDK warning only). Not packaged/installed in this pass. Still to verify in real RackAccess: that the 144 hidden backing params (no widgets) are invisible to traversal.
- Part mute/solo with CV added 2026-12-10 at user request: appended editor switches Selected part mute / Selected part solo (stored per part in appended backing params and patch JSON), plus a dedicated Part 1-6 mute CV input per part (gate at or above 1 V mutes momentarily). Audible rule: stored mute or mute-CV gate mutes; if any part is soloed, only soloed parts sound (a muted-plus-soloed part silences everything, FD16-style). Panel widened 210 -> 240px for the mute CV column (existing param/input IDs unchanged, old patches default unmuted/not soloed). Compiled clean and -Wall/-Wextra syntax clean. Not packaged/installed pending user go-ahead.
- Full sweep block 2026-12-10 (debug, stability/accessibility/reliability, cleanup, refinements, then package/install) at user direction: no defects found in the mute/solo/CV implementation (editor sync, backing/JSON storage, combined solo logic, and message-free direct audibility gating re-verified by inspection, static counts, and -Wall/-Wextra syntax checks); no cleanup edits needed. Packaged as plain-named DigiDreamDrums-mac-arm64.vcvplugin and clean-installed, installed dylib SHA-256 ee329125d94b0ab670aa757d4e4a7a7a956cfe376a538a68d290ad8f1dae83a8 verified identical to the packaged dist build.
- Polyphonic output amendment designed 2026-12-12 (companion to new Comp8 tape compressor module, owner decision): append POLY_OUTPUT (6 ch) mirroring discrete part outputs exactly incl. Pre/Post master mode; jack placed per panel audit (bounds/overlap script check, SVG from final coords, grow panel minimally if needed); no DSP/JSON changes, old patches unchanged. Full amendment spec in this folder: Digital_Percussion_Synth_Poly_Output_Amendment.md. NOT built yet - builds after Comp8 in the same pass on owner go-ahead.
- Polyphonic output BUILT 2026-12-12 (companion to Comp8, per Digital_Percussion_Synth_Poly_Output_Amendment.md): appended POLY_OUTPUT (6ch) after MIX_RIGHT_OUTPUT, mirroring discrete part outputs exactly incl Pre/Post master mode (same computed `out` written to poly channel p); jack at (150,602) right of Mix R (32px clear), SVG label added; no DSP/JSON changes, old patches unchanged. Compiles clean, packaged plain-named DIGIDREAM refresh to test builds/Digi dream drums, clean-installed HASH-OK SHA-256 11a01329753b0c09d3599ae0edc0cf60f3ec74a490033e0e51ac47eaddae3525. Restart Rack; ear test: poly ch1-6 match discrete incl Pre/Post toggle, feed Comp8 poly in.

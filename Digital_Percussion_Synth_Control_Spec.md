# Digital Percussion Synth Control Spec (working name)

RackAccess-first: selected-part editor, standard controls, contiguous groups.

## Inputs
- `Part 1 trigger input` ... `Part 6 trigger input` (velocity-sensitive)
- `Part 1 V/Oct input` ... `Part 6 V/Oct input`

## Outputs
- `Part 1 output` ... `Part 6 output`
- `Mix left output`
- `Mix right output`

## Panel param order (contiguous groups)

### 1. Selection group
1. `Selected part` (1-6)
2. `Selected layer` (Layer 1 / Layer 2 / Both)

### 2. Part group (selected part)
3. `Selected part level`
4. `Selected part pan`
5. `Selected part resonator send`
6. `Selected part bit reduction`
7. `Selected part wave fold`
8. `Selected part drive`

### 3. Layer source group (selected layer)
9. `Selected layer source` (Sine / Saw / HPF noise / LPF noise / BPF noise)
10. `Selected layer pitch`
11. `Selected layer level`

### 4. Layer pitch mod group
12. `Selected layer pitch mod source` (Rise env / Fall env / Sine / Random)
13. `Selected layer pitch mod amount`
14. `Selected layer pitch mod rate`

### 5. Layer amp envelope group
15. `Selected layer amp envelope type` (Linear AR / Exponential AR / Multi-peak AR)
16. `Selected layer amp attack`
17. `Selected layer amp release`

### 6. Global resonator group
18. `Resonator mode` (Tube / Strings)
19. `Resonator decay`
20. `Resonator body`
21. `Resonator tune`

### 6a. Per-part ports (tab stops 22-39)
Per part 1-6, contiguous: `Part N trigger input`, `Part N V/Oct input`, `Part N output`.

### 6b. CV mod slots (tab stops 40-51)
Per slot 1-4, contiguous: destination switch, amount knob, CV input.

### 7. Master output group (tab stops 52-57)
52. `Master saturation` (analog-style warming)
53. `Master compressor` (one knob)
54. `Master mix level`
55. `Part outputs mode` (switch)
56. `Mix left output` (port)
57. `Mix right output` (port)

## Notes
- Selected-part/layer editor edits the selected part/layer state. Editor parameter names carry their context (Selected part ..., Selected layer ...) so VoiceOver announcements identify the target without relying on selector memory. `Selected part` is a named switch (Part 1-Part 6), matching `Selected layer`.
- Tab order groups: selection, selected-part editor, selected-layer editor (source, pitch mod, amp envelope), global resonator, per-part ports, CV mod slots, master/outputs last. Panel positions must not contradict this order (the printed part numbers align with the part port rows).
- V/Oct is full melodic tracking.
- No sequencer, no sampling.

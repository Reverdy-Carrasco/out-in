# out-in

An [open-field](https://github.com/LaP0573/open-field) pack for the OP-1 Field (OS 1.7.3): choose where the input screen's **OUT-IN** source takes its sound, and resample the tape onto itself without changing its level, tape tricks included.

| Default | Another source |
|---|---|
| ![OUT-IN menu by default: SOURCE on MASTER](docs/images/menu-default.png) | ![OUT-IN menu: SOURCE on MIXER](docs/images/menu-mixer.png) |

*Captured in the op1emu emulator.*

## Setting

SHIFT + COM, then T1, PACKS, OUT-IN. The setting is kept after a restart.

| SOURCE | What OUT-IN records |
|---|---|
| **MIXER** | The tracks and the instrument, mixed, before the EQ |
| **EQ** | After the EQ, before the effect |
| **FX** | After the effect, before the master |
| **MASTER** (default) | The unit's output, as stock |

What you hear does not change, only what is recorded. The level on the input screen follows the source, so TRIG stays right.

## Level

On a stock unit, a track recorded again through OUT-IN comes back 1.7 dB louder. With the pack, it keeps its level, from any source: **set the record level to its top**, and leave the EQ, the effect, the master and the faders neutral. What you change there is still recorded.

- A lower record level still records lower, as stock.
- Above about -7 dBFS, the unit itself softens the peaks of the tape when it plays. That is recorded too.
- In a sampler, every source records at the stock level of OUT-IN.
- The metronome is added after the master: only MASTER records it.

## Tape tricks in a take

On a stock unit, the recording follows the playing head: hold `4` (break), `5` (reverse) or `6` (chop) while you record, and the trick is lost. With the pack, **what you hear is what gets recorded**, whatever the input: the recording goes straight on while the playing head does the trick.

- When you release the keys, the tape resumes in time, with the recording. This applies to the three keys, only during a take.
- With OUT-IN, the part just recorded is left out of the trick's sound, so that it does not double.
- With the tape stopped, or playing without recording, everything is as stock.

## Install

The pack needs open-field's base 32 or later (`base.pack`).

1. Remove `resampling.pack` if you have it: it is the first version of this pack.
2. Copy [`out/out-in.pack`](out/out-in.pack) into `user/pk/`.
3. Restart the unit, then choose the setting.

If the unit does not start, hold `Help` at boot to disable all packs, then delete the file.

## State

**Version 3, 27 December 2026. Tested in the [op1emu](https://github.com/atticusmas/op1emu) emulator, not yet on a real OP-1 Field.** Version 2, without the tape tricks, was tested on the unit.

Checked in the emulator:

- tape to tape, record level at its top: the level is kept within 0.02 dB, from the four sources;
- the EQ does not change a MIXER take, and the master does not change an FX take;
- drum sampler: the four sources record at the stock level;
- break, reverse and chop in a take, alone, together and in quick succession: the take matches the unit's output as closely as a take without tricks;
- the same with a loop, at another tape speed, with the tape playing backwards, and with an 8 second reverse;
- running alongside master mod, tape operations, tape tricks, radio settings, loopback, sidechain, 8 tracks and mictrig, also at the unit's own timing.

Not checked: the synth sampler, undo after a take with tricks, an external clock, recording on tracks 5 to 8 of 8 tracks.

## How it works

See [`docs/how-it-works.md`](docs/how-it-works.md).

## Build

In an open-field checkout with the open-xy toolchain, copy `examples/out-in/` into its `examples/`, then:

```bash
python3 -I tools/table_build.py --profile examples/out-in/profile.json --all
python3 -I tools/pack_build.py card \
    --recipe examples/out-in/recipe.json \
    --out examples/out-in/out-in_card.s
python3 -I tools/pack_build.py build3 \
    --recipe examples/out-in/recipe.json \
    --profile examples/out-in/profile.json \
    --out out/out-in.pack
```

Built with open-field commit `da7af42` and open-xy commit `f10f6bd`.

No firmware binary is in this repository.

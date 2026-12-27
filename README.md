# out-in

An [open-field](https://github.com/LaP0573/open-field) pack for the OP-1 Field (OS 1.7.3): choose where the input screen's **OUT-IN** source takes its sound, and resample the tape onto itself without changing its level.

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

## Install

The pack needs open-field's base 32 or later (`base.pack`).

1. Remove `resampling.pack` if you have it: it is the first version of this pack.
2. Copy [`out/out-in.pack`](out/out-in.pack) into `user/pk/`.
3. Restart the unit, then choose the setting.

If the unit does not start, hold `Help` at boot to disable all packs, then delete the file.

## State

**Version 2, 27 December 2026. Tested on a real OP-1 Field and in the [op1emu](https://github.com/atticusmas/op1emu) emulator.** Version 1, named resampling, had no level correction.

Checked in the emulator:

- tape to tape, record level at its top: the level is kept within 0.02 dB, from the four sources;
- the EQ does not change a MIXER take, and the master does not change an FX take;
- drum sampler: the four sources record at the stock level;
- the unit's output is identical with and without the pack;
- running alongside master mod, tape operations, tape tricks, radio settings, loopback, sidechain, 8 tracks and mictrig, also at the unit's own timing.

Not checked: the synth sampler.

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

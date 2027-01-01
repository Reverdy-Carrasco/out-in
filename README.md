# out-in

An [open-field](https://github.com/LaP0573/open-field) pack for the OP-1 Field (OS 1.7.3): choose where the input screen's **OUT-IN** source takes its sound, and resample the tape onto itself: at the same level, over the track that plays, tape tricks included.

| Default | Another source |
|---|---|
| ![The input screen on OUT-IN, MASTER over its name](docs/images/input-out-in.png) | ![The input screen on OUT-IN, MIXER over its name](docs/images/input-mixer.png) |

*Captured in the op1emu emulator.*

## Setting

Open the input screen (`shift` + `input`, from the tape, the synth or the drum) and turn the blue knob to OUT-IN. The source shows over its name: turn the **ochre** knob to change it. It is kept after a restart.

Up to version 9, the setting was a menu under PACKS. That menu is gone, and its choice is not carried over: the source starts on MASTER.

| Source | What OUT-IN records |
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

On a stock unit, the recording follows the playing head: hold `4` (break), `5` (reverse) or `6` (chop), or turn the blue knob while you record, and what you heard is lost. With the pack, **the recording goes straight on, and what you hear is what gets recorded**, whatever the input.

![A take during a reverse: the red clip goes on to the right while the head moves back](docs/images/take-goes-on.png)

- The playing head goes where the trick takes it, and the two may drift apart. The red clip keeps growing at the tape's speed.
- When you release the key, the tape resumes as it does without a take. With [tape tricks](https://github.com/Reverdy-Carrasco/tape-tricks) 2 or later, its settings apply here too: FREE, IN TIME or STOCK.
- The blue knob is as gentle in a take as in playback. On a stock unit, it speeds the tape up 16 times more, and slows it down twice as much.
- After STOP, the head stays where it is, which may not be the end of the clip.
- A take without tricks lines up with the tape as stock. So does `REC` with the blue knob, the tape stopped.

## Resample over a track

On a stock unit, a take is added to what its track holds. With the pack, **a take from OUT-IN replaces it**, so you can resample a track onto itself.

![A take over a full track: the red clip replaces the blue one](docs/images/take-over-track.png)

- The track plays its old sound until the take ends, tape tricks included. Then it plays the take.
- In a loop, each pass replaces the one before.
- Where the take starts or stops in the middle of a sound, 3 ms blend the two.
- Undo brings the old sound back.
- With [tape automation](https://github.com/LaP0573/open-field-packs) 16 or later, the track's level goes back to 100 over the take, which already holds the automation. Before and after, the levels stay as they were. Undo and redo follow. With version 15, the levels stay over the take: set them back to 100 yourself.
- A take belongs to the tape it started on. If you load another tape while it runs, the pack writes nothing on the new tape and leaves its levels alone.
- The other inputs still add to the track, as stock. So does `REC` with the blue knob, the tape stopped.

## Install

The pack needs open-field's base 41 or later (`base.pack`).

1. Remove `resampling.pack` if you have it: it is the first version of this pack.
2. Copy [`out/out-in.pack`](out/out-in.pack) into `user/pk/`.
3. Restart the unit, then choose the source on the input screen.

If the unit does not start, hold `Help` at boot to disable all packs, then delete the file.

## State

**Version 10, 2 January 2027. Tested on a real OP-1 Field**, and in the [op1emu](https://github.com/atticusmas/op1emu) emulator.

Checked in the emulator:

- the source on the input screen of the tape and of the drum sampler, kept after a restart; the take is the same as version 9's from each of the four sources;
- the input screen with [loopback](https://github.com/seajaysec/loopback-op1f);
- another tape loaded during a take: its sound and its levels stay as they were (the tape change was tried on the unit too, on a stretch without levels);
- tape to tape, record level at its top: the level is kept within 0.02 dB, from the four sources;
- the EQ does not change a MIXER take, and the master does not change an FX take;
- drum sampler: the four sources record at the stock level;
- break, reverse, chop and the blue knob in a take, alone, together and in quick succession: the take matches the unit's output;
- the same with a loop, with an 8 second reverse, and with the settings of tape tricks on STOCK, FREE and IN TIME;
- the blue knob: the same speed in a take as in playback;
- a take over a full track, with the same tricks, in a loop and at the unit's own timing: it matches the unit's output, and the track plays its old sound meanwhile;
- undo after such a take: the old sound is back, bit for bit;
- a trip to the scratch of [scratch tape](https://github.com/LaP0573/open-field-packs) and back, then undo or redo: the sound and the levels follow;
- another input still leaves what the track holds;
- running alongside master mod, tape operations, tape tricks, radio settings, loopback, sidechain, 8 tracks and mictrig, also at the unit's own timing.

Not checked: the synth sampler, an external clock, recording on tracks 5 to 8 of 8 tracks.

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

## License

MIT, see [LICENSE](LICENSE). By Reverdy-Carrasco, on top of [open-field](https://github.com/LaP0573/open-field).

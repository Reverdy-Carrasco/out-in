# out-in

Choose what OUT-IN records, and resample the tape onto itself: at the same level, over the track that plays, tape tricks included.

![The input screen on OUT-IN, MIXER over its name](docs/images/input-mixer.png)

## Choose the source

`shift` + `input` then turn `blue` to OUT-IN

Turn `ochre`. The source shows over OUT-IN, and is kept after a restart.

- **MIXER**: the mix before the EQ.
- **EQ**: after the EQ, before the effect.
- **FX**: after the effect, before the master.
- **MASTER**: the output.

## Record

`shift` + `input` then turn `blue` to OUT-IN

![The input screen on OUT-IN](docs/images/input-out-in.png)

On the tape, set the record level to its top: an untouched track keeps its level.

## Resample over a track

With OUT-IN, a take replaces what its track holds. The track plays its old sound until you stop, then it plays the take.

![A take over a full track: the red clip replaces the blue one](docs/images/take-over-track.png)

Undo brings the old sound back. With tape automation 16 or later, the track's level goes back to 100 over the take, and undo brings the old levels back too. With version 15, the levels stay: set them back to 100 yourself. The other inputs still add to the track.

## Tape tricks

While you record, hold `4`, `5` or `6`, or turn `blue`

What you hear is recorded. The clip goes straight on, even when the head moves away from it.

## Good to know

- What you hear does not change.
- A lower record level records lower.
- The metronome is only recorded with MASTER.

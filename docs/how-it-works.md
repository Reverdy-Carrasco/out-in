# How it works

The pack changes seventeen places of the firmware, eight bytes each. The loader checks each place before changing it. Addresses are for the stock `os.ldr` 1.7.3, SHA-256 `d134eb1ac7ad88e8370d988329cd5d7419f016005b1d269034f9cf7166fad0ec`.

Source: `out-in.cpp`, `page.cpp`, `heads.cpp`, `over.cpp`, `levels.cpp`, `taps.s`.

| Address | What the pack does there |
|---|---|
| `0x11a02d76` | Before the EQ: reads the source, copies the block for MIXER |
| `0x11a02d92` | After the EQ: copies the block for EQ |
| `0x11a030b4` | Before the master: copies the block for FX, sets the level and measures it |
| `0x11a031f0`, `0x11a031f8` | The OUT-IN source: copies the output for MASTER, then hands the copy to the firmware |
| `0x11a07aa4` | The recording stage: lends it a head of its own while a trick is held |
| `0x8c0c2e66` | The blue knob on the tape: as gentle in a take as in playback |
| `0x11a07ef4` | The recording stage asks for a piece of the tape in memory: a take from OUT-IN gets one of the pack's |
| `0x11a07d5c` | The recording stage's loop, one frame: a take from OUT-IN puts it into the queue |
| `0x8f01f6f8` | The tape's service: writes the queue over the track |
| `0x8fc21c14` | The tape's read: loads the track from where it lay before the take |
| `0x8d516fc8`, `0x8d516fd4` | The input screen's level for OUT-IN |
| `0x8d5170c4`, `0x8d5170d0` | The input screen's held peak for OUT-IN |
| `0x8c0d2118` | The input screen's ochre knob: on OUT-IN, chooses the source |
| `0x8fc5f448` | The input screen's draw: writes the source over OUT-IN |

Once per block of 64 frames, the firmware mixes the tape and the instrument into two sums (`0x119027a0` left, `0x119028a0` right). The EQ and the effect work on them in place, then the master writes the output elsewhere (`0x119029a0`, `0x11902aa0`). With OUT-IN, the firmware copies that output to where the instrument usually arrives, and records it from there. The pack gives it a copy taken earlier instead. The output, the album and the USB sound still read the firmware's own output.

## Level

| Step | Gain |
|---|---|
| The tape plays | 0.63675 |
| The master, at its stock settings | 1.5 |
| The tape records, record level at its top | 1.2735 |

Tape to tape is 0.8109 before the master (-1.8 dB) and 1.2163 after it (+1.7 dB). The pack multiplies the copy by the inverse: 1.2332 for MIXER, EQ and FX, 0.8222 for MASTER.

A sampler does not go through the tape. While one records (`0x11902e40` is not 0), MASTER keeps the firmware's level and the other sources get the master's 1.5.

## Two heads

The firmware has one head (`0x11905a18`). Its recording stage, called once a block after the tape was read, works out from it how much to write, up to its own mark (`0x11905a30`). When something moves the head, the recording follows.

At the first trick, or the first push of the blue knob (`0x11905a40`, `0x11905a44`), the pack starts a second head where the first one stands. It moves at the tape's playing speed, loop included, until the take ends. The pack puts that head, its speed and its level in the firmware's words for the time of the stage's call, then puts the firmware's back. The rest of the recording is the firmware's own: the tape's cache, the clip, the fades.

The pack never moves the playing head. If it comes to run beside the second one again, within a frame and a half, the firmware works alone until the next move.

Before the first move, the firmware works alone too: a take follows the tape's start and its changes of speed as stock. A take made with `REC` and the blue knob, the tape stopped (`0x848ce528` is 5), is left to it.

With OUT-IN, the track being recorded is silenced through the base's tape gain (base 56 or later) while the playing head is over what the take has just laid.

The pack offers the name `op1f_out_in_heads_1`. A pack that moves the tape can import it weakly, to know that a take no longer follows the head.

## A take that replaces its track (version 6)

The firmware adds a recording to the very memory the track is played from. For a take from OUT-IN, `over.cpp` keeps the two apart:

- The recording stage's loop hands each frame and its place on the tape to a queue of 3 seconds, in place of adding it.
- The tape's service, in the background, writes the queue over the track on the storage, a piece of 16,384 frames at a time.
- Until the take ends, that service loads the track from where its pieces stood before. The firmware keeps them for its undo.
- At the end the rest is written and the track is loaded again.

The pack asks the base for 1.31 MiB of working memory. Without it, or on tracks 5 to 8 of another pack, a take is added as stock.

## Tape automation's levels (version 7)

The take holds the levels the track was played with. `levels.cpp` reads the track's marks from tape automation, sets level 100 over the stretches the take has touched, and hands the list back through `op1f_tape_auto_set`, which tape automation offers from version 16. Without that name, nothing is done. A change under way at the take's end goes on along the same line, in pieces of a quarter beat or more. The marks from before the last sixteen takes are kept, and follow the unit's undo and redo.

## A tape loaded during a take (version 8)

Each take keeps the number of the tape it started on (`0x848cfcec`). When another tape is loaded before the take is fully written, `over.cpp` drops the rest instead of writing it there: up to version 7 one piece of 16,384 frames of the take, about a third of a second, went onto the new tape. `levels.cpp` leaves the new tape's marks alone. The clip the firmware lays on the new tape is the firmware's own, with or without this pack.

## Undo after a trip to another tape (version 9)

The unit forgets its undo when a tape is loaded, but the base can keep it for a pack: scratch tape does, on the way to the scratch and back. Version 8 forgot its takes at every load, so the undo brought the sound back and not the levels. Now each take is kept together with its tape, and used only while that tape is loaded. A step of the undo counts as a take's only when it goes between the very pieces of storage the track held before the take and with it.

## The source on the input screen (version 10)

On the radio, the ochre knob sets the frequency; on OUT-IN the firmware does nothing with it. `page.cpp` uses it there, with as many detents for a step as the blue knob has for the inputs.

The word is a label made by the firmware's own function, with the size and the centre of the name OUT-IN, 16 pixels higher, in the unit's ochre (`0x84c96ae0`), which the radio's frequency takes too. It is drawn after the screen, and follows OUT-IN when the firmware or another pack moves it. The screen's picture is not changed.

The choice is one word in `user/pf/out-in/source`, written a second and a half after the last turn.

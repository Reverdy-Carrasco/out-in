# How it works

The pack changes ten places of the firmware, eight bytes each. The loader checks each place before changing it. Addresses are for the stock `os.ldr` 1.7.3, SHA-256 `d134eb1ac7ad88e8370d988329cd5d7419f016005b1d269034f9cf7166fad0ec`.

Source: `out-in.cpp`, `heads.cpp`, `taps.s`.

| Address | What the pack does there |
|---|---|
| `0x11a02d76` | Before the EQ: reads the setting, copies the block for MIXER |
| `0x11a02d92` | After the EQ: copies the block for EQ |
| `0x11a030b4` | Before the master: copies the block for FX, sets the level and measures it |
| `0x11a031f0`, `0x11a031f8` | The OUT-IN source: copies the output for MASTER, then hands the copy to the firmware |
| `0x11a07aa4` | The recording stage: lends it a head of its own while a trick is held |
| `0x8d516fc8`, `0x8d516fd4` | The input screen's level for OUT-IN |
| `0x8d5170c4`, `0x8d5170d0` | The input screen's held peak for OUT-IN |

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

The firmware has one head (`0x11905a18`). Its recording stage, called once a block after the tape was read, works out from it how much to write, up to its own mark (`0x11905a30`). When a trick moves the head back, so does the recording.

While a trick is held in a take, the pack moves a second head at the tape's playing speed, loop included. It puts that head, its speed and its level in the firmware's words for the time of the stage's call, then puts the firmware's back. The rest of the recording is the firmware's own: the tape's cache, the clip, the fades.

When the keys are up, the pack asks the firmware for a jump to the second head. The jump waits one block, so the pack asks for the place of the next one. Once the two heads meet, the firmware works alone again.

With OUT-IN, the track being recorded is silenced through the base's tape gain (base 56 or later) while the playing head is over what the take has just laid.

# Contract: the MPEG audio decoder (`CMpegBase`)

**Contract: approved by the user (2026-12-23).** `notes/decisions.md`, "Fable 5.2 independent review #1 decisions", item 2:
the MPEG decoder may be `replaced` with a standard open-source library, linked in the standalone build.
Status: **implemented** (lane 261226zn, 2026-12-26) with minimp3, in the hosted game as well as in the standalone build; not yet
listened to in either.
Source: `src/audio/CMpegBase.{h,cpp}`; the library is the CMake target `ts2minimp3`. Status rows: `db/status/CMpegBase.jsonl`.
Tests: `tests/audio_mpeg_decoder.cpp` (`MpegDecoder_*`). Library entry: `db/third-party.jsonl`.

The decoder is third-party code of an unknown vendor, statically linked (class `CMpegBase`; its sections are called
`LBMPEG_D` and `LBMPEG_DATA`), about 30 KB. It turns one MP3 frame into 16-bit samples. Its only client is EA's
`cHitMp3DecoderDataSource` (class id `0x3cec2b47`), which plays MP3 streams: custom music, and any other sound that
`cTSAudioResourceManager::CreateDecoder` (0x22c05a) finds to be neither XA nor WAV.

**`cHitMp3DecoderDataSource` and its director are EA's own code and not covered.** They are reimplemented and verified like
any other class; so are the frame-header reader 0xb388ad and the ID3v2 tag size 0xb386a3, which the data source uses to
find frames.

## 1. Interface

The data source owns one decoder object (0x4a60 bytes, pointer at +0xbc): `CMpegBase` with a small class derived from it
that keeps the input and hands out samples. It uses five functions and reads none of the object's members:

| RVA | Role | Signature |
|---|---|---|
| `0xc94c52`, then `0xb38dcc` | constructor, reset (inlined `new` in `Init`, 0xb3871a) | `__thiscall`, no arguments |
| `0xb381cd` | deleting destructor | `__thiscall (int flags)` |
| `0xb38509` | give it a frame | `int __thiscall (const uint8_t *frame, int bytes, int maxFrames)` |
| `0xb3830e` | take samples | `int __thiscall (int16_t *const channels[2], int maxFrames)` |

The derived class is EA's own and `verified`: `cHitMp3Decoder` (`src/audio/cHitMp3DecoderDataSource.h`). Ours replaces the class
under it, `CMpegBase`, at the five functions that `cHitMp3Decoder` calls (section 4). It reads and writes a few of `CMpegBase`'s
members directly (samples, layer, sizes, channels, input), so ours keeps those at their places; the rest of the layout is free, and
minimp3's state is in it, without a heap block.

## 2. What the original does

**Give a frame (0xb38509).** Returns -1 while bytes of the previous frame are left, -2 for fewer than 4 bytes or a header
it refuses, otherwise 0. It keeps the pointer, not a copy; the frame has to stay in place until its samples are taken.
`maxFrames` limits what later calls hand out; the data source passes -1 (no limit).

The header check (0xc94fc4) wants all 12 sync bits. It therefore accepts MPEG-1 and MPEG-2 (32, 44.1, 48 and 16, 22.05,
24 kHz) and refuses MPEG-2.5, Layer I, and a bit-rate index of 0 (free format), the last with a `printf` nobody sees.

**Take samples (0xb3830e).** Decodes frames and copies signed 16-bit samples, one array per channel, until it has
`maxFrames` or the input is used up. Returns the number of samples per channel.

- A frame of MPEG-1 Layer III gives 1152 samples per channel, one of MPEG-2 gives 576.
- **The first samples after a reset are dropped** (table at 0xe836dc): 1105 for Layer III, the delay of a usual encoder and
  decoder together. The first MPEG-1 frame so gives 47 samples.
- For a mono stream only `channels[0]` is written.
- **A frame that can't be decoded is silence of the frame's length**, not a gap. This is what happens to a first frame
  whose bit reservoir reaches back into a frame that was never given (a file cut in the middle, a seek).
- Layer II passes the header check but has no decoder: 0xc94ce8 reports success without writing samples, so the
  output is whatever the buffer held.
- The 16-bit checksum of protected frames is skipped, not checked.

**State.** The bit reservoir, the overlap of the hybrid filter bank and the synthesis window carry over from frame to
frame. Only a new object starts fresh: the data source's rewind (0xb38ca3) and seek (0xb38e1a) don't touch the decoder, so
the first frame after a rewind still overlaps with the last one before it, and the 1105 samples are not dropped again.

**Arithmetic.** With MMX (always, today) the subband samples are rounded to 16 bits before an integer synthesis filter
(0xf1180, 0xc98e73). Without it a floating-point filter runs (0xc9a4bb). The two don't agree in the last bits.

## 3. What the rest of the game reads back

Only the data source calls the decoder (`tools/xrefs.py`, and the callee lists of `db/functions.jsonl`), and only from
`Init` (0xb3871a), `Shutdown` (0xb38225) and the read (0xb38a56). The read uses:

- the return value of "take samples": how many samples it interleaves, and with it the byte count it reports;
- the samples, which go to the sound system and nowhere else.

It ignores the result of "give a frame". It gets the channel count, the sample rate, the frame length and the playing time
from its own reading of the header (0xb388ad), not from the decoder. **That reader accepts more than the decoder**:
for MPEG-2.5 it finds frames which the decoder then refuses, so such a file plays as nothing at all.

`MmxResampleTables` (0xc94c78, 0xc94db1, 0xc98e00; `verified`) belongs to this decoder: its flag at 0x11032d8 is read only
by 0xc94fa0 and 0xc9519f, and its tables serve the synthesis filter. Once the decoder is replaced nothing needs it.

No simulation, save or gameplay code sees any of this.

## 4. Replaced RVAs

| RVA | Size | Role | Ours |
|---|---|---|---|
| `0xc94c52` | 38 B | constructor | `CMpegBase::CMpegBase` |
| `0xc94c95` | 20 B | destructor | `CMpegBase::~CMpegBase` |
| `0xc94e29` | 181 B | start of a stream | `CMpegBase::Start` |
| `0xc94fc4` | 422 B | frame header | `CMpegBase::ReadHeader` |
| `0xc94ce8` | 52 B | decode a frame | `CMpegBase::DecodeFrame` |

No hooks: `cHitMp3Decoder` is the only caller and calls ours, so the originals are trapped (`"in_effect": "callers"`).

Everything else of the decoder is reached only through these, about 30 KB in 40 functions: `0xc94ca9` to `0xc94fd0` (the object and
the header, without the two `MmxResampleTables` functions in between), `0xc9516a` to `0xc9a881` (Layer III; ends at 0xc9b998) and
`0xf1180` (the MMX synthesis kernel).

## 5. Contract

### Kept

- The three operations with their results: the refusals (-1, -2), the number of samples from each call, `maxFrames`.
- Which streams play: MPEG-1 and MPEG-2 Layer III, mono and stereo, all their bit rates and sample rates, variable bit
  rate included. What the original refuses stays refused, even if the library can do more, so that a file plays, or
  doesn't, as in the original game.
- Timing to the sample: 1152 or 576 per frame, 1105 dropped at the start, silence of full length for a frame that can't be
  decoded. Music and its reported playing time stay in step.
- The state that carries over a rewind.
- Bad input is safe: no read outside the frame, no crash. (Custom music is whatever the player has in the folder.)

### Dropped, with reasons

| Dropped | Reason |
|---|---|
| Bit-exact samples | The original rounds to 16 bits before its synthesis filter and is itself different with and without MMX. No other decoder repeats that, and nobody can hear it. Section 7 bounds the difference. |
| The `printf` messages | The game has no console; nothing reads them. |
| Leftover memory as the sound of Layer II | An accident of the original. Ours gives silence of the same length. |
| MMX detection and the tables of `MmxResampleTables` | Serve only the replaced filter. |
| Leftover samples behind a frame that has fewer than the stream's first one | The same accident: the size is the first frame's for the whole stream. Ours keeps the size and gives silence. |
| Three faults of the original's decoding (section 7) | Ours follows ISO's output there. The sound is as long as before. |
| The noise of a damaged frame | Ours refuses more of them than the original, which plays what it reads. A refused frame is silence of its length. |
| Reserved layers, bit rates and sample rates in a header | The original reads past its tables' rows. The data source refuses them first; so does ours. |
| Decoder state kept across a damaged frame or mid-stream format change | `minimp3` resets its reservoir and overlap state after bad side info or a mid-stream sample-rate/version/layer change; timing is unaffected and only damaged or concatenated files hit this path. |

## 6. Points that were open

1. **Library:** minimp3, https://github.com/lieff/minimp3, commit `43ca0d8b20ff6a03c69de11f355364fc290c0cb7` (2026-12-25), CC0 1.0
   (public domain), one header. Fetched at configure time and checked by its hash, not vendored. It is this commit because the
   releases before 2026-11 read uninitialised memory and past the main data of damaged frames. Compiled without layers I and II
   (`MINIMP3_ONLY_MP3`), which the game never plays.
2. **Bound on the samples:** measured, section 7.
3. **Hosted build:** the replacement is in effect there too, as in lane 261226zn's task.
4. **Input:** `CMpegBase` isn't told how long its input is; it reads the frame that the header at `mInput` announces, and no more.
   `cHitMp3Decoder` passes whole frames only, since the data source reads a frame completely or ends the sound (0xb38b54), which is
   what a file cut off in its last frame comes to.

## 7. Tests

`tests/audio_mpeg_decoder.cpp`, over the ISO conformance streams in minimp3's archive (`vectors/`, which has ISO's output too) and 30
of the game's own sounds, read from the game copy; none of either is in the repository. The streams have every sample rate of MPEG-1 and
MPEG-2, mono, stereo, joint stereo (middle/side, intensity, both), short and mixed blocks, the bit reservoir, variable bit rate,
and frames with and without a checksum.

Exact against the original: which headers are refused, the members, the sizes, every call's number of samples (with 1105 dropped at
the start, a frame given too early, limits, jumps and rewinds), and silence for a frame without its reservoir.

The samples, as the RMS of the difference over a stream, in steps of a 16-bit sample. ISO/IEC 11172-4 asks for less than 0.29
(2^-15/sqrt(12) of full scale) of a decoder with full accuracy, and 4.62 (2^-11/sqrt(12)) of one with limited accuracy.

| Difference | Worst measured | Largest sample | Bound in the test |
|---|---|---|---|
| ours to ISO's output | 0.131 | 1 | 0.29 (full accuracy) |
| ours to the original without MMX | 0.713 | 2 | 4.62 (limited accuracy) |
| ours to the original with MMX | 6.956 | 67 | 8 |
| the original with MMX to ISO's output | 6.957 | 67 | |

**The bound proposed here, limited accuracy, holds against the original's floating-point filter but not against its MMX filter**, which
is what every PC runs. That filter is itself outside of limited accuracy: it is as far from ISO's output as from ours. The bound of 8
is set from the measurement.

In four of the streams the original is far off ISO's output, and ours is not, so the test holds ours only to ISO's:

- **Intensity stereo in MPEG-2** (`l3-test45`, `l3-test46`): 774 and 871 RMS. The original takes 7 as the mark of a band without a
  position, as in MPEG-1 (0xc98bf0); MPEG-2 has other marks.
- **MPEG-2 at 24 kHz** (`M2L3_compl24`): 54 RMS, mostly in 4 frames of 212. The original's table of bands has 330 where ISO's has 332
  (0xea8d0e).
- **Sounds louder than full scale, with MMX** (`l3-si_huff`): 4,684 RMS, mostly in 3 frames of 75. What doesn't fit the filter's
  16-bit input, at twice full scale, becomes its lowest value (0xc954f3), whichever sign it had: a loud crack.

None of the game's 30 sounds has any of them. A player's own music could; it sounds better than in the original.

Where a rewind joins frames whose block types don't fit, the two libraries window the overlap differently, for two frames at most; where
they fit, they agree to 2 steps.

Ours alone: a decoder that starts again, frames one behind the other, Layer II, a damaged frame, a frame shorter than the first, and
18,000 frames with random contents or flipped bits that end at a guard page.
The original reads up to three bytes behind a frame, and drops them (0xc95264: it loads four bytes to take one).

Left: one listen in game or standalone (coordinator).

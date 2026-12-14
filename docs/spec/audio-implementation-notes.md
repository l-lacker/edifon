# Recorded sound: what the implementation showed

Notes from writing `src/core/audio` (ADPCM, Sound and resampler, WAV and AIFF, SMAF waves) against
[smaf-audio.md](smaf-audio.md). Everything marked measured was measured by the tests in `tests/core/audio`, which
print the figures as doctest messages; corrections of the specification itself were made in smaf-audio.md and
smaf-voices.md in the same change.

## Codec

- The decoder of smaf-audio.md 4.1 reproduces every crafted pattern of that section exactly (measured:
  `test_adpcm.cpp`), and Yamaha's `CoolGuitar.mmf` decodes to a correlation of 0.9922 with the WAV it was made
  from, at the WAV's level within 2 % (measured: `test_smafwave.cpp`; the specification's 0.9916 was computed over the
  first second only).
- For every nibble stream the decoder produces without hitting the 16-bit rails, the greedy encoder gives back the same
  nibbles (measured on 20,000 nibbles of magnitude 0..4). Where the decoder clamped, the encoder may choose another
  nibble.
- Round trips at 8 kHz (measured): a logarithmic sweep 100 Hz to 3.5 kHz at half scale 22.2 dB signal to noise,
  white noise at a third of full scale 15.4 dB, a full-scale 100 Hz square settles near the rails within 12 samples
  of every edge and never wraps. Digital silence becomes the idle pattern 15, 0, 15, 0 (the codec cannot stand still).
- Streaming in pieces of any size gives the same bytes and samples as one call (measured), so long waves can be
  coded block by block.

## Timing on the emulators

- A wave started at tick 0 of an audio track or of a Mobile Standard track comes out of the MA-5 emulator 49 to 51
  samples (about 1 ms) late at 48 kHz, and the lag grows by about 8 samples a second (measured: 49 to 65 samples
  over 2 s of an audio-track wave, 49 to 59 over 1.2 s of a stream wave). A whole-wave correlation therefore falls
  off with frequency; comparisons must use short windows with their own lag (0.1 s windows give 0.992 to 0.999).

## Waves in the corpus

- Yamaha's test files `8bit_2scomp.mmf` and `8bit_offbin.mmf` hold the same sound in the two 8-bit codings: the
  decoded samples are identical (measured), which confirms the codings once more.
- Every `Awa` and `Mwa` found by a plain search in all 988 corpus files decodes without a crash (measured with
  `EDIFON_LONG_TESTS=1`: 511 stream and 305 audio-track chunks, 4.8 million frames; the default run samples every
  15th file).

## Fitting a sound to a target

These are choices of the implementation (`fitSound`), not facts about the chips:

- With no rate asked for, the source's rate is kept if the target takes it, capped so that this one wave stays within
  Yamaha's guideline byte budget: MA-3 streams get ADPCM up to 16 kHz and 8-bit PCM up to 8 kHz, MA-5 24/12 kHz mono
  and 12/6 kHz stereo, MA-7 48/24 kHz mono and 24/12 kHz stereo. The MA-3 and MA-5 figures are those of Yamaha's
  StreamPCM assignment table (smaf-audio.md 3.1), which the budget reproduces. The audio track takes the highest of
  4000 and 8000 Hz that is not above the source's rate.
- A rate asked for that the engine plays is used even above the budget, with a warning; one outside the engine's
  range is moved to the nearest end of it.
- Too long: cut with a 10 ms fade at the end. The audio track's limit is the gate time, 16,511 ticks of the track's
  time base (66.044 s at 4 ms). The MA-3 wavetable limit is the 8 KB of RAM, which the voices share, so a real file
  has less room.
- Too short: lengthened with silence to Fs/50 + 1 frames, more than 20 ms.
- The wavetable's lower rate bound of 4000 Hz is assumed; the documents give only the upper bound (48000 Hz).

## Resampler

Kaiser-windowed sinc, 100 dB design, 64 zero crossings of the lower rate each side, 512 phases with linear
interpolation (measured on seven rate pairs from 4 kHz to 48 kHz): passband ripple at most 0.0003 dB up to 0.45 of
the lower rate; tones above the output's Nyquist frequency come out below one 16-bit step (exact silence); images of
upsampling at most -96.5 dB below the tone.

## WAV and AIFF

- WAV: PCM 8 to 32 bits (the container size from blockAlign, so 20-bit in 3 bytes works), IEEE float 32/64,
  WAVE_FORMAT_EXTENSIBLE, mu-law, A-law and Yamaha ADPCM (tag 0x0020) are read. 24 and 32-bit samples are rounded
  to 16 bits (half a step rounds up). Chunks without their pad byte, data sizes of 0 or too large, fmt after data and
  wrong RIFF sizes are read with findings; 400 randomly damaged files and every cut length of a file never crash a
  reader (measured).
- AIFF/AIFC: NONE, twos, sowt, raw, in24, in32, fl32, fl64, ulaw, alaw. The INST sustain loop becomes a Loop with an
  inclusive end (AIFF's end marker is the first frame after the loop). Yamaha's `FunkyGuitar.aif` (WSC-MA2 sample)
  reads as 8000 Hz mono, 33,911 frames.

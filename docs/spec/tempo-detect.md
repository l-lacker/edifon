# Finding the tempo of a tune that knows only milliseconds

Code: src/core/convert/tempo_detect.h/.cpp (tests/core/convert/test_tempo_*.cpp, command `edifon-cli tempo`).
Status of every statement: **measured** where a number is given (the corpus and the synthetic tunes named below, on the
release and the debug build), **designed** for the reasoning, **assumed** where it says so.

## The problem

A SMAF has no tempo: its events sit on a grid of 4, 5, 10 or 20 ms (Target::timebaseMs). Most SMAF files were made from a MIDI
file with a tempo, so the note starts are on fractions of beats, moved by the rounding to the grid by up to half a step. The
detector looks for the beats; applyTempo gives the song bars and beats without moving anything in real time.

## The detector (detectTempo)

1. **Onsets.** Note starts within 1.2 grid steps of each other are one onset (a chord). Each onset carries an accent: the
   velocity, 0.5 more for drums, and the length of the note.
2. **The lattice.** The coarsest regular grid of times that the onsets sit on. The onset train is binned at 1 ms and
   transformed (FFT); the magnitude at a rate, divided by the number of onsets, is how many onsets agree on one phase
   (the coherence, 0 to 1). The lattice is the lowest rate, between 0.3 Hz and the highest rate the grid allows
   (0.45 / grid step, at most 30 Hz), whose peak is at least 0.85 of the highest peak. The rate is refined on the onsets
   themselves (golden section search), which pins it to a small fraction of a grid step over the whole tune, and the phase is
   the mean phase. The file's rounding enters in three places: the upper rate limit (a grid of 20 ms cannot show a
   rate above about 22 Hz), the tolerance with which an onset counts as on the lattice (half a grid step plus 0.6 ms plus 1 %
   of the lattice period), and the choice of the lattice as "coarsest with a high peak", because rounding lowers the peaks
   of fine lattices, not of coarse ones.
3. **The beat** is the lattice period times 1/4, 1/3, 1/2, 2/3, 1, 3/2, 2, 3, 4, 6, 8, 12 or 16, within 40 to 300 beats per
   minute. Each gets a score: a log-normal preference for 112 beats per minute (sigma 0.38 in the logarithm) minus 1 outside 70
   to 180, minus 2 when the lattice is coarser than the beat, minus 0.6 for a beat of three steps. Whether the tune is counted
   in twos or in threes of lattice steps is read from the autocorrelation of the accent pattern on the lattice (lags 4, 8, 16, 20,
   28, 32 against 3, 9, 15, 21, 27): a clear difference costs the other family up to 4. A run of equal notes says nothing, a
   pattern of strong and weak notes says its period. The beat phase is the step among the beat's steps that carries most accent.
4. **Meter and first bar.** The accent on each beat is added up; for bars of 3 and 4 beats the best phase is the one whose beats
   have most above the others. Three beats are chosen only if clearly better than four (0.15 more contrast and at least 0.25);
   the default is 4/4. The first bar is the first beat with the winning phase, so a pickup is the beats before it. Only 3 and 4
   beats are told apart; 6/8 comes out as whichever of 80, 120 or 160 (for a dotted-quarter at 80) the lattice makes likely.
5. **Changes of tempo.** When the whole tune fits its lattice badly (under 93 % of the onsets) the onsets are cut at every 1/24 of
   their number, each side is fitted alone, and the cut is taken if the two together fit at least 0.08 better and at least
   85 %, and the rates differ by 2 % or more; then every onset around the best cut is tried and the middle of the best ones is
   used. A part can be cut again once (up to four parts). The tempo of a later part is the one of the same octave class as its
   best that is closest to the tempo before it, so 120 followed by 90 is not reported as 120 followed by 180.
6. **Confidence** = the significance of the coherence (one minus the chance that onsets at random times agree as well at any of
   the rates looked at, a Rayleigh estimate) x (0.4 + 0.6 x the share of the winning beat among all candidates) x
   min(1, onsets / 24), times 0.9 when the tune was cut.
7. **Few notes, exact fit.** A tune of 8 to 23 onsets that is one piece and whose every onset lies within half a grid step plus
   0.3 ms of the lattice (no residual beyond the rounding of the file) has its confidence raised to 0.45, just over the threshold:
   the first tune a beginner writes (a dozen notes at 120 in two seconds, saved on the 5 ms grid) used to come back at 125 with
   "could not be told". Chance: eight onsets within about 8 ms of a lattice of 125 ms is (8/125)^8, about 1e-10 for a rate, so a
   search of a few thousand rates still gives 1e-6. Under 8 onsets nothing changes (4 to 7 stay below the threshold, under 4
   nothing is found). Measured: tests/core/convert/test_tempo_detect.cpp (a dozen notes at 90, 100, 120 and 140 on the grids 4, 5
   and 10 ms are accepted at the right tempo; seven notes are not; twenty random tunes of twelve notes with gaps of 100 to 700 ms
   are not) and tests/app/test_files_ringtone.cpp (written at 120 on 5 ms, read again at 120 with the tempo told).

## applyTempo

The new tempo map has the guess's tempo at tick 0 and a change where each later part starts; a meter entry (3/4 or 4/4) at the first
bar of every part, so that bars and beats are counted from there (a pickup is the part of bar 1 before the first bar line: the
model starts a new bar at a meter entry). Every tick of the song goes through new = newMap.microsToTicks(oldMap.ticksToMicros(old)): notes (start
and end separately, the length is at least one tick), control points (two that land on one tick keep the later), voice changes,
raw events, clips (start, offset, length), the pattern length and the markers.

**Why real time is kept.** A tick is shorter than the grid step from 40 beats per minute up (3.125 ms against 4 ms; the other
grids are longer), so mapping a time to the nearest tick moves it by at most half a tick, less than half a grid step, and rounding
it back to the grid gives the time it had. tests/core/convert/test_tempo_apply.cpp checks this for 38280 times of notes, ends, control
points, voice changes, raw events, clips and markers at 10 tempos from 40 to 299.9 and the grids 4, 5, 10, 20 ms, and across two tempo changes.

**The fit.** TempoApplied::fit() is the share of note starts within the rounding of the file's grid (half a step, in ticks, at
least 1) of a sixteenth (120 ticks) or an eighth-note triplet (160) from the part's first bar. For the synthetic tune of the test
(126 beats per minute, 4 ms grid) it is 1.0. "Within a tick" would be too tight: at 126 beats per minute the grid moves a start by up
to 2 ticks.

## The measurements

### The test set (a): the MIDI files of the corpus folders

292 files, 70 different by content, rendered with their own tempo map to real time and rounded to 4 ms, notes of at least 8:
66 tunes. "Single tempo": every note start sees one tempo (26 tunes). "Changes": the notes see several (40 tunes; the main tempo is
the one in force at most note starts, a setup measure at another tempo does not count).

| | tunes | found exactly (1 %) | found as half or double | not found |
| --- | --- | --- | --- | --- |
| single tempo | 26 | 20 | 4 | 2 |
| changes tempo | 40 | 28 (exact or half or double) | | 12 (6 different tunes, each in two folders) |

So 24 of 26 single-tempo tunes (92.3 %) are found, exactly or as half or double; **the target of 95 % is not reached** on this set.
The two failures:

- LevelUp.MID (SMAF Phrase Authoring Tool, Sample3): truth 260.00, found 97.65, confidence 0.76. 20 notes on a lattice of 38.4 ms
  (a sixth of the beat at 260, a sixteenth of the beat at 97.65); a jingle too short and too fast to say, and 260 is outside the
  range a musician writes.
- BigBoy.mid (Dave Bristow): truth 120.00, found 83.12, confidence 0.57. 28 onsets that are not quantised (the notes of one run are
  about 100 ms apart, 104, 105, 104, 96, 92, ...), so no lattice fits (coherence 0.54); the winning lattice is a coincidence of a
  search over many rates.

The tunes that change tempo whose main tempo was not found (110 found as 82.3 or 82.5, 110 as 102, 90 as 82.5): ChineseDrum4, 5,
6, 10, JapaneseDrum4 and Zheng (VoiceLibrary samples of ATS-MA3 and ATS-MA5). They have a second tempo and a time signature of 2/4
in the middle; the cut was not made (the whole fit is not bad enough or the split is not clear).

Only a few tunes were reported as having changes of tempo: **the detector found a cut in none of the corpus tunes** (the test
tunes that change tempo are synthetic). That is a limit: the corpus changes are in sections of a few bars with a time signature
change, which the cut rule does not take.

### Confidence

What the importer applies (EDIFON_LONG_TESTS=1, the same 26 single-tempo tunes of at least 8 notes): all 26 have a confidence of
at least 0.4, 24 of them right; of the 6 tunes of fewer than 24 notes, 6 are applied and 5 are right. The same numbers before and
after the rule of step 7 (every one of these tunes was already applied), and the same 28 of 40 for the tunes that change tempo.

Confidence of the right answers: lowest 0.43 (12 notes), then 0.50 (16 notes), 0.66, 0.71, 0.73, 0.75 ... up to 0.91; the wrong
single-tempo answers have 0.76 (LevelUp) and 0.57 (BigBoy). Confidence therefore does not separate right from wrong here, and
kTempoConfidenceThreshold is 0.4, just under the lowest right answer: the importer keeps 125 beats per minute only when there is
too little to go on (a tune of fewer than about 10 notes, or an incoherent one). **The threshold should be revisited when
there are more SMAF files than this corpus.**

### Test set (b): synthetic tunes (tests/core/convert/test_tempo_detect.cpp)

Melodies from a fixed pseudo-random generator with accents on the downbeat, rendered at a tempo and rounded to 4 ms:

- straight 4/4 at 80, 96, 100, 120, 128, 140, 150 beats per minute, three tunes each: tempo within 0.5 %, 4/4, one segment, confidence
  above the threshold, first beat at the start of the tune: all found.
- swing (second eighth at two thirds of the beat) at 90, 110, 130 and eighth-note triplets at 80, 100, 120: found exactly.
- a pickup (three notes in the 1.5 beats before the first bar) at 110: tempo exact, first bar within 8 ms of beat 1.5.
- 3/4 at 120: found, meter 3; 6/8 (eighths of 250 ms): 80, 120 or 160 accepted.
- four notes only: low confidence (below the threshold), tempo within half or double; three notes: nothing found.
- very dense (nearly every sixteenth) at 150, and 40 and 300 beats per minute: within half or double.
- the grids 5, 10, 20 ms at 100 and 120: within half or double and within 1 %.
- 100 then 140 beats per minute at beat 32: two segments, tempos within 1 %, the change within 0.7 s of the true place (found
  at 19.126 s for a change at 19.2 s).

### Speed

Release build: under 0.1 s for a tune of 1800 notes (assumed from the timing of the test run, not measured separately); the debug
build runs the test set of this file in about 5 s.

## Open points

- The detector knows only 3 and 4 beats to the bar; 6/8, 5/4, 7/8 come out as a tempo in the 3/4 or 4/4 family.
- A gradual change (ritardando) is reported as one tempo with less fit, or as one cut; there is no tempo curve.
- Tunes of fewer than 24 onsets can come out with a confident wrong octave or ratio (LevelUp).
- Not quantised music (played in by hand) has no lattice. Its tempo is found only if the beat is regular enough to give a
  coherent peak; BigBoy shows the opposite.

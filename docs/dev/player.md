# The player

How the workstation sounds: src/app/player.h and .cpp, with the parts that need no sound in player_compile and
player_clock (tested in tests/app/test_player.cpp). The engine hosts it drives are described in engines.md and in
docs/spec/engine-dll-api.md section 12.

## Threads and hosts

Every public method of Player belongs to the main thread and returns at once. The slow things happen on two worker
threads (platform::Thread, each with a queue of jobs):

- The play worker owns the sound device (audio::Output) and up to four play hosts: two of the MA-5 engine and two of
  the MA-7 engine. Two of each, so that an edit can be loaded into one while the other goes on sounding.
- MIDI tunes, and ringtones whose engine is missing, play the same way on two clients of the SoundFont engine, which
  runs on a thread of the program instead of in a host (soundfont-player.md).
- The live worker owns one more MA-5 host, in live MIDI mode, for keys (piano roll, events list, a MIDI keyboard).

The device's callback mixes the playing host and the live host (with saturation) without locks: each is an atomic
pointer to an engine::Client. A worker that wants to stop or reuse a client first sets the pointer to null and
waits until the callback is not inside a read (a flag the callback sets around its reads).

Nothing starts until it is needed: the first play, key or preview starts the workers, the device and the host it
needs; the second host of a chip starts in the background after the first play. Player::shutdown, called once after
the window is gone (shellShutdown in main.cpp), runs the jobs still queued (long ones give up), closes the device and
ends the hosts.

The worker reports to the main thread through a queue of events (started, failed, a problem to show). Each start,
stop, pause and preview begins a new generation, and events of an older one are ignored. Each job carries a serial:
a play job with a newer one queued behind it is skipped, so pressing Play, Stop and Play quickly does not start three
times.

## What is played

The tune is compiled to SMAF with core::exportSmaf when the build has the SMAF exporter (player_smaf.cpp finds its
header with __has_include; after the header first appears an existing build tree must compile player_smaf.cpp again,
as ninja does not know the dependency). Then it sounds with its own voices, sample channels and speech, as the saved
file will. Channels that are muted, or not soloed while another is, lose their parts first, since the SMAF writer
saves every channel. When the exporter reports an error, or the engine refuses its file, the tune plays as a
Standard MIDI File (core::exportSmf) with the chip's preset voices, and the status line says so. A build without the
exporter plays MIDI and says nothing.

compileForPlayback (player_compile.cpp) turns the document into a standard MIDI file with core::exportSmf:

- Pattern mode: the pattern being edited, as one clip, repeated without end.
- Song mode: from the start marker to the stop marker, once, as a phone plays the file; with the Loop switch on the
  toolbar (View::loop) again and again.
- A marked loop (Markers::loopStart, loopEnd, kept in a project and never written into a ringtone) is what plays while
  the Loop switch is on, in the song and in the pattern it lies in (playRange). A start before it plays into it, one
  after it goes to its beginning.
- The host that seeks gets a SMAF file whose start and stop points are the range: what lies before the range still
  sets the channels up, and its position 0 is the start point (measured on the MA-5 in the player's tests, which is
  why offsetMs is not 0 there). A start outside the range is a file of its own, played once; then the loop is started
  (PlaybackProgram::restarts, loopTick).
- setListening (the box of the TIME display): the engine's own tempo, 70..130 %, and key, -12..12, set on a host after
  every load, as the previews do. The position stays in the tune's own time.
- Mute and solo: a muted channel is left out; when any channel is soloed, only soloed channels play (a muted and
  soloed channel stays silent).
- The engine follows the target: the MA-7 engine for an MA-7 target, the MA-5 engine for everything else.

Starting inside the tune: the MA-5 loads the whole file and starts at a position in milliseconds. The MA-7's MIDI
player cannot seek (engine-dll-api.md 4.6), so for the MA-7 the file is cut at the start tick (songStartingAt: the
clips are cut and moved, the tempo and meter in force there are put at 0). A cut file that should repeat plays once
and the whole is started again at its end.

## Where the listener is

Every block in the host's ring carries the host's flush count (protocol version 2), and every reply to Start, Stop,
Seek, StartLive, Unload and Reinit carries the count after the command. The main thread trusts a status only when
its flush count is the one the worker reported for the current start, so blocks rendered before a seek can never
move the position.

PositionClock (player_clock.cpp) turns the status of the block the device is taking into a position: the position
the engine gives for the end of that block, less the block (10 ms) and the device's latency. Between reports it
moves on with the clock, at most as far as the last report moved (a device takes several blocks at a time). It never
goes back, except when the sequence starts again (a loop) or the player starts anew. After a start it stays at the
start point until the sound gets there. The milliseconds become ticks through the time map of what is playing.

Stop: pressed while playing, the position goes back to where play was last started (or last moved by a seek); pressed
again while stopped, it goes back to the start. This is the common behaviour of sequencers. Pause keeps the position.
During a preview Stop only ends the preview. Opening a file or starting a new tune goes back to the start.

## Edits while playing

The player compiles again when the document's revision has changed and the song has been still for 250 ms, or at
once when a gesture (a drag) ends; never during a gesture (RecompileGate). Then the play worker:

1. compiles the edited song and loads it into the other host of the same chip;
2. lets that host render as fast as it can from 2 seconds before a target 300 ms ahead of what is heard now, so that
   notes begun shortly before the target sound (a seek alone would drop them, engine-dll-api.md 5.4);
3. waits until the old host reaches the target, catches up if it went past, and switches the device's pointer.

When that cannot be done (the end of the tune or the turn of a loop is less than 300 ms away, or a host fails), the
edited song starts where the sound is now, as a seek.

## The metronome

setMetronome (the switch beside Loop, kept in the settings) puts a click on every beat while the tune plays: a sine
burst of 25 ms, higher and louder on the first beat of a bar, the meter map deciding what a beat is. The play worker
gives each host the beats of the file it loads (beatsOf) before the host is switched in. The callback asks
Client::read for marks (the frame where each block's sound begins, the sequence position there and how far it moves
a frame: a block runs from where the one before it ended, as the engine's positions move on a 4 ms grid) and starts
a click on the exact frame of each beat, loops included. Clicks are made only in the mixer: never in a preview, a
render or an export.

## Recording

playCountIn(bars) starts with bars of count-in: the play worker sets up the clicks of the meter in force at the start
and hands the new host to the callback as pending; the callback clicks the count-in and switches to the host on the
frame it ends (measured: the tune moved 2.1 s after the press for one bar at 120, of which 2.0 s is the bar). Live
input uses it when Record is pressed while stopped.

positionNow() is the position being heard at this moment, between frames, with the device's latency taken off;
positionAt(micros) the same for a moment on the monotonic clock (MidiEvent::timeMicros), which may lie a little
before the last report (then the answer may lie before the start point, never below 0; just after a loop's turn it is
not moved back to the end of the loop). liveControl and liveBend send a controller or the pitch bend to the live host. Measured on
the live MA-5 (tests/engine/test_engine_live.cpp): a full bend up moves A4 from 439.5 to 492.7 Hz (493.9 expected for
the default range of two semitones), modulation 127 makes the period wander by 3 of 109 frames, channel volume 16
lowers the peak from 3605 to 122.

## Keys

noteOn sends, through the live host, the channel's voice (bank select and program for a preset; a voice of the song
as an MA-3 voice message into user bank 7C/09 at the channel's program; anything else as program 0, said once in the
log), its volume and pan, then the note. The voice, volume and pan are sent only when they changed. The MIDI keyboard (Settings, MIDI input) belongs to live input (src/app/live_input.cpp), which plays and records it through these calls. allNotesOff sends all notes off and all sound off on every channel.

The live host is an MA-5 even for an MA-7 target: live MIDI on the MA-7 is not verified yet (engine-dll-api.md 4.6).

## Preview

previewFile reads the file on the play worker, tries the MA-5 engine, then the MA-7 engine for what the MA-5 refuses,
and plays it once through a play host. Any play action, and stopPreview, ends it.

## Phrases

A SMAF Phrase (.spf) plays through the MA-5's phrase interface (Phrase_Initialize, _SetData, _Play ..., spec 13.5),
which the engine host drives like a ringtone: the same blocks, the same position and end. Converter 2 is refused by
every build, and the MA-7's phrase calls are not driven, so phrases always play on the MA-5 engine (level 1 and level
2 alike). A file preview of a .spf, a phrase document (the workstation compiles it with core::exportPhrase, silenced
channels left out) and edifon-cli render all go that way. The phrase interface has no speed or key control: on a
phrase those controls of a preview do nothing.

## Previews with a player's controls

previewFile (the Browser) and previewSong (the tune tools' "Hear it") play through a play host with the controls of
a player, for a strip of buttons (previewState, takePreviewEnded and the setters in player.h):

- Position and length are in the file's own time: the engine reports the sequence's position, and its length of one
  pass does not change with the speed (measured on GuitarMan: 32000 ms at 100 % and at 130 %, but the end comes after
  2461 blocks instead of 3200). At 130 % the position passes 1.3 times faster.
- Pause stops the mixer reading the host; the host keeps what it rendered, so resume goes on at the same sample.
- Volume (0..127, the engine starts at 127), key (-12..12 semitones) and speed (70..130 %) go to the engine's own
  controls (spec 3.2), clamped there; they are heard after the blocks already rendered, about 60 ms. They stay from one
  file to the next, as on a player; previewSong uses the plain settings.
- Loop on plays endless passes, without a gap at the turn. Changed while a file plays, the file is loaded again (the
  engine keeps the pass count of its first start after a load, spec 5.6) and starts where the sound was (a short jump,
  as a seek); where it cannot seek, the change counts from the next file.
- A seek, and a pause and resume, never stop the preview on their own; a seek the engine refuses ends it.
- takePreviewEnded is true once after a preview came to its end by itself, never after a stop: the strip starts the
  next file then.
- The lamp and motor of the block heard are in previewState, and on the toolbar as for the tune.

What a listener hears on a seek (spec 5.4 and 5.5, measured): the engine stops, starts its sequence anew at the
point, and the ring is flushed, so the new place is heard after about one block and the device buffer (31 ms plus the
buffer, measured on the MA-5). The setup before the point (tempo, voices, volume, pan) is in force, but a note that
began before the point is not sounded: a chord or a long note held across it is silent until the next note of its
channel, and the first second or two can sound thinner than playing through. Drums and short notes sound at once.
The MA-7 engine cannot seek in a MIDI file at all; such a file plays from the start only (canSeek false).

## Recorded sounds

previewSound plays a Sound of any rate, mono or stereo, once: the play worker converts it to the mixer's rate, 48 kHz
(core::audio::resample; miniaudio converts to the device's own rate after the mixer), and hands it to the callback, which mixes it beside the live host. soundPreviewFrames says
how much has been heard, in frames of the sound, the device's latency taken off; soundPreviewPlaying turns false when
all of it has left the device or another play action ended it.

## Speech

previewScript speaks one script of the song through the engine of the target. speechFile (player_speech.cpp) builds
the smallest file that carries it: CNTI (contents type 0x35 for the MA-5, 0x39 for the MA-7), OPDA with the play range
the loaders require, one score track (format 2 or 3, 4 ms) whose sequence sets the speech channel's volume, expression
and pan and starts the script with a channel pressure event, and Mthv with the channel, the voice block and the
script. A romaji (HV#G) script is spoken as its kana, since the engines take only HV#J. Both engines speak it. canSpeak
says why a tune cannot (a chip without the voice, a missing engine).

## The size of the file

Half a second after the document last changed (never during a drag) a worker of its own exports the song as it
would be saved and publishes the size. The toolbar shows it, dimmed while a newer answer is being made, red over the
target's limit (named in the hint), and a dash while no size is known: always without the SMAF exporter.

## Meters

The level meter shows what goes to the device: the tune, keys played by hand, recorded sounds and the metronome's
clicks together, measured by the callback on the mixed output (the peak since the main thread last looked, and the
samples at the rails for the clip lamps).

It jumps up at once, falls back by 20 dB a second and holds the clip lamp for a second. The lamp and motor lights are those of the block being heard. VOICES is the number of
notes sounding at the position by the song's own count (core::polyphonyAt), over the most the target plays at once
(core::limitsOf).

## When something is wrong

- No engines folder: Play, keys and previews look for the host program and the chip's files on the main thread
  first, so nothing starts and nothing looks as if it played. The first press shows a box saying where the DLLs belong (engines\ma5 and engines\ma7 beside
  edifon.exe, the four file names, tools\fetch-engines.cmd) with the folders searched in its details, and the status bar says it
  in one sentence. Each kind of problem gets a box once per run.
- No sound device: a box says so; playing stops.
- A host that dies while playing is started again and goes on from where the sound was (after three restarts in one
  start the player stops and says so). A dead live host starts again with the next key.
- A file the engine refuses: a box with the engine and its code in the details.
- Hidden runs (--hidden) send the sound to the null device; tests use setDeviceOverride("null:0").

The worker threads write what is worth knowing but not worth a box to the debugger's output and to standard error,
lines starting with "player:".

## Measured delays

Measured by tests/app/test_player.cpp ("player: the demo song through engine hosts on the null device") on the null
sound device, which takes blocks in real time. The times are to the moment the device's callback takes the first
loud frame. A real device adds its latency on top (audio::Output::latencyMs, about the buffer length, 40 ms by
default); that was not measured, because tests make no sound. MinGW i686 release build, several runs, on a machine
busy with other builds; the MSVC debug build gives about the same numbers.

| What | Time |
|---|---|
| A key, with the live host running | 16 to 59 ms |
| The first key (the live host and the device start) | 100 to 730 ms (once 12 s on the debug build while the machine was loaded) |
| Play, with the hosts running | 15 to 150 ms |
| Play, the first time (the host starts) | 90 to 280 ms |
| An edit to the changed sound | 250 ms still time, then 290 to 335 ms to switch |
| The gap at the switch | none: the longest near-silence around an edit was 35 to 61 frames, against 49 in plain playback |
| An edit on an MA-7 target | 290 to 330 ms to switch, longest near-silence 8 frames |

## What is not yet right

- Speech on an MA-7 target uses the MA-7 engine and a format 3 file; only one corpus file of that kind exists, so
  the voice block and channel rules are taken from the MA-5 files.
- The SMAF path was tried on a trial merge of the exporter branch (the player's tests pass with it); it is not in
  main yet.

- MA-7 targets: keys sound with MA-5 voices. Starting in the middle and seeking use a cut file, so a note that began
  before the cut does not sound, and a repeating cut is restarted at its end with a short gap.
- MA-5 starts and seeks in the middle drop notes that began before that point (the engine's seek; edits avoid it with
  the render-ahead).
- An edit less than 300 ms before the end of the tune or the turn of a loop falls back to a seek: a gap (75 ms was
  measured once) and held notes cut.
- An edit takes about 0.55 s to be heard: the 250 ms still time and the 300 ms margin of the switch could be smaller.
- A voice of the song reaches the live host only as an MA-3 FM voice; other kinds of voice play as program 0.
- Each start and edit copies the song on the main thread (the document's song and songAsPlayed). That is quick for a
  ringtone but was not measured for very large songs.
- VOICES counts notes, not the voices the chip actually uses; while keys and the tune both sound, the meters show the
  tune.

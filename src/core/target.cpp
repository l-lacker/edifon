#include "core/target.h"

namespace edifon::core {

const int kTimebases[kTimebaseCount] = {1, 2, 4, 5, 10, 20};

namespace {

unsigned timebaseBits(std::initializer_list<int> list) {
    unsigned mask = 0;
    for (int ms : list)
        for (int i = 0; i < kTimebaseCount; i++)
            if (kTimebases[i] == ms) mask |= 1u << i;
    return mask;
}

const StreamFormatMask kAdpcmAndPcm8 = (1u << (unsigned)StreamFormat::Adpcm4Mono) | (1u << (unsigned)StreamFormat::Pcm8Mono);
const StreamFormatMask kStereoToo = kAdpcmAndPcm8 | (1u << (unsigned)StreamFormat::Adpcm4Stereo) | (1u << (unsigned)StreamFormat::Pcm8Stereo);
const StreamFormatMask kAllFormats = kStereoToo | (1u << (unsigned)StreamFormat::Pcm16Mono) | (1u << (unsigned)StreamFormat::Pcm16Stereo);

// A chip's own numbers; what a mode changes is applied afterwards.
void fillMa1(TargetLimits* l) {
    l->midiChannels = 4;                  // Gl121 p.3: the converter takes four channels of the SMF
    l->totalVoices = 4;                   // Gl121 p.3: four tones at once, monophonic
    l->hvVoices = 0;                      // HV is a function of the MA-5 (INT_140 p.4); no older document mentions it
    l->alVoices = 0;
    l->alDefinedMax = 0;
    l->melodyKeyMin = 37;                 // Um121 p.10, p.13: C#2 to C8 over all tones, A4 = 69
    l->melodyKeyMax = 108;
    l->timebaseMask = timebaseBits({4});  // Gl121 p.4: the format allows 1, 2, 4, 5 ms, the tool writes 4
    l->tempoMin = 9;                      // Um121 p.19: the 80 values of the table run from 9 to 437
    l->tempoMax = 437;
    l->velocityCurve = VelocityCurve::None;  // Gl121 p.5
    l->channelVolumeDefault = 127;        // Gl121 p.5: 127 is inserted at time 0 when the SMF has none
    l->effectUnits = 0;
}

void fillMa2(TargetLimits* l) {
    l->midiChannels = 16;                 // Gl100_e p.4
    l->fmVoices = 16;                     // Gl100_e p.4: 16 notes of 2 operators
    l->streamVoices = 1;                  // um132_e p.64: ADPCM notes of different voices must not overlap
    l->hvVoices = 0;                      // as for the MA-1
    l->alVoices = 0;
    l->alDefinedMax = 0;
    l->fourOpVoicesMax = 8;               // um132_e p.56
    l->operatorsMax = 32;                 // um132_e p.56
    l->voiceTypes = kVoiceFm2Op | kVoiceFm4Op | kVoiceAdpcm;
    l->streamWaves = 32;                  // um132_e p.66
    l->streamRateMin = 4000;              // um132_e p.65: 4 kHz or 8 kHz, not both in one file
    l->streamFormats = streamFormatBit(StreamFormat::Adpcm4Mono);
    l->melodyKeyMin = 13;                 // Gl100_e p.8 (the P and N editions: 21)
    l->melodyKeyMax = 108;
    l->drumKeyMin = 13;
    l->drumKeyMax = 91;
    l->streamKeyLowMax = 12;              // Gl100_e p.8: ADPCM notes 0 to 12 and 92 to 127
    l->streamKeyHighMin = 92;
    l->streamKeyHighMax = 127;
    l->timebaseMask = timebaseBits({4, 5, 10, 20});  // Gl100_e p.11
    l->gateMaxTicks = 16511;              // Gl100_e p.11 (the ADPCM edit dialog says 16510)
    l->velocityCurve = VelocityCurve::Table32;  // Gl100_e p.8
    l->channelVolumeDefault = 99;         // Gl100_e p.6
    l->panDefault = 64;                   // Gl100_e p.7
    l->adpcmGapTicks = 1;                 // Gl100_e p.12
    l->adpcmNoteOffToOnTicks = 2;         // Gl100_e p.12
    l->ledControl = LampControl::ChipChannel;        // Gl100_e p.14
    l->vibrationControl = LampControl::ChipChannel;
    l->effectUnits = 0;
}

void fillMa3(TargetLimits* l) {
    l->midiChannels = 16;                 // GL-L p.6
    l->mldTracks = 4;                     // GL-L p.6
    l->mldChannelsPerTrack = 4;
    l->pcmVoices = 8;                     // GL3 p.6; UM5 p.7
    l->streamVoices = 2;                  // UM5 p.7
    l->hvVoices = 0;
    l->alVoices = 0;
    l->alDefinedMax = 0;
    l->voicesPerSongMax = 128;            // UM5 p.47
    l->pcmWavesInLibrary = 128;           // UM5 p.91
    l->voiceMemoryBytes = 8176;           // UM5 p.21
    l->fmBasicWaveformBytes = 2048;
    l->streamWaves = 32;                  // UM5 p.50
    l->streamBandwidth = 8000;            // GL3 p.27
    l->streamRateMin = 4000;              // UM5 p.51
    l->streamFormats = kAdpcmAndPcm8;     // UM5 p.51; the MLD edition refuses 8-bit streams (UM-L p.78)
    l->hvScriptsPerSong = 0;
    l->melodyKeyMin = 0;                  // GL3 p.8 (the MLD edition: 21, GL-L p.9)
    l->melodyKeyMax = 114;
    l->drumKeyMin = 13;                   // UM-L p.49
    l->drumKeyMax = 91;
    l->streamKeyLowMax = 12;              // GL3 p.8
    l->streamKeyHighMin = 92;
    l->streamKeyHighMax = 110;
    l->timebaseMask = timebaseBits({4, 5, 10, 20});  // GL3 p.6
    l->tempoMin = 10;                     // GL3 p.6 (the MLD edition: 20 to 255)
    l->tempoMax = 1000;
    l->tempoDefault = 120;
    l->totalLengthMinMs = 20;             // GL3 p.31
    l->fileSizeMax = 256000;              // GL3 p.31
    l->densityAverageMax = 500;           // GL-L p.25
    l->densityPeakMax = 1000;
    l->velocityCurve = VelocityCurve::Log20;  // GL5 p.6; VOLBAL p.7
    l->streamVelocityCurve = VelocityCurve::Log20;
    l->channelVolumeDefault = 100;        // GL-L p.13
    l->expressionDefault = 127;           // GL-L p.14
    l->panDefault = 64;
    l->masterVolumeDefault = 100;         // GL-L p.19
    l->wtStreamBoostDb = 12;              // VOLBAL p.4
    l->boostInHardware = 0;
    l->controlToNoteGapMs = 22;           // GL3 p.28
    l->damperLeadMs = 10;                 // GL-L p.14
    l->monoSimultaneityUs = 1500;         // GL-L p.16
    l->ledControl = LampControl::PerChannel;        // GL-N p.23
    l->vibrationControl = LampControl::PerChannel;
    l->ledColors = 1;
    l->effectUnits = 0;
}

void fillMa5(TargetLimits* l) {
    l->midiChannels = 16;                 // GL5 p.8
    l->mldTracks = 4;                     // L-GL p.6
    l->mldChannelsPerTrack = 4;
    l->streamVoices = 2;                  // UM5 p.7
    l->alDefinedMax = 16;                 // GL5 p.11
    l->voicesPerSongMax = 128;            // UM5 p.47
    l->pcmWavesInLibrary = 128;           // UM5 p.91
    l->voiceMemoryBytes = 8192;           // UM5 p.21
    l->fmBasicWaveformBytes = 2048;
    l->streamWaves = 32;                  // UM5 p.50
    l->streamBandwidth = 12000;           // GL5 p.29
    l->streamRateMin = 4000;              // UM5 p.51
    l->streamFormats = kStereoToo;        // UM5 p.51
    l->hvScriptsPerSong = 64;             // UM5 p.54
    l->hvExtendVoices = 16;               // UM5 p.53
    l->hvClauseBytes = 100;               // UM5 p.92
    l->karaokeSections = 16;              // UM5 p.31
    l->karaokeOptionBytes = 65533;        // UM5 p.92
    l->melodyKeyMin = 0;                  // GL5 p.10 (the MLD edition: 21)
    l->melodyKeyMax = 114;
    l->drumKeyMin = 13;                   // UM5 p.94
    l->drumKeyMax = 91;
    l->streamKeyLowMax = 12;              // GL5 p.10
    l->streamKeyHighMin = 92;
    l->streamKeyHighMax = 110;
    l->hvKeyMax = 63;                     // GL5 p.10
    l->timebaseMask = timebaseBits({4, 5, 10, 20});  // GL5 p.8
    l->tempoMin = 10;                     // GL5 p.8
    l->tempoMax = 1000;
    l->tempoDefault = 120;
    l->totalLengthMinMs = 20;             // UM5 p.89
    l->totalLengthMaxMs = 2000000;
    l->fileSizeMax = 256000;              // UM5 p.89
    l->densityAverageMax = 500;           // GL5 p.32
    l->densityPeakMax = 1000;
    l->densityWindowMinMs = 100;          // UM5 p.63: 0.1, 0.2, 0.5, 1.0, 1.5 or 2.0 s
    l->densityWindowMaxMs = 2000;
    l->velocityCurve = VelocityCurve::Log40;  // GL5 p.6
    l->streamVelocityCurve = VelocityCurve::Log40;  // VOLBAL p.7
    l->channelVolumeDefault = 100;        // GL5 p.14
    l->expressionDefault = 127;           // GL5 p.15
    l->panDefault = 64;
    l->masterVolumeDefault = 100;         // GL5 p.26
    l->wtStreamBoostDb = 12;              // VOLBAL p.4
    l->boostInHardware = 1;
    l->controlToNoteGapMs = 22;           // GL5 p.32
    l->hvNoteSpacingMs = 100;             // GL5 p.30
    l->userEventSpacingMs = 100;          // GL5 p.27
    l->ledControl = LampControl::PerChannel;        // GL5 p.23
    l->vibrationControl = LampControl::PerChannel;
    l->ledColors = 1;
    l->effectUnits = 0;
}

void fillMa7(TargetLimits* l) {
    l->midiChannels = 16;                 // GL7 p.10
    l->audioTracks = 16;
    l->fmVoices = 32;                     // UM7 p.8
    l->pcmVoices = 32;
    l->streamVoices = 2;
    l->hvVoices = 1;
    l->alVoices = 0;                      // UM7 p.8: filters are in every voice, no AL voices
    l->alDefinedMax = 0;
    l->voiceTypes = kVoiceFm2Op | kVoiceFm4Op | kVoicePcm | kVoiceHv;
    l->voicesPerSongMax = 128;            // UM7 p.46: the tool lists up to 128 voices
    l->pcmWavesInLibrary = 128;           // UM7 p.32: wave IDs 0 to 127
    l->voiceMemoryBytes = 16382;          // UM7 p.22
    l->fmBasicWaveformBytes = 2048;
    l->streamWaves = 32;                  // UM7 p.49
    l->streamBandwidth = 24000;           // UM7 p.50; GL7 p.50
    l->streamRateMin = 4000;
    l->streamFormats = kAllFormats;
    l->hvScriptsPerSong = 64;             // UM7 p.52
    l->hvClauseBytes = 100;               // GL7 p.49
    l->karaokeSections = 16;              // GL7 p.39
    l->karaokeOptionBytes = 65533;        // UM7 p.54
    l->melodyKeyMin = 0;                  // GL7 p.22
    l->melodyKeyMax = 114;
    l->drumKeyMin = 13;
    l->drumKeyMax = 91;
    l->streamKeyLowMax = 12;
    l->streamKeyHighMin = 92;
    l->streamKeyHighMax = 110;
    l->hvKeyMax = 63;
    l->timebaseMask = timebaseBits({4});  // UM7 p.9
    l->tempoMin = 10;                     // UM7 p.9 (GL7 p.10 says 4)
    l->tempoMax = 1000;
    l->tempoDefault = 120;
    l->totalLengthMinMs = 20;             // GL7 p.52
    l->totalLengthMaxMs = 2000000;
    l->densityAverageMax = 500;           // UM7 p.23
    l->densityPeakMax = 1000;
    l->densityWindowMinMs = 100;          // UM7 p.79: the same six choices
    l->densityWindowMaxMs = 2000;
    l->velocityCurve = VelocityCurve::Log40;  // GL7 p.22
    l->channelVolumeDefault = 100;        // GL7 p.26
    l->expressionDefault = 127;           // GL7 p.27
    l->panDefault = 64;
    l->masterVolumeDefault = 100;         // GL7 p.40
    // controlToNoteGapMs: GL7 p.51 forbids a volume event on the time of a note but gives no number
    l->hvNoteSpacingMs = 100;             // GL7 p.49
    l->sfxChangeGuardMs = 50;             // GL7 p.46
    l->sfxEventSpacingMs = 20;
    l->ledControl = LampControl::PerTrack;          // UM7 p.53
    l->vibrationControl = LampControl::PerTrack;
    l->ledColors = 3;
    l->effectUnits = 2;                   // GL7 p.42
    l->sendDryDefault = 127;              // GL7 p.29
    l->sendReverbDefault = 40;
    l->sendChorusDefault = 0;
    l->threeDSources = 4;                 // UM7 p.7
    l->threeDPatterns = 64;                // UM7 p.36
    l->threeDPointsPerPattern = 256;      // UM7 p.68
    l->threeDSpacingMs = 20;              // GL7 p.47
}

// MA-3 and MA-5 modes: 0 = FM16, 1 = FM32, 2 = ALL64 (MA-5 only).
void applyMa3Mode(TargetLimits* l) {
    if (l->mode == 0) {
        l->fmVoices = 16; l->fourOpVoicesMax = 16; l->totalVoices = 26;
        l->voiceTypes = kVoiceFm2Op | kVoiceFm4Op | kVoicePcm;
    } else {
        l->fmVoices = 32; l->fourOpVoicesMax = 0; l->totalVoices = 42;
        l->voiceTypes = kVoiceFm2Op | kVoicePcm;
    }
}

void applyMa5Mode(TargetLimits* l) {
    l->hvVoices = 1;
    l->alVoices = 1;
    if (l->mode == 0) {
        l->fmVoices = 16; l->pcmVoices = 16; l->totalVoices = 35; l->fourOpVoicesMax = 16;
        l->fmVoicesWithAl = 15; l->pcmVoicesWithAl = 15;
        l->voiceTypes = kVoiceFm2Op | kVoiceFm4Op | kVoicePcm | kVoiceAl | kVoiceHv;
    } else if (l->mode == 1) {
        l->fmVoices = 32; l->pcmVoices = 16; l->totalVoices = 51; l->fourOpVoicesMax = 0;
        l->fmVoicesWithAl = 31; l->pcmVoicesWithAl = 15;
        l->voiceTypes = kVoiceFm2Op | kVoicePcm | kVoiceAl | kVoiceHv;
    } else {
        // 64 voice mode: no stream, no AL, no HV (GL5 p.6, UM5 p.7)
        l->fmVoices = 32; l->pcmVoices = 32; l->totalVoices = 64; l->fourOpVoicesMax = 0;
        l->streamVoices = 0; l->hvVoices = 0; l->alVoices = 0; l->alDefinedMax = 0;
        l->fmVoicesWithAl = 32; l->pcmVoicesWithAl = 32;
        l->streamWaves = 0; l->streamBandwidth = 0; l->streamFormats = 0;
        l->hvScriptsPerSong = 0; l->hvExtendVoices = 0;
        l->voiceTypes = kVoiceFm2Op | kVoicePcm;
    }
}

}  // namespace

int modeCount(Chip chip) {
    switch (chip) {
        case Chip::MA3: return 2;
        case Chip::MA5: return 3;
        default: return 1;
    }
}

const char* modeName(Chip chip, int mode) {
    if (chip != Chip::MA3 && chip != Chip::MA5) return "";
    if (mode == 1) return "FM32";
    if (mode == 2 && chip == Chip::MA5) return "ALL64";
    return "FM16";
}

const char* modeDescription(Chip chip, int mode) {
    if (chip == Chip::MA3) {
        return mode == 1 ? "FM32: 32 FM notes of 2 operators and 8 sampled notes."
                         : "FM16: 16 FM notes of 2 or 4 operators and 8 sampled notes.";
    }
    if (chip == Chip::MA5) {
        if (mode == 1) return "FM32: 32 FM notes of 2 operators, 16 sampled notes, 2 streams, speech.";
        if (mode == 2) return "ALL64: 32 FM and 32 sampled notes; no streams, no filter voices, no speech.";
        return "FM16: 16 FM notes of 2 or 4 operators, 16 sampled notes, 2 streams, speech.";
    }
    return "";
}

const char* chipDescription(Chip chip) {
    switch (chip) {
        case Chip::Midi: return "MIDI: a tune for any player or synthesizer, without a chip's limits. Saved as a MIDI file.";
        case Chip::MA1: return "MA-1: four single notes at once, one voice and one volume per part. The oldest chip.";
        case Chip::MA2: return "MA-2: FM voices, 16 notes at once, and one channel of short recorded sounds (ADPCM).";
        case Chip::MA3: return "MA-3: FM and sampled voices, up to 40 notes at once, and two sound streams.";
        case Chip::MA5: return "MA-5: like MA-3 with 16 sampled notes, a filter voice, speech voices and a 64 note mode.";
        case Chip::MA7: return "MA-7: 32 FM and 32 sampled notes, two audio streams, speech, reverb, chorus and 3D sound.";
    }
    return "";
}

TargetLimits limitsOf(const Target& target) {
    TargetLimits l;
    l.chip = target.chip;
    l.mode = target.fmMode < modeCount(target.chip) ? target.fmMode : 0;
    if (target.chip != Chip::MA7) {
        // Audio tracks, 3D sound and effects exist in the MA-7 files only: no guideline or tool of an older chip
        // offers them.
        l.audioTracks = 0;
        l.threeDSources = l.threeDPatterns = l.threeDPointsPerPattern = l.threeDSpacingMs = 0;
    }
    switch (target.chip) {
        case Chip::Midi:
            l.midiChannels = channelCount(target);
            l.melodyKeyMin = l.drumKeyMin = 0;
            l.melodyKeyMax = l.drumKeyMax = 127;
            l.streamVoices = l.hvVoices = l.alVoices = l.alDefinedMax = 0;
            l.velocityCurve = VelocityCurve::Log40;
            l.channelVolumeDefault = 100;
            l.expressionDefault = 127;
            l.panDefault = 64;
            l.masterVolumeDefault = 127;
            break;
        case Chip::MA1: fillMa1(&l); break;
        case Chip::MA2: fillMa2(&l); break;
        case Chip::MA3: fillMa3(&l); applyMa3Mode(&l); break;
        case Chip::MA5: fillMa5(&l); applyMa5Mode(&l); break;
        case Chip::MA7: fillMa7(&l); break;
    }
    return l;
}

bool timebaseAllowed(const TargetLimits& limits, int ms) {
    for (int i = 0; i < kTimebaseCount; i++)
        if (kTimebases[i] == ms) return (limits.timebaseMask >> i & 1u) != 0;
    return false;
}

bool keyPlayable(const TargetLimits& l, ChannelKind kind, int key) {
    if (key < 0 || key > 127) return false;
    switch (kind) {
        case ChannelKind::Melody:
            return l.melodyKeyMin == kUnknown || (key >= l.melodyKeyMin && key <= l.melodyKeyMax);
        case ChannelKind::Drum:
            return l.drumKeyMin == kUnknown || (key >= l.drumKeyMin && key <= l.drumKeyMax);
        case ChannelKind::Stream:
            if (l.streamKeyLowMax == kUnknown) return true;
            return key <= l.streamKeyLowMax || (key >= l.streamKeyHighMin && key <= l.streamKeyHighMax);
        case ChannelKind::Hv:
            if (l.hvVoices == 0) return false;
            return l.hvKeyMax == kUnknown || key <= l.hvKeyMax;
    }
    return false;
}

VoiceBytes voiceParameterBytes(const TargetLimits& l, VoiceLayout kind) {
    VoiceBytes none;
    VoiceBytes b;
    b.exists = true;
    const bool isAl = kind == VoiceLayout::AlFm2Op || kind == VoiceLayout::AlFm4Op || kind == VoiceLayout::AlPcm || kind == VoiceLayout::AlNoise;
    if (isAl && (l.chip != Chip::MA5 || l.alDefinedMax <= 0)) return none;
    switch (l.chip) {
        case Chip::Midi: return none;
        case Chip::MA1:
        case Chip::MA2:
            if (kind == VoiceLayout::Pcm) return none;  // MA-2 has ADPCM channel voices, not PCM voices; MA-1 states nothing
            return b;                                  // the size is not stated: measure
        case Chip::MA3:
        case Chip::MA5:
            if (kind == VoiceLayout::Fm4Op || kind == VoiceLayout::AlFm4Op) {
                if (!(l.voiceTypes & kVoiceFm4Op)) return none;
                b.min = b.max = 30;
            } else if (kind == VoiceLayout::Fm2Op || kind == VoiceLayout::AlFm2Op) {
                b.min = b.max = 16;
            } else {
                b.min = b.max = 14;  // PCM, AL + PCM and AL + noise
            }
            return b;
        case Chip::MA7:
            // UM7 p.22 prints 22, 38 for 2 operator, 42, 58 for 4 operator and 14, 40, 30, 40 for PCM without
            // saying what separates the rows of a kind.
            if (kind == VoiceLayout::Fm2Op) { b.min = 22; b.max = 38; }
            else if (kind == VoiceLayout::Fm4Op) { b.min = 42; b.max = 58; }
            else { b.min = 14; b.max = 40; }
            return b;
    }
    return none;
}

int waveformBytes(const TargetLimits& l, int dataBytes) {
    if (l.voiceMemoryBytes == kUnknown || dataBytes < 0) return kUnknown;
    return dataBytes + (dataBytes & 1);
}

int streamReserveBytes(const TargetLimits& l, int voices) {
    if (voices < 0 || voices > 2) return kUnknown;
    switch (l.chip) {
        case Chip::MA3:
        case Chip::MA5: return voices * 1024;
        case Chip::MA7: return 0;  // GL7 p.9: audio memory is no longer shared with voice parameters
        default: return kUnknown;
    }
}

int streamBytesPerSecond(StreamFormat format, int rate) {
    // Cost of one Hz in half bytes: 4-bit mono is half a byte, 8-bit mono one byte, 16-bit mono two bytes, and
    // stereo doubles each.
    static const int halfBytes[kStreamFormatCount] = {1, 2, 4, 2, 4, 8};
    if (rate < 0) return 0;
    return (int)(((long long)rate * halfBytes[(int)format] + 1) / 2);
}

bool streamFormatAllowed(const TargetLimits& l, StreamFormat format) {
    return (l.streamFormats & streamFormatBit(format)) != 0;
}

int streamMaxRate(const TargetLimits& l, StreamFormat format) {
    if (!streamFormatAllowed(l, format)) return 0;
    if (l.chip == Chip::MA2) return 8000;  // um132_e p.65
    if (l.streamBandwidth == kUnknown) return kUnknown;
    static const int halfBytes[kStreamFormatCount] = {1, 2, 4, 2, 4, 8};
    return (int)((long long)l.streamBandwidth * 2 / halfBytes[(int)format]);
}

bool streamRateAllowed(const TargetLimits& l, StreamFormat format, int rate) {
    if (!streamFormatAllowed(l, format)) return false;
    if (l.chip == Chip::MA2) return rate == 4000 || rate == 8000;
    const int top = streamMaxRate(l, format);
    return rate >= l.streamRateMin && (top == kUnknown || rate <= top);
}

int eventDensityBytes(const TargetLimits& l, EventKind kind, int dataBytes) {
    if (l.densityAverageMax == kUnknown) return kUnknown;
    switch (kind) {
        case EventKind::Note: return 6;           // UM-L p.27: note on and note off together
        case EventKind::ControlChange: return 3;
        case EventKind::ProgramChange: return 2;
        case EventKind::PitchBend: return 3;
        case EventKind::SysEx: return dataBytes + 2;
    }
    return kUnknown;
}

}  // namespace edifon::core

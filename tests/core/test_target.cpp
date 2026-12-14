#include "doctest.h"

#include "core/target.h"

#include <string>

using namespace edifon::core;

namespace {

TargetLimits lim(Chip chip, int mode = 0) {
    Target t;
    t.chip = chip;
    t.fmMode = (std::uint8_t)mode;
    return limitsOf(t);
}

}  // namespace

// Every number below is the one in docs/spec/targets.md; change both together.

TEST_CASE("MA-1 limits") {
    const TargetLimits l = lim(Chip::MA1);
    CHECK(l.midiChannels == 4);
    CHECK(l.totalVoices == 4);
    CHECK(l.melodyKeyMin == 37);
    CHECK(l.melodyKeyMax == 108);
    CHECK(timebaseAllowed(l, 4));
    CHECK_FALSE(timebaseAllowed(l, 5));
    CHECK(l.tempoMin == 9);
    CHECK(l.tempoMax == 437);
    CHECK(l.velocityCurve == VelocityCurve::None);
    CHECK(l.channelVolumeDefault == 127);
    CHECK(l.voiceMemoryBytes == kUnknown);
    CHECK(l.fileSizeMax == kUnknown);
    CHECK(l.voiceTypes == 0);
    CHECK(l.hvVoices == 0);
    CHECK(l.effectUnits == 0);
    CHECK(l.audioTracks == 0);
    CHECK(l.threeDSources == 0);
}

TEST_CASE("MA-2 limits") {
    const TargetLimits l = lim(Chip::MA2);
    CHECK(l.midiChannels == 16);
    CHECK(l.fmVoices == 16);
    CHECK(l.fourOpVoicesMax == 8);
    CHECK(l.operatorsMax == 32);
    CHECK(l.streamVoices == 1);
    CHECK(l.streamWaves == 32);
    CHECK(l.voiceTypes == (kVoiceFm2Op | kVoiceFm4Op | kVoiceAdpcm));
    CHECK(l.melodyKeyMin == 13);
    CHECK(l.melodyKeyMax == 108);
    CHECK(l.drumKeyMin == 13);
    CHECK(l.drumKeyMax == 91);
    CHECK(l.streamKeyLowMax == 12);
    CHECK(l.streamKeyHighMin == 92);
    CHECK(l.streamKeyHighMax == 127);
    CHECK(timebaseAllowed(l, 4));
    CHECK(timebaseAllowed(l, 5));
    CHECK(timebaseAllowed(l, 10));
    CHECK(timebaseAllowed(l, 20));
    CHECK_FALSE(timebaseAllowed(l, 1));
    CHECK(l.gateMaxTicks == 16511);
    CHECK(l.velocityCurve == VelocityCurve::Table32);
    CHECK(l.channelVolumeDefault == 99);
    CHECK(l.panDefault == 64);
    CHECK(l.adpcmGapTicks == 1);
    CHECK(l.adpcmNoteOffToOnTicks == 2);
    CHECK(l.ledControl == LampControl::ChipChannel);
    CHECK(l.voiceMemoryBytes == kUnknown);
    CHECK(l.streamBandwidth == kUnknown);
    CHECK(l.tempoMin == kUnknown);
    CHECK(l.fileSizeMax == kUnknown);
    CHECK(l.densityAverageMax == kUnknown);
    CHECK(l.mldTracks == kUnknown);
}

TEST_CASE("MA-3 limits, both modes") {
    const TargetLimits a = lim(Chip::MA3, 0);
    const TargetLimits b = lim(Chip::MA3, 1);
    CHECK(a.fmVoices == 16);
    CHECK(b.fmVoices == 32);
    CHECK(a.pcmVoices == 8);
    CHECK(b.pcmVoices == 8);
    CHECK(a.streamVoices == 2);
    CHECK(a.totalVoices == 26);
    CHECK(b.totalVoices == 42);
    CHECK(a.fourOpVoicesMax == 16);
    CHECK(b.fourOpVoicesMax == 0);
    CHECK(a.voiceTypes == (kVoiceFm2Op | kVoiceFm4Op | kVoicePcm));
    CHECK(b.voiceTypes == (kVoiceFm2Op | kVoicePcm));
    CHECK(a.midiChannels == 16);
    CHECK(a.mldTracks == 4);
    CHECK(a.mldChannelsPerTrack == 4);
    CHECK(a.voicesPerSongMax == 128);
    CHECK(a.pcmWavesInLibrary == 128);
    CHECK(a.voiceMemoryBytes == 8176);
    CHECK(a.fmBasicWaveformBytes == 2048);
    CHECK(a.streamWaves == 32);
    CHECK(a.streamBandwidth == 8000);
    CHECK(a.streamRateMin == 4000);
    CHECK(a.hvScriptsPerSong == 0);
    CHECK(a.melodyKeyMin == 0);
    CHECK(a.melodyKeyMax == 114);
    CHECK(a.drumKeyMin == 13);
    CHECK(a.drumKeyMax == 91);
    CHECK(a.streamKeyHighMax == 110);
    CHECK(timebaseAllowed(a, 20));
    CHECK(a.tempoMin == 10);
    CHECK(a.tempoMax == 1000);
    CHECK(a.tempoDefault == 120);
    CHECK(a.totalLengthMinMs == 20);
    CHECK(a.totalLengthMaxMs == kUnknown);
    CHECK(a.fileSizeMax == 256000);
    CHECK(a.densityAverageMax == 500);
    CHECK(a.densityPeakMax == 1000);
    CHECK(a.velocityCurve == VelocityCurve::Log20);
    CHECK(a.streamVelocityCurve == VelocityCurve::Log20);
    CHECK(a.channelVolumeDefault == 100);
    CHECK(a.expressionDefault == 127);
    CHECK(a.masterVolumeDefault == 100);
    CHECK(a.wtStreamBoostDb == 12);
    CHECK(a.boostInHardware == 0);
    CHECK(a.controlToNoteGapMs == 22);
    CHECK(a.damperLeadMs == 10);
    CHECK(a.monoSimultaneityUs == 1500);
    CHECK(a.effectUnits == 0);
}

TEST_CASE("MA-5 limits, three modes") {
    const TargetLimits a = lim(Chip::MA5, 0);
    const TargetLimits b = lim(Chip::MA5, 1);
    const TargetLimits c = lim(Chip::MA5, 2);
    CHECK(a.fmVoices == 16);
    CHECK(b.fmVoices == 32);
    CHECK(c.fmVoices == 32);
    CHECK(a.pcmVoices == 16);
    CHECK(b.pcmVoices == 16);
    CHECK(c.pcmVoices == 32);
    CHECK(a.streamVoices == 2);
    CHECK(c.streamVoices == 0);
    CHECK(a.hvVoices == 1);
    CHECK(c.hvVoices == 0);
    CHECK(a.totalVoices == 35);
    CHECK(b.totalVoices == 51);
    CHECK(c.totalVoices == 64);
    CHECK(a.alVoices == 1);
    CHECK(c.alVoices == 0);
    CHECK(a.fmVoicesWithAl == 15);
    CHECK(a.pcmVoicesWithAl == 15);
    CHECK(b.fmVoicesWithAl == 31);
    CHECK(b.pcmVoicesWithAl == 15);
    CHECK(a.alDefinedMax == 16);
    CHECK(a.fourOpVoicesMax == 16);
    CHECK(b.fourOpVoicesMax == 0);
    CHECK(c.fourOpVoicesMax == 0);
    CHECK(a.voiceTypes == (kVoiceFm2Op | kVoiceFm4Op | kVoicePcm | kVoiceAl | kVoiceHv));
    CHECK(c.voiceTypes == (kVoiceFm2Op | kVoicePcm));
    CHECK(a.voiceMemoryBytes == 8192);
    CHECK(a.streamBandwidth == 12000);
    CHECK(c.streamWaves == 0);
    CHECK(a.hvScriptsPerSong == 64);
    CHECK(c.hvScriptsPerSong == 0);
    CHECK(a.hvExtendVoices == 16);
    CHECK(a.hvClauseBytes == 100);
    CHECK(a.karaokeSections == 16);
    CHECK(a.karaokeOptionBytes == 65533);
    CHECK(a.melodyKeyMin == 0);
    CHECK(a.melodyKeyMax == 114);
    CHECK(a.hvKeyMax == 63);
    CHECK(a.tempoMin == 10);
    CHECK(a.tempoMax == 1000);
    CHECK(a.totalLengthMinMs == 20);
    CHECK(a.totalLengthMaxMs == 2000000);
    CHECK(a.fileSizeMax == 256000);
    CHECK(a.densityWindowMinMs == 100);
    CHECK(a.densityWindowMaxMs == 2000);
    CHECK(a.velocityCurve == VelocityCurve::Log40);
    CHECK(a.streamVelocityCurve == VelocityCurve::Log40);
    CHECK(a.boostInHardware == 1);
    CHECK(a.wtStreamBoostDb == 12);
    CHECK(a.controlToNoteGapMs == 22);
    CHECK(a.hvNoteSpacingMs == 100);
    CHECK(a.userEventSpacingMs == 100);
    CHECK(a.ledControl == LampControl::PerChannel);
    CHECK(a.ledColors == 1);
}

TEST_CASE("MA-7 limits") {
    const TargetLimits l = lim(Chip::MA7);
    CHECK(l.midiChannels == 16);
    CHECK(l.audioTracks == 16);
    CHECK(l.fmVoices == 32);
    CHECK(l.pcmVoices == 32);
    CHECK(l.streamVoices == 2);
    CHECK(l.hvVoices == 1);
    CHECK(l.totalVoices == kUnknown);
    CHECK(l.alVoices == 0);
    CHECK(l.voiceMemoryBytes == 16382);
    CHECK(l.streamWaves == 32);
    CHECK(l.streamBandwidth == 24000);
    CHECK(l.hvScriptsPerSong == 64);
    CHECK(l.karaokeSections == 16);
    CHECK(l.karaokeOptionBytes == 65533);
    CHECK(timebaseAllowed(l, 4));
    CHECK_FALSE(timebaseAllowed(l, 5));
    CHECK(l.tempoMin == 10);
    CHECK(l.tempoMax == 1000);
    CHECK(l.totalLengthMinMs == 20);
    CHECK(l.totalLengthMaxMs == 2000000);
    CHECK(l.fileSizeMax == kUnknown);
    CHECK(l.densityAverageMax == 500);
    CHECK(l.densityPeakMax == 1000);
    CHECK(l.velocityCurve == VelocityCurve::Log40);
    CHECK(l.streamVelocityCurve == VelocityCurve::Unknown);
    CHECK(l.sendDryDefault == 127);
    CHECK(l.sendReverbDefault == 40);
    CHECK(l.sendChorusDefault == 0);
    CHECK(l.controlToNoteGapMs == kUnknown);  // GL7 p.51 gives no number
    CHECK(l.sfxChangeGuardMs == 50);
    CHECK(l.sfxEventSpacingMs == 20);
    CHECK(l.ledControl == LampControl::PerTrack);
    CHECK(l.ledColors == 3);
    CHECK(l.effectUnits == 2);
    CHECK(l.threeDSources == 4);
    CHECK(l.threeDPatterns == 64);
    CHECK(l.threeDPointsPerPattern == 256);
    CHECK(l.threeDSpacingMs == 20);
}

TEST_CASE("older chips have no audio tracks and no 3D") {
    CHECK(lim(Chip::MA3).audioTracks == 0);
    CHECK(lim(Chip::MA5).threeDPatterns == 0);
}

TEST_CASE("channel counts of the song model agree with the limits") {
    const Chip chips[] = {Chip::MA1, Chip::MA2, Chip::MA3, Chip::MA5, Chip::MA7};
    for (Chip chip : chips) {
        Target t;
        t.chip = chip;
        const TargetLimits l = limitsOf(t);
        CHECK(channelCount(t) == l.midiChannels + (l.audioTracks > 0 ? l.audioTracks : 0));
    }
}

TEST_CASE("an out of range mode is treated as mode 0") {
    CHECK(lim(Chip::MA3, 2).mode == 0);
    CHECK(lim(Chip::MA5, 3).mode == 0);
    CHECK(lim(Chip::MA7, 1).mode == 0);
    CHECK(lim(Chip::MA5, 2).mode == 2);
    CHECK(modeCount(Chip::MA1) == 1);
    CHECK(modeCount(Chip::MA3) == 2);
    CHECK(modeCount(Chip::MA5) == 3);
    CHECK(std::string(modeName(Chip::MA5, 2)) == "ALL64");
    CHECK(std::string(modeName(Chip::MA3, 0)) == "FM16");
    CHECK(std::string(modeName(Chip::MA7, 0)) == "");
}

TEST_CASE("every chip has a one sentence description") {
    const Chip chips[] = {Chip::MA1, Chip::MA2, Chip::MA3, Chip::MA5, Chip::MA7};
    for (Chip chip : chips) {
        const std::string s = chipDescription(chip);
        CHECK(s.find(chipName(chip)) == 0);
        CHECK(s.back() == '.');
        CHECK(s.find("\xE2\x80\x94") == std::string::npos);  // no em dash
        for (int m = 0; m < modeCount(chip); m++) CHECK(std::string(modeDescription(chip, m)).empty() == (modeCount(chip) == 1));
    }
}

TEST_CASE("which keys sound on which channels") {
    const TargetLimits ma3 = lim(Chip::MA3);
    CHECK(keyPlayable(ma3, ChannelKind::Melody, 0));
    CHECK(keyPlayable(ma3, ChannelKind::Melody, 114));
    CHECK_FALSE(keyPlayable(ma3, ChannelKind::Melody, 115));
    CHECK_FALSE(keyPlayable(ma3, ChannelKind::Drum, 12));
    CHECK(keyPlayable(ma3, ChannelKind::Drum, 13));
    CHECK(keyPlayable(ma3, ChannelKind::Drum, 91));
    CHECK_FALSE(keyPlayable(ma3, ChannelKind::Drum, 92));
    CHECK(keyPlayable(ma3, ChannelKind::Stream, 0));
    CHECK(keyPlayable(ma3, ChannelKind::Stream, 12));
    CHECK_FALSE(keyPlayable(ma3, ChannelKind::Stream, 13));
    CHECK_FALSE(keyPlayable(ma3, ChannelKind::Stream, 91));
    CHECK(keyPlayable(ma3, ChannelKind::Stream, 92));
    CHECK(keyPlayable(ma3, ChannelKind::Stream, 110));
    CHECK_FALSE(keyPlayable(ma3, ChannelKind::Stream, 111));
    CHECK_FALSE(keyPlayable(ma3, ChannelKind::Hv, 0));  // an MA-3 has no HV
    CHECK(keyPlayable(lim(Chip::MA5), ChannelKind::Hv, 63));
    CHECK_FALSE(keyPlayable(lim(Chip::MA5), ChannelKind::Hv, 64));
    CHECK_FALSE(keyPlayable(lim(Chip::MA5, 2), ChannelKind::Hv, 0));  // not in 64 voice mode
    CHECK(keyPlayable(lim(Chip::MA2), ChannelKind::Stream, 127));
    CHECK_FALSE(keyPlayable(lim(Chip::MA2), ChannelKind::Melody, 12));
    CHECK(keyPlayable(lim(Chip::MA1), ChannelKind::Melody, 37));
    CHECK_FALSE(keyPlayable(lim(Chip::MA1), ChannelKind::Melody, 36));
    CHECK(keyPlayable(lim(Chip::MA1), ChannelKind::Drum, 5));  // not stated for the MA-1: never an error
    CHECK_FALSE(keyPlayable(ma3, ChannelKind::Melody, 128));
    CHECK_FALSE(keyPlayable(ma3, ChannelKind::Melody, -1));
}

TEST_CASE("voice parameter memory") {
    VoiceBytes b = voiceParameterBytes(lim(Chip::MA3), VoiceLayout::Fm2Op);
    CHECK(b.exists);
    CHECK(b.min == 16);
    CHECK(b.max == 16);
    CHECK(voiceParameterBytes(lim(Chip::MA3), VoiceLayout::Fm4Op).min == 30);
    CHECK(voiceParameterBytes(lim(Chip::MA3, 1), VoiceLayout::Fm4Op).exists == false);  // FM32 has no 4 operator voices
    CHECK(voiceParameterBytes(lim(Chip::MA3), VoiceLayout::Pcm).min == 14);
    CHECK(voiceParameterBytes(lim(Chip::MA3), VoiceLayout::AlPcm).exists == false);
    CHECK(voiceParameterBytes(lim(Chip::MA5), VoiceLayout::AlFm2Op).min == 16);
    CHECK(voiceParameterBytes(lim(Chip::MA5), VoiceLayout::AlFm4Op).min == 30);
    CHECK(voiceParameterBytes(lim(Chip::MA5), VoiceLayout::AlPcm).min == 14);
    CHECK(voiceParameterBytes(lim(Chip::MA5), VoiceLayout::AlNoise).min == 14);
    CHECK(voiceParameterBytes(lim(Chip::MA5, 2), VoiceLayout::AlNoise).exists == false);
    b = voiceParameterBytes(lim(Chip::MA7), VoiceLayout::Fm2Op);
    CHECK(b.min == 22);
    CHECK(b.max == 38);
    b = voiceParameterBytes(lim(Chip::MA7), VoiceLayout::Fm4Op);
    CHECK(b.min == 42);
    CHECK(b.max == 58);
    b = voiceParameterBytes(lim(Chip::MA7), VoiceLayout::Pcm);
    CHECK(b.min == 14);
    CHECK(b.max == 40);
    CHECK(voiceParameterBytes(lim(Chip::MA7), VoiceLayout::AlPcm).exists == false);
    b = voiceParameterBytes(lim(Chip::MA2), VoiceLayout::Fm4Op);
    CHECK(b.exists);
    CHECK(b.min == kUnknown);
    CHECK(voiceParameterBytes(lim(Chip::MA2), VoiceLayout::Pcm).exists == false);
}

TEST_CASE("wave and stream memory") {
    CHECK(waveformBytes(lim(Chip::MA3), 100) == 100);
    CHECK(waveformBytes(lim(Chip::MA3), 101) == 102);
    CHECK(waveformBytes(lim(Chip::MA7), 7) == 8);
    CHECK(waveformBytes(lim(Chip::MA2), 100) == kUnknown);
    CHECK(waveformBytes(lim(Chip::MA3), -1) == kUnknown);
    CHECK(streamReserveBytes(lim(Chip::MA3), 0) == 0);
    CHECK(streamReserveBytes(lim(Chip::MA3), 1) == 1024);
    CHECK(streamReserveBytes(lim(Chip::MA5), 2) == 2048);
    CHECK(streamReserveBytes(lim(Chip::MA3), 3) == kUnknown);
    CHECK(streamReserveBytes(lim(Chip::MA7), 2) == 0);
    CHECK(streamReserveBytes(lim(Chip::MA2), 1) == kUnknown);
}

TEST_CASE("stream bandwidth") {
    CHECK(streamBytesPerSecond(StreamFormat::Adpcm4Mono, 8000) == 4000);
    CHECK(streamBytesPerSecond(StreamFormat::Pcm8Mono, 8000) == 8000);
    CHECK(streamBytesPerSecond(StreamFormat::Pcm16Mono, 8000) == 16000);
    CHECK(streamBytesPerSecond(StreamFormat::Adpcm4Stereo, 8000) == 8000);
    CHECK(streamBytesPerSecond(StreamFormat::Pcm8Stereo, 8000) == 16000);
    CHECK(streamBytesPerSecond(StreamFormat::Pcm16Stereo, 8000) == 32000);
    CHECK(streamBytesPerSecond(StreamFormat::Adpcm4Mono, 8001) == 4001);  // rounded up
    // the example of GL5 p.29: 8 kHz 4-bit stereo and 6 kHz 8-bit mono together are 14 kB/s
    CHECK(streamBytesPerSecond(StreamFormat::Adpcm4Stereo, 8000) + streamBytesPerSecond(StreamFormat::Pcm8Mono, 6000) == 14000);
    // the example of GL7 p.50: 14 kHz 4-bit stereo and 12 kHz 8-bit mono together are 26 kB/s
    CHECK(streamBytesPerSecond(StreamFormat::Adpcm4Stereo, 14000) + streamBytesPerSecond(StreamFormat::Pcm8Mono, 12000) == 26000);
}

TEST_CASE("highest stream rate per format") {
    const TargetLimits ma7 = lim(Chip::MA7);  // GL7 p.50: 48000, 24000, 12000, 24000, 12000, 6000
    CHECK(streamMaxRate(ma7, StreamFormat::Adpcm4Mono) == 48000);
    CHECK(streamMaxRate(ma7, StreamFormat::Pcm8Mono) == 24000);
    CHECK(streamMaxRate(ma7, StreamFormat::Pcm16Mono) == 12000);
    CHECK(streamMaxRate(ma7, StreamFormat::Adpcm4Stereo) == 24000);
    CHECK(streamMaxRate(ma7, StreamFormat::Pcm8Stereo) == 12000);
    CHECK(streamMaxRate(ma7, StreamFormat::Pcm16Stereo) == 6000);
    const TargetLimits ma5 = lim(Chip::MA5);  // UM5 p.51: mono 8-bit 12 kHz, mono 16-bit (stored as ADPCM) 24 kHz, stereo 12 kHz
    CHECK(streamMaxRate(ma5, StreamFormat::Pcm8Mono) == 12000);
    CHECK(streamMaxRate(ma5, StreamFormat::Adpcm4Mono) == 24000);
    CHECK(streamMaxRate(ma5, StreamFormat::Adpcm4Stereo) == 12000);
    CHECK(streamMaxRate(ma5, StreamFormat::Pcm8Stereo) == 6000);
    CHECK(streamMaxRate(ma5, StreamFormat::Pcm16Mono) == 0);
    const TargetLimits ma3 = lim(Chip::MA3);  // UM-L p.38: ADPCM mono 4 to 16 kHz
    CHECK(streamMaxRate(ma3, StreamFormat::Adpcm4Mono) == 16000);
    CHECK(streamMaxRate(ma3, StreamFormat::Pcm8Mono) == 8000);
    CHECK(streamMaxRate(ma3, StreamFormat::Adpcm4Stereo) == 0);
    CHECK(streamMaxRate(lim(Chip::MA5, 2), StreamFormat::Adpcm4Mono) == 0);  // 64 voice mode has no stream
    CHECK(streamMaxRate(lim(Chip::MA2), StreamFormat::Adpcm4Mono) == 8000);
    CHECK(streamMaxRate(lim(Chip::MA1), StreamFormat::Adpcm4Mono) == 0);

    CHECK(streamRateAllowed(ma7, StreamFormat::Adpcm4Mono, 4000));
    CHECK_FALSE(streamRateAllowed(ma7, StreamFormat::Adpcm4Mono, 3999));
    CHECK_FALSE(streamRateAllowed(ma7, StreamFormat::Pcm16Stereo, 6001));
    CHECK(streamRateAllowed(lim(Chip::MA2), StreamFormat::Adpcm4Mono, 8000));
    CHECK_FALSE(streamRateAllowed(lim(Chip::MA2), StreamFormat::Adpcm4Mono, 6000));
}

TEST_CASE("event density cost") {
    const TargetLimits ma5 = lim(Chip::MA5);
    CHECK(eventDensityBytes(ma5, EventKind::Note, 0) == 6);
    CHECK(eventDensityBytes(ma5, EventKind::ControlChange, 0) == 3);
    CHECK(eventDensityBytes(ma5, EventKind::ProgramChange, 0) == 2);
    CHECK(eventDensityBytes(ma5, EventKind::PitchBend, 0) == 3);
    CHECK(eventDensityBytes(ma5, EventKind::SysEx, 10) == 12);
    CHECK(eventDensityBytes(lim(Chip::MA2), EventKind::Note, 0) == kUnknown);
}

TEST_CASE("timebases") {
    const int ms[] = {1, 2, 4, 5, 10, 20, 3, 0, 40};
    const bool ma5[] = {false, false, true, true, true, true, false, false, false};
    const TargetLimits l = lim(Chip::MA5);
    for (int i = 0; i < 9; i++) CHECK(timebaseAllowed(l, ms[i]) == ma5[i]);
}

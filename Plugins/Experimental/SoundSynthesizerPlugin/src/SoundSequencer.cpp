#include "PreRequisites.h"
#include "SoundSequencer.hpp"
#include "Audio/AudioEngine.hpp"
#include "Utils/TEFileSystem.hpp"
#include <math.h>
#include <cstdlib>

static TEString TrimSeq(const TEString &s)
{
    size_t start = 0;
    while (start < s.Length() && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n'))
        ++start;
    size_t end = s.Length();
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n'))
        --end;
    return s.Substr(start, end - start);
}

static TEArray<TEString> SplitSeqPipe(const TEString &s)
{
    TEArray<TEString> parts;
    size_t pos = 0;
    while (pos <= s.Length())
    {
        size_t next = s.Find("|", pos);
        if (next == TEString::npos)
        {
            parts.Add(TrimSeq(s.Substr(pos)));
            break;
        }
        parts.Add(TrimSeq(s.Substr(pos, next - pos)));
        pos = next + 1;
    }
    return parts;
}

static TEArray<TEString> SplitSeqChar(const TEString &s, const char *delim)
{
    TEArray<TEString> parts;
    size_t pos = 0;
    while (pos <= s.Length())
    {
        size_t next = s.Find(delim, pos);
        if (next == TEString::npos)
        {
            parts.Add(TrimSeq(s.Substr(pos)));
            break;
        }
        parts.Add(TrimSeq(s.Substr(pos, next - pos)));
        pos = next + 1;
    }
    return parts;
}

TEString SoundScoreEngine::MidiToNoteName(int32 midiNote)
{
    static const char *kNotes[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    if (midiNote < 0)
        midiNote = 0;
    int32 octave = (midiNote / 12) - 1;
    int32 idx = midiNote % 12;
    return TEString(kNotes[idx]) + TEString::FromInt(octave);
}

int32 SoundScoreEngine::NoteNameToMidi(const TEString &noteName)
{
    if (noteName.IsEmpty())
        return 60;
    char letter = noteName[0];
    int32 semitone = 0;
    switch (letter)
    {
    case 'C':
    case 'c':
        semitone = 0;
        break;
    case 'D':
    case 'd':
        semitone = 2;
        break;
    case 'E':
    case 'e':
        semitone = 4;
        break;
    case 'F':
    case 'f':
        semitone = 5;
        break;
    case 'G':
    case 'g':
        semitone = 7;
        break;
    case 'A':
    case 'a':
        semitone = 9;
        break;
    case 'B':
    case 'b':
        semitone = 11;
        break;
    default:
        return 60;
    }

    size_t idx = 1;
    if (idx < noteName.Length())
    {
        if (noteName[idx] == '#')
        {
            semitone += 1;
            idx++;
        }
        else if (noteName[idx] == 'b')
        {
            semitone -= 1;
            idx++;
        }
    }
    int32 octave = 4;
    if (idx < noteName.Length())
        octave = atoi(noteName.Substr(idx).c_str());

    return (octave + 1) * 12 + semitone;
}

float32 SoundScoreEngine::MidiToFreq(int32 midiNote)
{
    return 440.0f * powf(2.0f, static_cast<float32>(midiNote - 69) / 12.0f);
}

float32 SoundScoreEngine::NoteNameToFreq(const TEString &noteName) { return MidiToFreq(NoteNameToMidi(noteName)); }

float32 SoundScoreEngine::BeatsToSeconds(float32 beats, float32 bpm)
{
    float32 safeBpm = bpm > 10.0f ? bpm : 60.0f;
    return beats * (60.0f / safeBpm);
}

void SoundScoreEngine::Prepare(ESynthQualityTier tier)
{
    Config.QualityTier = tier;
    m_Profile = SynthScalabilityProfile::ForTier(tier);
    m_TrackSynths.Resize(Config.Tracks.Size());
    for (size_t i = 0; i < Config.Tracks.Size(); ++i)
    {
        m_TrackSynths[i].Prepare(tier);
        if (!Config.Tracks[i].InstrumentAssetPath.IsEmpty())
        {
            TEString resolvedInst =
                AudioEngine::FindExistingAudioPath(Config.Tracks[i].InstrumentAssetPath, m_SourceDirectory);
            if (TEFileSystem::Exists(resolvedInst))
            {
                m_TrackSynths[i].LoadFromFile(resolvedInst);
                m_TrackSynths[i].Prepare(tier);
            }
        }
    }
}

void SoundScoreEngine::AddTrack(const SoundTrackConfig &track) { Config.Tracks.Add(track); }

void SoundScoreEngine::AddNote(const TEString &trackName, const TEString &noteName, float32 startBeat,
                               float32 durationBeats, float32 velocity)
{
    SoundScoreEvent ev;
    ev.TrackName = trackName;
    ev.MidiNote = NoteNameToMidi(noteName);
    ev.StartBeat = startBeat;
    ev.DurationBeats = durationBeats;
    ev.Velocity = velocity;
    Config.Events.Add(ev);
}

void SoundScoreEngine::AddChord(const TEString &trackName, const TEArray<TEString> &noteNames, float32 startBeat,
                                float32 durationBeats, float32 velocity)
{
    for (size_t i = 0; i < noteNames.Size(); ++i)
    {
        AddNote(trackName, noteNames[i], startBeat, durationBeats, velocity);
    }
}

void SoundScoreEngine::AddAutomation(const TEString &trackName, const TEString &paramName, float32 startBeat,
                                     float32 endBeat, float32 startVal, float32 endVal)
{
    SoundScoreAutomation a;
    a.TrackName = trackName;
    a.ParamName = paramName;
    a.StartBeat = startBeat;
    a.EndBeat = endBeat;
    a.StartValue = startVal;
    a.EndValue = endVal;
    Config.Automations.Add(a);
}

bool SoundScoreEngine::RenderScoreStereo(TEArray<float32> &outInterleaved, uint32 &outSampleRate)
{
    Prepare(Config.QualityTier);
    outSampleRate = m_Profile.SampleRate;

    float32 totalSec = BeatsToSeconds(Config.DurationBeats > 0.5f ? Config.DurationBeats : 4.0f, Config.BPM);
    uint32 totalFrames = static_cast<uint32>(totalSec * static_cast<float32>(outSampleRate));
    if (totalFrames == 0)
        return false;

    outInterleaved.Resize(totalFrames * 2);
    for (size_t i = 0; i < outInterleaved.Size(); ++i)
        outInterleaved[i] = 0.0f;

    const uint32 blockSize = 256;
    TEArray<float32> trackChunk;
    trackChunk.Resize(blockSize * 2);

    TEArray<uint8> eventState;
    eventState.Resize(Config.Events.Size());
    for (size_t i = 0; i < eventState.Size(); ++i)
        eventState[i] = 0; // 0=pending, 1=on, 2=off

    for (uint32 frame = 0; frame < totalFrames; frame += blockSize)
    {
        uint32 n = totalFrames - frame;
        if (n > blockSize)
            n = blockSize;

        float32 sec = static_cast<float32>(frame) / static_cast<float32>(outSampleRate);
        float32 beat = sec * (Config.BPM / 60.0f);

        // Trigger note events
        for (size_t e = 0; e < Config.Events.Size(); ++e)
        {
            const SoundScoreEvent &ev = Config.Events[e];
            int32 trackIdx = -1;
            for (size_t t = 0; t < Config.Tracks.Size(); ++t)
            {
                if (Config.Tracks[t].TrackName == ev.TrackName)
                {
                    trackIdx = static_cast<int32>(t);
                    break;
                }
            }
            if (trackIdx < 0)
                continue;

            if (eventState[e] == 0 && beat >= ev.StartBeat)
            {
                m_TrackSynths[trackIdx].NoteOn(ev.MidiNote, ev.Velocity);
                eventState[e] = 1;
            }
            else if (eventState[e] == 1 && beat >= (ev.StartBeat + ev.DurationBeats))
            {
                m_TrackSynths[trackIdx].NoteOff(ev.MidiNote);
                eventState[e] = 2;
            }
        }

        // Apply automations
        for (size_t a = 0; a < Config.Automations.Size(); ++a)
        {
            const SoundScoreAutomation &au = Config.Automations[a];
            if (beat < au.StartBeat || beat > au.EndBeat || au.EndBeat <= au.StartBeat)
                continue;
            float32 tNorm = (beat - au.StartBeat) / (au.EndBeat - au.StartBeat);
            float32 v = au.StartValue + (au.EndValue - au.StartValue) * tNorm;
            for (size_t t = 0; t < Config.Tracks.Size(); ++t)
            {
                if (Config.Tracks[t].TrackName == au.TrackName)
                {
                    if (au.ParamName == "FilterCutoff")
                        m_TrackSynths[t].Config.FilterCutoff = v;
                    else if (au.ParamName == "MasterGain")
                        m_TrackSynths[t].Config.MasterGain = v;
                    else if (au.ParamName == "ReverbMix")
                        m_TrackSynths[t].Config.ReverbMix = v;
                }
            }
        }

        // Render and sum tracks with pan & gain
        for (size_t t = 0; t < Config.Tracks.Size(); ++t)
        {
            const SoundTrackConfig &tc = Config.Tracks[t];
            if (tc.Muted)
                continue;

            m_TrackSynths[t].RenderStereoInterleaved(trackChunk, n);
            float32 panL = (1.0f - tc.Pan) * 0.5f;
            float32 panR = (1.0f + tc.Pan) * 0.5f;
            if (panL < 0.0f)
                panL = 0.0f;
            if (panR < 0.0f)
                panR = 0.0f;
            for (uint32 i = 0; i < n; ++i)
            {
                outInterleaved[(frame + i) * 2 + 0] += trackChunk[i * 2 + 0] * tc.Gain * (0.5f + panL * 0.5f);
                outInterleaved[(frame + i) * 2 + 1] += trackChunk[i * 2 + 1] * tc.Gain * (0.5f + panR * 0.5f);
            }
        }
    }

    // Master bus soft-limit
    for (size_t i = 0; i < outInterleaved.Size(); ++i)
        outInterleaved[i] = tanhf(outInterleaved[i]);

    return true;
}

bool SoundScoreEngine::BakeScoreToWav(const TEString &wavPath)
{
    TEArray<float32> stereo;
    uint32 sr = 44100;
    if (!RenderScoreStereo(stereo, sr))
        return false;
    return SoundSynthEngine::WriteStereoWav16(wavPath, stereo, sr);
}

bool SoundScoreEngine::SaveToFile(const TEString &filePath) const
{
    TEString out = "SoundScore: " + Config.Name + "\n";
    out += "BPM: " + TEString::FromFloat(Config.BPM) + "\n";
    out += "TimeSignature: " + TEString::FromInt(Config.TimeSigNumerator) + "/" +
           TEString::FromInt(Config.TimeSigDenominator) + "\n";
    out += "Key: " + Config.MusicalKey + "\n";
    out += "DurationBeats: " + TEString::FromFloat(Config.DurationBeats) + "\n";
    for (size_t i = 0; i < Config.Tracks.Size(); ++i)
    {
        const SoundTrackConfig &t = Config.Tracks[i];
        out += "Track: " + t.TrackName + " | " + t.InstrumentAssetPath + " | " + TEString::FromFloat(t.Gain) + " | " +
               TEString::FromFloat(t.Pan) + " | " + TEString::FromFloat(t.ReverbSend) + "\n";
    }
    for (size_t i = 0; i < Config.Events.Size(); ++i)
    {
        const SoundScoreEvent &ev = Config.Events[i];
        out += "Note: " + ev.TrackName + " | " + MidiToNoteName(ev.MidiNote) + " | " +
               TEString::FromFloat(ev.StartBeat) + " | " + TEString::FromFloat(ev.DurationBeats) + " | " +
               TEString::FromFloat(ev.Velocity) + "\n";
    }
    for (size_t i = 0; i < Config.Automations.Size(); ++i)
    {
        const SoundScoreAutomation &au = Config.Automations[i];
        out += "Automation: " + au.TrackName + " | " + au.ParamName + " | " + TEString::FromFloat(au.StartBeat) +
               " | " + TEString::FromFloat(au.EndBeat) + " | " + TEString::FromFloat(au.StartValue) + " | " +
               TEString::FromFloat(au.EndValue) + "\n";
    }
    if (!Config.TScriptSource.IsEmpty())
    {
        out += "---TSCRIPT---\n";
        out += Config.TScriptSource;
    }
    return TEFileSystem::WriteAllText(filePath, out);
}

bool SoundScoreEngine::LoadFromFile(const TEString &filePath)
{
    if (!TEFileSystem::Exists(filePath))
        return false;
    m_SourceDirectory = filePath.GetParentPath();
    Config.Tracks.Clear();
    Config.Events.Clear();
    Config.Automations.Clear();
    bool inScript = false;
    TEString scriptAccum;
    TEFileSystem::ForEachLine(filePath,
                              [&](const TEString &rawLine) -> bool
                              {
                                  if (inScript)
                                  {
                                      scriptAccum += rawLine + "\n";
                                      return true;
                                  }
                                  TEString line = TrimSeq(rawLine);
                                  if (line == "---TSCRIPT---")
                                  {
                                      inScript = true;
                                      return true;
                                  }
                                  if (line.IsEmpty() || line.StartsWith("//") || line.StartsWith("#"))
                                      return true;
                                  size_t colon = line.Find(":");
                                  if (colon == TEString::npos)
                                      return true;
                                  TEString key = TrimSeq(line.Substr(0, colon));
                                  TEString val = TrimSeq(line.Substr(colon + 1));

                                  if (key == "SoundScore")
                                      Config.Name = val;
                                  else if (key == "BPM")
                                      Config.BPM = static_cast<float32>(atof(val.c_str()));
                                  else if (key == "TimeSignature")
                                  {
                                      TEArray<TEString> ts = SplitSeqChar(val, "/");
                                      if (ts.Size() >= 2)
                                      {
                                          int32 num = atoi(ts[0].c_str());
                                          int32 den = atoi(ts[1].c_str());
                                          if (num > 0)
                                              Config.TimeSigNumerator = num;
                                          if (den > 0)
                                              Config.TimeSigDenominator = den;
                                      }
                                  }
                                  else if (key == "Key")
                                      Config.MusicalKey = val;
                                  else if (key == "DurationBeats")
                                      Config.DurationBeats = static_cast<float32>(atof(val.c_str()));
                                  else if (key == "Track")
                                  {
                                      TEArray<TEString> parts = SplitSeqPipe(val);
                                      if (parts.Size() >= 2)
                                      {
                                          SoundTrackConfig t;
                                          t.TrackName = parts[0];
                                          t.InstrumentAssetPath = parts[1];
                                          if (parts.Size() >= 3)
                                              t.Gain = static_cast<float32>(atof(parts[2].c_str()));
                                          if (parts.Size() >= 4)
                                              t.Pan = static_cast<float32>(atof(parts[3].c_str()));
                                          if (parts.Size() >= 5)
                                              t.ReverbSend = static_cast<float32>(atof(parts[4].c_str()));
                                          Config.Tracks.Add(t);
                                      }
                                  }
                                  else if (key == "Note")
                                  {
                                      TEArray<TEString> parts = SplitSeqPipe(val);
                                      if (parts.Size() >= 4)
                                      {
                                          float32 vel = (parts.Size() >= 5)
                                                            ? static_cast<float32>(atof(parts[4].c_str()))
                                                            : 0.85f;
                                          AddNote(parts[0], parts[1], static_cast<float32>(atof(parts[2].c_str())),
                                                  static_cast<float32>(atof(parts[3].c_str())), vel);
                                      }
                                  }
                                  else if (key == "Chord")
                                  {
                                      TEArray<TEString> parts = SplitSeqPipe(val);
                                      if (parts.Size() >= 4)
                                      {
                                          TEArray<TEString> notes = SplitSeqChar(parts[1], ",");
                                          float32 vel = (parts.Size() >= 5)
                                                            ? static_cast<float32>(atof(parts[4].c_str()))
                                                            : 0.85f;
                                          AddChord(parts[0], notes, static_cast<float32>(atof(parts[2].c_str())),
                                                   static_cast<float32>(atof(parts[3].c_str())), vel);
                                      }
                                  }
                                  else if (key == "Automation")
                                  {
                                      TEArray<TEString> parts = SplitSeqPipe(val);
                                      if (parts.Size() >= 6)
                                      {
                                          AddAutomation(parts[0], parts[1],
                                                        static_cast<float32>(atof(parts[2].c_str())),
                                                        static_cast<float32>(atof(parts[3].c_str())),
                                                        static_cast<float32>(atof(parts[4].c_str())),
                                                        static_cast<float32>(atof(parts[5].c_str())));
                                      }
                                  }
                                  return true;
                              });
    Config.TScriptSource = scriptAccum;
    return true;
}

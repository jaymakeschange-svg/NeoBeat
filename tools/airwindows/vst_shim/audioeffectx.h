// A stand-in for the few parts of a VST 2 plugin's base class that Airwindows' LinuxVST sources use, so
// those originals compile unchanged beside NeoBeat's ports for the null tests (tools/airwindows). Written
// for that purpose alone: it holds a sample rate and accepts the calls a plugin's constructor makes. It is
// not the VST SDK and contains nothing from it.
#pragma once

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#define __audioeffect__

typedef int32_t VstInt32;
typedef void* audioMasterCallback;
enum VstPlugCategory { kPlugCategEffect = 1 };
enum { kVstMaxProgNameLen = 24, kVstMaxParamStrLen = 8, kVstMaxVendorStrLen = 64, kVstMaxProductStrLen = 64,
       kVstMaxEffectNameLen = 32 };

inline void vst_strncpy (char* dst, const char* src, int n) { std::strncpy (dst, src, (size_t) n); dst[n] = 0; }
inline void float2string (float v, char* text, int n) { std::snprintf (text, (size_t) n + 1, "%f", v); }
inline void int2string (VstInt32 v, char* text, int n) { std::snprintf (text, (size_t) n + 1, "%d", (int) v); }

class AudioEffect
{
public:
    virtual ~AudioEffect() = default;
};

class AudioEffectX : public AudioEffect
{
public:
    AudioEffectX (audioMasterCallback, int /*programs*/, int /*parameters*/) {}
    double getSampleRate() { return sampleRate; }
    void setSampleRate (double s) { sampleRate = s; }
    void setNumInputs (int) {}
    void setNumOutputs (int) {}
    void setUniqueID (unsigned long) {}
    void canProcessReplacing (bool = true) {}
    void canDoubleReplacing (bool = true) {}
    void programsAreChunks (bool = true) {}

private:
    double sampleRate = 44100.0;
};

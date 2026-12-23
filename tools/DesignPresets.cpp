// Preset Design from the command line, through the whole plugin: a folder is listened to, sixty candidates are made, and
// the ones asked for are played the way the room plays them and written as WAV. Linux, headless, for checking and for
// making clips. Built with -DNEOBEAT_SNAPSHOT=ON.
//
//   NeoBeatDesign <folder> <outdir> <vibe | vibe+vibe | surprise> [far 0..1] [seed] [how many] [seconds] [bpm]
//
// It prints what each one measures: its loudness (BS.1770, gated), its peak, how its spectrum is shared out, and what
// it costs to play.
#include <juce_audio_utils/juce_audio_utils.h>
#include "../Source/plugin/PresetDesigner.h"
#include "../Source/neobeat/shared/Loudness.h"
#include <cstdio>

namespace
{
constexpr double kRate = 48000.0;
constexpr int kBlock = 512;

// integrated loudness (ITU-R BS.1770-4): 400 ms blocks, gated at -70 LUFS and 10 LU under what is left
double integrated (const juce::AudioBuffer<float>& b)
{
    const int n = b.getNumSamples(), W = (int) (0.4 * kRate), H = W / 4;
    std::vector<double> e ((size_t) n + 1, 0.0);
    nbk::Biquad sh, hp; nbk::kWeighting (kRate, sh, hp);
    for (int ch = 0; ch < 2; ++ch)
    {
        double s1 = 0, s2 = 0, h1 = 0, h2 = 0;
        for (int i = 0; i < n; ++i)
        {
            const double v = b.getSample (ch, i), y = sh.b0 * v + s1; s1 = sh.b1 * v - sh.a1 * y + s2; s2 = sh.b2 * v - sh.a2 * y;
            const double z = hp.b0 * y + h1; h1 = hp.b1 * y - hp.a1 * z + h2; h2 = hp.b2 * y - hp.a2 * z;
            e[(size_t) i + 1] += z * z;
        }
    }
    for (int i = 1; i <= n; ++i) e[(size_t) i] += e[(size_t) i - 1];
    std::vector<double> p; for (int t = 0; t + W <= n; t += H) p.push_back ((e[(size_t) (t + W)] - e[(size_t) t]) / W);
    auto lufs = [] (double x) { return -0.691 + 10.0 * std::log10 (std::max (1.0e-12, x)); };
    auto mean = [&] (double gate) { double s = 0; int c = 0; for (double x : p) if (lufs (x) > gate) { s += x; ++c; } return c > 0 ? s / c : 1.0e-12; };
    return lufs (mean (lufs (mean (-70.0)) - 10.0));
}
// shares of the energy under 150 Hz, up to 2 kHz and above, by two one-pole splits (enough to compare candidates by)
std::array<double, 3> shares (const juce::AudioBuffer<float>& b)
{
    std::array<double, 3> s {}; float a = 0, m = 0; const float ka = 1.0f - std::exp (-6.2831853f * 150.0f / (float) kRate), km = 1.0f - std::exp (-6.2831853f * 2000.0f / (float) kRate);
    float a2 = 0, m2 = 0;
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const float x = 0.5f * (b.getSample (0, i) + b.getSample (1, i));
        a += ka * (x - a); a2 += ka * (a - a2); m += km * (x - m); m2 += km * (m - m2);
        s[0] += a2 * a2; s[1] += (m2 - a2) * (m2 - a2); s[2] += (x - m2) * (x - m2);
    }
    const double t = s[0] + s[1] + s[2] + 1.0e-12; for (auto& v : s) v /= t;
    return s;
}
bool writeWav (const juce::File& f, const juce::AudioBuffer<float>& b)
{
    f.deleteFile();
    juce::WavAudioFormat wav; std::unique_ptr<juce::FileOutputStream> out (f.createOutputStream());
    if (out == nullptr) return false;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (out.get(), kRate, 2, 24, {}, 0));
    if (w == nullptr) return false;
    out.release();
    return w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}
bool finish (PresetDesigner& d)
{
    for (int i = 0; i < 6000 && d.busy() != PresetDesigner::Busy::No; ++i) { juce::Thread::sleep (10); d.poll(); }
    return d.busy() == PresetDesigner::Busy::No;
}
}

int main (int argc, char** argv)
{
    if (argc < 4) { std::printf ("NeoBeatDesign <folder> <outdir> <vibe | vibe+vibe | surprise> [far] [seed] [how many] [seconds] [bpm]\n"); return 2; }
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File folder = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]), out = juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]);
    out.createDirectory();
    // its own settings and presets, so nothing of the user's is touched
    auto st = shared::Settings::load(); st.presetFolder = out.getChildFile ("presets").getFullPathName(); st.save();
    auto proc = std::make_unique<NeoBeatProcessor>();
    proc->setPlayConfigDetails (0, 2, kRate, kBlock);
    proc->prepareToPlay (kRate, kBlock);
    proc->renderer().stop();                       // what it would prepare is prepared here instead
    PresetDesigner d (*proc);
    auto t0 = juce::Time::getMillisecondCounterHiRes();
    d.listen (folder);
    if (! finish (d)) { std::printf ("listening did not finish\n"); return 1; }
    const auto& h = d.heard();
    std::printf ("%d files, %d of use, %d cut out of long ones (%s), in %.0f ms:", h.files, h.usable, h.cuts, d.choices.cuts ? "used by every vibe" : "for the vibes that cut", juce::Time::getMillisecondCounterHiRes() - t0);
    for (int p = 0; p < nsd::kParts; ++p) std::printf (" %s %d", nsd::partName (p), h.parts[(size_t) p]);
    std::printf ("\n");
    for (const auto& a : h.aside) std::printf ("  set aside: %s, %s\n", a.first.toRawUTF8(), a.second.toRawUTF8());
    d.choices.surprise = juce::String (argv[3]) == "surprise";
    d.choices.vibes = juce::StringArray::fromTokens (argv[3], "+", "");
    d.choices.far = argc > 4 ? (float) std::atof (argv[4]) : 0.5f;
    d.seed = argc > 5 ? std::strtoull (argv[5], nullptr, 10) : 1;
    const int count = argc > 6 ? std::atoi (argv[6]) : 10; const double seconds = argc > 7 ? std::atof (argv[7]) : 12.0;
    if (argc > 8 && std::atof (argv[8]) > 0) { d.choices.tempo = 1; d.choices.bpm = (float) std::atof (argv[8]); }
    t0 = juce::Time::getMillisecondCounterHiRes();
    d.design();
    if (! finish (d)) { std::printf ("designing did not finish\n"); return 1; }
    int saved = 0; for (const auto& k : d.row) saved += k.file.existsAsFile() ? 1 : 0;
    std::printf ("%d candidates in %.0f ms, %d saved\n", (int) d.row.size(), juce::Time::getMillisecondCounterHiRes() - t0, saved);
    for (int i = 0; i < count && i < (int) d.row.size(); ++i)
    {
        const auto& c = d.row[(size_t) i].c;
        proc->auditionRun.store (false);
        juce::AudioBuffer<float> buf (2, kBlock); juce::MidiBuffer midi;
        for (int k = 0; k < 190; ++k) { midi.clear(); proc->processBlock (buf, midi); }       // the last one's tail
        d.play (i);
        proc->auditionRun.store (false); midi.clear(); proc->processBlock (buf, midi);
        proc->renderer().renderNow (*proc->renderInputs(), (float) kRate);
        d.play (i); proc->renderer().renderNow (*proc->renderInputs(), (float) kRate);
        const int total = (int) (seconds * kRate);
        juce::AudioBuffer<float> all (2, total); all.clear();
        double busy = 0.0;
        for (int pos = 0; pos < total; pos += kBlock)
        {
            midi.clear();
            const auto t = juce::Time::getMillisecondCounterHiRes();
            proc->processBlock (buf, midi);
            busy += juce::Time::getMillisecondCounterHiRes() - t;
            const int n = std::min (kBlock, total - pos);
            for (int ch = 0; ch < 2; ++ch) all.copyFrom (ch, pos, buf, ch, 0, n);
        }
        const auto s = shares (all);
        writeWav (out.getChildFile (juce::String (i + 1).paddedLeft ('0', 2) + ".wav"), all);
        juce::String fx; for (const auto& e : c.effects) fx << " " << juce::String (e.what); for (const auto& ch : c.chains) for (const auto& e : ch.effects) fx << " " << juce::String (e.first);
        std::printf ("%2d %-18s %-14s %3.0f  score %.2f  %6.1f LUFS  peak %5.1f dB  low %2.0f mid %2.0f high %2.0f %%  %4.1f%% cpu  est %.1f %.1f  %s |%s\n", i + 1, c.vibe.c_str(), c.family.c_str(), (double) c.bpm, (double) c.score,
                     integrated (all), 20.0 * std::log10 (std::max (1.0e-6f, all.getMagnitude (0, total))), 100 * s[0], 100 * s[1], 100 * s[2], 100.0 * busy / (1000.0 * seconds), (double) c.loud, (double) c.peak, c.parent.c_str(), fx.toRawUTF8());
        std::fflush (stdout);
    }
    d.putBack();
    return 0;
}

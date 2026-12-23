#include "PresetDesigner.h"
#include "ProjectIO.h"
#include "../engine/StockLoudness.h"
#include "../neobeat/shared/LearnerStore.h"
#include <thread>

using nsd::Candidate;

namespace
{
constexpr int kMostFiles = 500;                    // more than this is picked from evenly, folder by folder
constexpr double kMostSeconds = 30.0;              // how much of a long file is heard
constexpr int kMostCuts = 6;                       // hits cut out of one long file
const char* const kSoundFiles = NeoBeatProcessor::kSoundFiles;
int partOfSound (const nsd::Sound& s) { return nsd::partOf ((int) (std::max_element (s.roles.begin(), s.roles.end()) - s.roles.begin())); }
float get (const std::map<std::string, float>& v, const char* k, float otherwise) { const auto f = v.find (k); return f == v.end() ? otherwise : f->second; }
// a length in beats, moved to the nearest note value a drummer would count
double noteValue (float wholeNotes)
{
    static const double beats[] = { 0.125, 1.0 / 6.0, 0.25, 1.0 / 3.0, 0.5, 0.75, 1.0, 1.5, 2.0 };
    double best = beats[0]; for (double b : beats) if (std::fabs (std::log2 (b / (4.0 * wholeNotes))) < std::fabs (std::log2 (best / (4.0 * wholeNotes)))) best = b;
    return best;
}
nb::BounceParams bounceOf (const nsd::EffectPick& e, float swing, float pan)
{
    nb::BounceParams p;
    p.rate.tempo = true; p.rate.beats = noteValue (get (e.v, "first", 0.25f)); p.rate.swing = swing;
    p.gridBeats = noteValue (get (e.v, "grid", 0.0625f));
    p.bounciness = juce::jlimit (0.2f, 0.95f, get (e.v, "bouncy", 0.7f)); p.speed = juce::jlimit (0.0f, 1.0f, get (e.v, "speed", 0.3f));
    p.panRandom = juce::jlimit (0.0f, 1.0f, get (e.v, "pan", 0.5f)); p.panCenter = pan; p.seed = e.seed;
    return p;
}
// one of the reverbs or delays, its knobs set by the names a vibe uses for them
nb::TabEffect chainEffect (const std::string& id, const std::map<std::string, float>& v, int place, uint32_t seed)
{
    int kind = 0;
    const auto want = juce::String (id).toLowerCase();
    if (want == "any") kind = 1 + (int) (seed % (uint32_t) (nb::kNumTabKinds - 1));
    else for (int k = 1; k < nb::kNumTabKinds; ++k) if (want == juce::String (nb::tabKinds()[(size_t) k].id).toLowerCase()) kind = k;
    auto e = nb::newTabEffect (kind, place);
    if (kind == 0) return e;
    for (int i = 0; i < nb::kTabKnobs - 1; ++i)
    {
        const auto& k = nb::tabKinds()[(size_t) kind].knobs[(size_t) i];
        const auto f = v.find (juce::String (k.name).toLowerCase().toStdString());
        if (f == v.end()) continue;
        if (k.show == nb::TabShow::Time)
        {
            int best = 0; for (int t = 0; t < nb::kTabTimes; ++t) if (std::fabs (nb::tabTimes()[(size_t) t].beats - 4.0f * f->second) < std::fabs (nb::tabTimes()[(size_t) best].beats - 4.0f * f->second)) best = t;
            e.p[(size_t) i] = nb::tabTimeKnob (best);
        }
        else e.p[(size_t) i] = juce::jlimit (0.0f, 1.0f, f->second);
    }
    return e;
}
}

PresetDesigner::PresetDesigner (NeoBeatProcessor& p) : juce::Thread ("NeoBeat Preset Design"), proc (p)
{
    taste.load (tasteFile().getFullPathName().toStdString());
}
PresetDesigner::~PresetDesigner() { stopThread (20000); }

juce::File PresetDesigner::tasteFile() { return shared::dir().getChildFile ("vibe ratings.txt"); }
juce::File PresetDesigner::vibeFolder() { return shared::dir().getChildFile ("Vibes"); }

std::vector<nsd::Vibe> PresetDesigner::vibes (juce::String* trouble)
{
    auto out = nsd::builtInVibes();
    for (auto& v : out)
    {
        const auto f = vibeFolder().getChildFile (juce::String (v.name) + ".txt");
        if (! f.existsAsFile()) continue;
        nsd::Vibe mine; std::string bad;
        if (nsd::readVibe (f.loadFileAsString().toStdString(), mine, bad)) { mine.name = v.name; mine.id = v.id; v = mine; }
        else bad = "it needs a name and patterns, so NeoBeat's own is used";
        if (! bad.empty() && trouble != nullptr) *trouble << (trouble->isEmpty() ? "" : "\n") << f.getFileName() << ": " << juce::String (bad);
    }
    return out;
}
bool PresetDesigner::writeVibeFiles()
{
    if (! vibeFolder().createDirectory()) return false;
    for (const auto& t : nsd::vibeTexts())
    {
        nsd::Vibe v; std::string bad;
        if (! nsd::readVibe (t, v, bad)) continue;
        const auto f = vibeFolder().getChildFile (juce::String (v.name) + ".txt");
        if (! f.exists() && ! f.replaceWithText (juce::String (t), false, false, "\r\n")) return false;
    }
    return true;
}

// A sound's name, short enough for a card: files from Freesound begin with a number and who made them.
juce::String PresetDesigner::soundName (int sound) const
{
    if (sound < 0 || sound >= (int) sounds.size()) return {};
    const juce::String n (sounds[(size_t) sound].name);
    const auto number = n.upToFirstOccurrenceOf ("__", false, false);
    if (number.isEmpty() || ! number.containsOnly ("0123456789")) return n;
    const auto rest = n.fromFirstOccurrenceOf ("__", false, false).fromFirstOccurrenceOf ("__", false, false);
    return rest.isEmpty() ? n : rest;
}

// ------------------------------------------------------------------ the thread
void PresetDesigner::run()
{
    const nb::NoTinyNumbers noTiny;
    if (job.load() == (int) Busy::Listening) runListen();
    else if (job.load() == (int) Busy::Designing) runDesign();
}

PresetDesigner::Audio PresetDesigner::read (juce::AudioFormatManager& formats, const juce::File& file, double mostSeconds, double* wholeSeconds)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0) return nullptr;
    if (wholeSeconds != nullptr) *wholeSeconds = (double) reader->lengthInSamples / reader->sampleRate;
    const int len = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * mostSeconds));
    juce::AudioBuffer<float> b ((int) std::max (1u, reader->numChannels), len);
    if (! reader->read (&b, 0, len, 0, true, true)) return nullptr;
    auto d = std::make_shared<nb::SampleData>();
    d->sampleRate = (float) reader->sampleRate; d->path = file.getFullPathName().toStdString();
    const float* right = b.getNumChannels() > 1 ? b.getReadPointer (1) : b.getReadPointer (0);
    d->left.assign (b.getReadPointer (0), b.getReadPointer (0) + len); d->right.assign (right, right + len);
    for (auto* ch : { &d->left, &d->right }) for (auto& x : *ch) if (! std::isfinite (x)) x = 0.0f;
    return d;
}

void PresetDesigner::listen (const juce::File& folder)
{
    if (busy() != Busy::No || ! folder.isDirectory()) return;
    stopThread (20000);
    wanted = folder;
    { const juce::ScopedLock sl (nbkstore::lock()); learner = NeoBeatProcessor::learner(); }      // a copy: the window may teach the other meanwhile
    done.store (0.0f); job.store ((int) Busy::Listening);
    startThread();
}

void PresetDesigner::runListen()
{
    Heard h; h.folder = wanted;
    auto found = wanted.findChildFiles (juce::File::findFiles, true, kSoundFiles);
    found.sort();
    h.files = found.size();
    if (found.size() > kMostFiles)
    {   // evenly: the same share of every stretch of the sorted list, so every subfolder is heard from
        juce::Array<juce::File> some;
        for (int i = 0; i < kMostFiles; ++i) some.add (found[(int) ((juce::int64) i * found.size() / kMostFiles)]);
        found.swapWith (some);
    }
    h.looked = found.size();
    struct Item { std::vector<nsd::Sound> s; std::vector<Audio> a; };
    std::vector<Item> items ((size_t) found.size());
    std::atomic<int> next { 0 }, finishedFiles { 0 };
    auto work = [&]
    {
        juce::AudioFormatManager formats; formats.registerBasicFormats();
        for (int i = next.fetch_add (1); i < found.size() && ! threadShouldExit(); i = next.fetch_add (1))
        {
            const auto& f = found.getReference (i);
            auto& it = items[(size_t) i];
            const auto name = f.getFileNameWithoutExtension().toStdString(), path = f.getFullPathName().toStdString();
            double whole = 0.0;
            const auto d = read (formats, f, kMostSeconds, &whole);
            nsd::Sound s;
            if (d == nullptr) { s.name = name; s.path = path; s.aside = "could not be read"; }
            else s = nsd::measure (name, path, d->left, d->right, d->sampleRate);
            const bool tooLong = d != nullptr && s.aside.rfind ("too long", 0) == 0, longOne = tooLong || (d != nullptr && s.aside.rfind ("a loop", 0) == 0);
            if (tooLong) s.aside = ("too long for a one-shot (" + juce::String (whole, 1) + " s)").toStdString();
            it.s.push_back (s); it.a.push_back (s.aside.empty() ? d : nullptr);
            // a long recording: its clearest hits, those that are not much the same as one it already gave
            if (longOne)
                for (const auto& hit : nsd::hitsInside (d->left, d->right, d->sampleRate, 2 * kMostCuts))
                {
                    if ((int) it.s.size() > kMostCuts) break;
                    const auto from = (juce::int64) (hit.from * d->sampleRate), to = (juce::int64) (hit.to * d->sampleRate);
                    const auto key = ("cut:" + juce::String (from) + "-" + juce::String (to) + ":" + f.getFullPathName()).toStdString();
                    const auto part = NeoBeatProcessor::cutFrom (d, from, to, key);
                    if (part == nullptr) continue;
                    auto c = nsd::measure (name + " hit " + std::to_string (it.s.size()), key, part->left, part->right, part->sampleRate);
                    c.cut = true;
                    bool different = c.aside.empty();
                    for (const auto& o : it.s) if (o.cut) different = different && nbk::distance (o.x, c.x) > 0.2f;
                    if (different) { it.s.push_back (c); it.a.push_back (part); }
                }
            if (const int n = (int) it.s.size() - 1; n > 0) it.s.front().aside += (n == 1 ? std::string ("; one hit") : "; " + std::to_string (n) + " hits") + " cut out of it";
            done.store ((float) (finishedFiles.fetch_add (1) + 1) / (float) std::max (1, found.size()));
        }
    };
    std::vector<std::thread> hands;
    for (int k = 1; k < juce::jlimit (1, 4, juce::SystemStats::getNumCpus() - 1); ++k) hands.emplace_back ([&work] { const nb::NoTinyNumbers noTiny; work(); });
    work();
    for (auto& t : hands) t.join();
    if (threadShouldExit()) return;
    std::vector<nsd::Sound> all; std::vector<Audio> kept;
    for (auto& it : items)
        for (size_t k = 0; k < it.s.size(); ++k)
        {
            auto& s = it.s[k];
            if (s.f.valid) nsd::place (s, learner);
            if (! s.aside.empty()) h.aside.push_back ({ juce::String (s.name), juce::String (s.aside) });
            else if (s.cut) { ++h.cuts; ++h.cutParts[(size_t) partOfSound (s)]; }
            else { ++h.usable; ++h.parts[(size_t) partOfSound (s)]; }
            all.push_back (std::move (s)); kept.push_back (std::move (it.a[k]));
        }
    const std::lock_guard<std::mutex> g (lock);
    finished = Finished(); finished.heard = true; finished.h = std::move (h); finished.sounds = std::move (all); finished.audio = std::move (kept);
}

nsd::Request PresetDesigner::request() const
{
    nsd::Request r;
    r.every = vibes(); r.surprise = choices.surprise; r.far = juce::jlimit (0.0f, 1.0f, choices.far);
    for (const auto& n : choices.vibes) for (const auto& v : r.every) if (n.equalsIgnoreCase (juce::String (v.name))) r.vibes.push_back (v);
    r.cuts = choices.cuts;
    r.bpm = choices.tempo == 1 ? choices.bpm : choices.tempo == 2 ? hostBpm : 0.0f;
    r.seed = seed != 0 ? seed : (uint64_t) juce::Random::getSystemRandom().nextInt64();
    return r;
}
void PresetDesigner::design()
{
    if (busy() != Busy::No || ! ready()) return;
    stopThread (20000);
    hostBpm = (float) proc.displayBpm.load();
    asked = request(); known = taste; likeCard = -1;
    done.store (0.0f); job.store ((int) Busy::Designing);
    startThread();
}
void PresetDesigner::moreLike (int card)
{
    if (busy() != Busy::No || card < 0 || card >= (int) row.size()) return;
    stopThread (20000);
    hostBpm = (float) proc.displayBpm.load();
    asked = request(); known = taste; likeCard = card; likeThis = row[(size_t) card].c;
    nextId = 0; for (const auto& r : row) nextId = std::max (nextId, r.c.id + 1);
    done.store (0.0f); job.store ((int) Busy::Designing);
    startThread();
}
void PresetDesigner::runDesign()
{
    // `sounds` and `audio` are the editor's thread's, which leaves them alone while this runs
    nsd::Designer d;
    d.sounds = sounds; d.taste = known; d.req = asked;
    d.onProgress = [this] (int i, int of) { done.store (0.1f * (float) i / (float) of); return ! threadShouldExit(); };
    std::vector<Candidate> made = likeCard >= 0 ? d.relatives (likeThis, kMore, asked.seed, nextId) : d.design (kCount);
    if (threadShouldExit()) return;
    std::vector<Card> cards;
    for (auto& c : made) { Card k; k.c = std::move (c); cards.push_back (std::move (k)); }
    std::vector<Audio> got; balance (cards, got);
    if (threadShouldExit()) return;
    // the ten best save themselves, in the order they stand in the row
    int saved = 0;
    for (auto& k : cards)
        if (k.c.best && ! threadShouldExit())
        {
            juce::String err; juce::File f;
            if (write (k.c, f, err, &got)) k.file = f;
            done.store (0.8f + 0.2f * (float) ++saved / (float) kBest);
        }
    if (threadShouldExit()) return;
    const std::lock_guard<std::mutex> g (lock);
    finished = Finished(); finished.cards = true; finished.row = std::move (cards); finished.audio = std::move (got); finished.after = likeCard;
}

bool PresetDesigner::poll()
{
    if (busy() == Busy::No || isThreadRunning()) return false;
    {
        const std::lock_guard<std::mutex> g (lock);
        if (finished.heard)
        {
            putBack();
            listened = std::move (finished.h); sounds = std::move (finished.sounds); audio = std::move (finished.audio);
            choices.cuts = listened.cuts > 0 && listened.usable < kEnough;      // a folder of recordings has little else to give
            row.clear(); playing = -1;
            auto st = shared::Settings::load(); st.importFolder = listened.folder.getFullPathName(); st.save();
        }
        if (finished.cards)
        {
            if (finished.after < 0) { putBack(); row = std::move (finished.row); playing = -1; }
            else
            {
                int at = (int) row.size();                       // beside the one they are like, wherever it stands by now
                for (size_t i = 0; i < row.size(); ++i) if (row[i].c.id == likeThis.id) at = (int) i + 1;
                row.insert (row.begin() + at, std::make_move_iterator (finished.row.begin()), std::make_move_iterator (finished.row.end()));
                if (playing >= at) playing += (int) finished.row.size();
            }
            for (size_t i = 0; i < finished.audio.size() && i < audio.size(); ++i) if (audio[i] == nullptr) audio[i] = finished.audio[i];
            // only the sounds a candidate holds stay in memory; another is read again if it is wanted
            std::vector<char> used (sounds.size(), 0);
            for (const auto& k : row) for (const auto& l : k.c.lanes) if (l.sound >= 0 && l.sound < (int) used.size()) used[(size_t) l.sound] = 1;
            for (size_t i = 0; i < audio.size(); ++i) if (! used[i]) audio[i].reset();
        }
        finished = Finished();
    }
    job.store ((int) Busy::No); done.store (0.0f);
    return true;
}

// ------------------------------------------------------------------ the levels, by what is heard
// (the designer names one of the four older kits: rubber, metal, latex or learned. The newer kit of its kind plays: Karatejaq,
// Iron Yard, Latex Room, PVCBlock. The tester's edition has one)
static int ownKit (const nsd::Candidate& c)
{
    static constexpr int newer[] = { nb::kFirstKit, nb::kFirstKit + 3, nb::kFirstKit + 4, nb::kFirstKit + 2 };
    return nb::kTester ? nb::kCleanKit : newer[juce::jlimit (0, 3, c.own)];
}
// NeoBeat's own on a lane the folder has nothing for: its kit's, or a sound of the city, set level with the folder's.
std::pair<int, float> PresetDesigner::stockFor (const Candidate& c, int l) const
{
    const auto& lib = proc.library();
    int sound = nb::kitPadSettings (lib, ownKit (c), l).sound;
    if (! nb::kTester && l == 15 && c.city)
    {
        static const char* city[] = { "forge/horn", "forge/clank_bell", "forge/hat_iron", "forge/brake_stab", "forge/train_door" };
        sound = std::max (0, lib.find (city[c.seed % 5]));
    }
    return { sound, juce::jlimit (-9.0f, 14.0f, nbk::kKitLoudness - nb::loudnessOfStock (lib.sounds[(size_t) sound].id)) };
}
// A lane struck once, at full, with everything its settings do to it: drive, hollow, an algorithm and a place change how
// loud a sound is by more than can be guessed from the sound alone.
static nsd::Designer::LaneHeard strike (nb::PadVoice& voice, const nb::Library& lib, const nb::PadSettings& ps, const nb::PadAlgo& algo, float sr)
{
    nsd::Designer::LaneHeard h;
    voice.algoSpec = algo.type > 0 ? &algo : nullptr; voice.algoOffset = 0.0f;
    nb::VoicePlacement vp; vp.place = ps.place;
    voice.start (lib, 0, ps, 1.0f, 1u, 1u, vp);
    nbk::Biquad sh, hp; nbk::kWeighting (sr, sh, hp);
    double s[2][4] = {};
    const int slice = (int) (0.01f * sr);
    float peak = 0.0f; double most = 0.0;
    for (int k = 0; k < 200 && voice.isActive(); ++k)
    {
        double e = 0.0;
        for (int i = 0; i < slice; ++i)
        {
            float x[2] = { 0.0f, 0.0f }; voice.render (x[0], x[1]);
            for (int ch = 0; ch < 2; ++ch)
            {
                peak = std::max (peak, std::fabs (x[ch]));
                double* m = s[ch]; const double v = (double) x[ch];
                const double y = sh.b0 * v + m[0]; m[0] = sh.b1 * v - sh.a1 * y + m[1]; m[1] = sh.b2 * v - sh.a2 * y;
                const double z = hp.b0 * y + m[2]; m[2] = hp.b1 * y - hp.a1 * z + m[3]; m[3] = hp.b2 * y - hp.a2 * z;
                e += z * z;
            }
        }
        h.run.push_back ((float) (e / slice)); most = std::max (most, e / slice);
        if (k > 25 && e / slice < 1.0e-6 * most) break;                                // 60 dB down: the rest is not heard
    }
    voice.kill();
    double w = 0.0, loudest = 0.0;
    for (size_t i = 0; i < h.run.size(); ++i) { w += h.run[i]; if (i >= 40) w -= h.run[i - 40]; loudest = std::max (loudest, w / 40.0); }
    if (! std::isfinite (loudest) || loudest <= 0.0) return {};
    h.lufs = (float) (-0.691 + 10.0 * std::log10 (loudest)); h.peakDb = 20.0f * std::log10 (std::max (1.0e-6f, peak));
    return h;
}
void PresetDesigner::balance (std::vector<Card>& cards, std::vector<Audio>& got)
{
    juce::AudioFormatManager formats; formats.registerBasicFormats();
    got.resize (sounds.size());
    for (const auto& k : cards) for (const auto& l : k.c.lanes) if (l.sound >= 0 && got[(size_t) l.sound] == nullptr) got[(size_t) l.sound] = audioOf (l.sound, formats, nullptr);
    std::vector<float> rms (got.size(), 0.05f); for (size_t i = 0; i < got.size(); ++i) if (got[i] != nullptr) rms[i] = NeoBeatProcessor::rmsOf (*got[i]);
    const auto& lib = proc.library();
    std::atomic<int> next { 0 }, ready { 0 };
    auto work = [&]
    {
        constexpr float sr = 48000.0f;
        nb::ForgePool forges; forges.prepare (sr, 2); auto voice = std::make_unique<nb::PadVoice>(); voice->prepare (sr, nb::RateTables::of (lib.tables.rubbers, sr), forges);
        for (int i = next.fetch_add (1); i < (int) cards.size() && ! threadShouldExit(); i = next.fetch_add (1))
        {
            auto& c = cards[(size_t) i].c;
            std::array<nsd::Designer::LaneHeard, nsd::kLanes> h;
            for (int l = 0; l < nsd::kLanes; ++l)
            {
                const auto& p = c.lanes[(size_t) l];
                if (nsd::Designer::heard (c, l) <= 0.0f) continue;
                nb::PadSettings ps; ps.tune = p.v[nsd::Tune]; ps.decay = p.v[nsd::Decay]; ps.tone = p.v[nsd::Tone]; ps.drive = p.v[nsd::Drive]; ps.hollow = p.v[nsd::Hollow]; ps.evolve = p.v[nsd::Evolve];
                ps.pan = p.v[nsd::Pan]; ps.width = p.v[nsd::Width]; ps.space = p.space; ps.place = p.place;
                if (p.sound >= 0)
                {
                    ps.sample = got[(size_t) p.sound]; ps.sampleRms = rms[(size_t) p.sound]; ps.useSample = ps.sample != nullptr;
                    if (! ps.useSample) continue;
                }
                else { const auto own = stockFor (c, l); ps.sound = own.first; ps.levelDb = own.second; if (ps.space <= 0.0f && lib.sounds[(size_t) ps.sound].hasRoom) ps.space = -1.0f; }
                nb::PadAlgo algo; algo.type = p.algo; algo.amount = p.algoAmount; algo.mix = p.algoMix;
                h[(size_t) l] = strike (*voice, lib, ps, algo, sr);
            }
            nsd::Designer::settle (c, h);
            done.store (0.1f + 0.7f * (float) (ready.fetch_add (1) + 1) / (float) cards.size());
        }
    };
    std::vector<std::thread> hands;
    for (int k = 1; k < juce::jlimit (1, 4, juce::SystemStats::getNumCpus() - 1); ++k) hands.emplace_back ([&work] { const nb::NoTinyNumbers noTiny; work(); });
    work();
    for (auto& t : hands) t.join();
}

// ------------------------------------------------------------------ a candidate as a preset
std::unique_ptr<juce::XmlElement> PresetDesigner::stateOf (const Candidate& c) const
{
    std::map<juce::String, float> v;
    auto xml = std::make_unique<juce::XmlElement> (proc.apvts.state.getType().toString());
    for (auto* prm : proc.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm)) v[rp->getParameterID()] = rp->convertFrom0to1 (rp->getDefaultValue());
    v["tempo"] = c.bpm; v["swing"] = c.swing; v["scene"] = 0.0f;

    auto P = std::make_unique<nb::Project>();
    P->inUse = 1;
    auto* smp = new juce::XmlElement ("SAMPLES");
    for (int l = 0; l < nb::kNumPads; ++l)
    {
        const auto& p = c.lanes[(size_t) l]; auto& tone = P->lanes[(size_t) l];
        const juce::String pre = "p" + juce::String (l + 1) + "_";
        float level = p.levelDb;
        if (p.sound >= 0 && p.sound < (int) sounds.size()) smp->setAttribute ("p" + juce::String (l), juce::String (sounds[(size_t) p.sound].path));
        else { const auto own = stockFor (c, l); v[pre + "sound"] = (float) own.first; level += own.second; }
        v[pre + "tune"] = p.v[nsd::Tune]; v[pre + "decay"] = p.v[nsd::Decay]; v[pre + "tone"] = p.v[nsd::Tone]; v[pre + "drive"] = p.v[nsd::Drive];
        v[pre + "hollow"] = p.v[nsd::Hollow]; v[pre + "evolve"] = p.v[nsd::Evolve]; v[pre + "pan"] = p.v[nsd::Pan]; v[pre + "width"] = p.v[nsd::Width];
        v[pre + "level"] = level; v[pre + "choke"] = (float) p.choke; v[pre + "bands"] = p.bands;
        tone.hollowOn = p.v[nsd::Hollow] > 0.0f;
        tone.spaceOn = p.space > 0.0f; if (tone.spaceOn) tone.space = p.space;
        if (p.sound < 0 || p.sound >= (int) sounds.size()) proc.spaceWithSound (tone, (int) v[pre + "sound"], -1);      // a stock sound's own room
        tone.place = p.place;
        if (p.algo > 0) { auto& a = P->mod.algos[(size_t) l]; a.type = p.algo; a.amount = p.algoAmount; a.mix = p.algoMix; }
    }
    // ---- the effects on hits and lanes
    int bounces = 0;
    for (const auto& e : c.effects)
    {
        const float pan = c.lanes[(size_t) e.lane].v[nsd::Pan];
        if (e.what == "bounce" && e.step < 0)
        {
            if (bounces >= nb::kNumSlots) continue;
            auto& b = P->bd[(size_t) bounces++];
            b.on = true; b.src = { nb::SourceKind::Pad, e.lane }; b.p = bounceOf (e, c.swing, pan); b.level = get (e.v, "level", 0.5f); b.replace = false;
            continue;
        }
        if (e.what == "warble")
        {   // the drawn layer: long wavering marks where the tonal hit falls, made of grains of that hit
            auto& q = P->matrix.seq; const auto& pat = c.scenes.front();
            q = nb::SeqPreset(); q.name = "Warble"; q.engine = nb::MarkEngine::Smp; q.samplePad = e.lane; q.bars = juce::jlimit (1, 32, pat.bars());
            q.grid = 0; q.scale = 3; q.root = std::max (0, c.root); q.level = get (e.v, "level", 0.5f);
            int n = 0;
            for (int s = 0; s < pat.length && n < 8; ++s)
                if (pat.steps[(size_t) e.lane][(size_t) s].vel > 0)
                {
                    nb::Mark m; m.type = nb::MarkType::Warble; m.start = (float) s; m.length = 5.0f + (float) ((e.seed >> n) & 3u); m.row = 10 + 2 * (int) ((e.seed >> (2 * n)) & 3u);
                    m.depth = get (e.v, "depth", 35.0f); m.rate = 4.0f + 0.7f * (float) ((e.seed >> n) & 7u); m.inertia = 0.25f; m.level = 0.7f; m.pan = -pan;
                    q.marks.push_back (m); ++n;
                }
            P->inUse |= 4;
            continue;
        }
        if (e.step < 0) continue;
        nb::OneShotCell cell; cell.pad = e.lane; cell.scene = e.scene; cell.step = e.step;
        if (e.what == "bounce") cell.fx = nb::CellFx::bouncing (bounceOf (e, c.swing, pan));
        else if (e.what == "canyon")
        {   // a box canyon: the walls are far, and they answer for a while
            auto b = bounceOf (e, c.swing, pan); b.distStart = 6.0f; b.distEnd = 34.0f; b.panRandom = 0.9f; b.room = 0.7f; b.tail = 1.1f; b.wet = get (e.v, "level", 0.8f);
            cell.fx = nb::CellFx::bouncing (b);
        }
        else if (e.what == "friction")
        {
            nb::StretchParams s; s.stretch = juce::jlimit (1.0f, 32.0f, get (e.v, "stretch", 4.0f)); s.rate.swing = c.swing; s.gateBeats = noteValue (get (e.v, "gate", 0.25f)); s.decayMs = 180.0f; s.seed = e.seed;
            cell.fx = nb::CellFx::friction (s); cell.span = 4;
        }
        else
        {   // one of the Matrixxxer's: found by its id, its main control from the height, its tail kept short enough for a loop
            int fx = -1; const auto& all = nb::matrixFxInfo(); for (size_t i = 0; i < all.size(); ++i) if (e.what == all[i].id) fx = (int) i;
            if (fx < 0) continue;
            cell.fx = nb::CellFx::library ((nb::MatrixFx) fx); cell.fx.settings.seed = e.seed;
            const auto& ps = all[(size_t) fx].params;
            for (size_t i = 0; i < ps.size() && i < cell.fx.settings.p.size(); ++i) if (juce::String (ps[i].name) == "tail") cell.fx.settings.p[i] = std::min (cell.fx.settings.p[i], 1.4f);
            nb::applyHeight (cell.fx, juce::jlimit (0.0f, 1.0f, get (e.v, "height", 0.5f)));
        }
        cell.height = nb::heightOf (cell.fx);
        P->matrix.oneShot.cells.push_back (cell);
    }
    // ---- the reverbs and delays over the whole sequence
    auto& tab = P->tabFx[(size_t) nb::kLayerDrums];
    for (size_t i = 0; i < c.chains.size() && i < (size_t) nb::kTabChains; ++i)
    {
        auto& ch = tab.chains[i]; ch.levelDb = juce::jlimit (-40.0f, 0.0f, c.chains[i].levelDb);
        for (size_t k = 0; k < c.chains[i].effects.size() && k < (size_t) nb::kTabSlots; ++k)
            ch.slots[k] = chainEffect (c.chains[i].effects[k].first, c.chains[i].effects[k].second, (int) k, (uint32_t) (c.seed >> (8 * i)) & 0xffffu);
    }
    // ---- what moves
    for (const auto& r : c.routes) P->mod.routes.push_back ({ r.source == "velocity" ? nb::ModSrc::Velocity : nb::ModSrc::Random, r.dest, juce::jlimit (-1.0f, 1.0f, r.depth) });
    P->mod.randScope = nb::Scope::Pad;                                    // a new pitch on every hit
    for (size_t i = 0; i < c.levers.size() && i < (size_t) nb::kLevers; ++i)
    {
        auto& l = P->levers[i]; l.name = c.levers[i].name; l.targets.clear();
        for (const auto& t : c.levers[i].targets) l.targets.push_back ({ t.first, t.second });
    }
    // ---- the scenes in turn, and the keys that choose between them
    auto addKey = [&P] (const char* name, nb::ZoneSource src, int index, int note)
    {
        nb::Zone z; z.name = name; z.src = src; z.index = index; z.loKey = z.hiKey = z.root = note; z.loVel = 1; z.hiVel = 127;
        P->keymap.zones.push_back (z);
    };
    if (! c.chain.empty())
    {
        P->song.chainOn = true; P->song.numLinks = (int) std::min (c.chain.size(), P->song.chain.size());
        for (int i = 0; i < P->song.numLinks; ++i) P->song.chain[(size_t) i] = c.chain[(size_t) i];
    }
    if (c.scenes.size() > 1) { addKey ("Order", nb::ZoneSource::Scene, 0, kOrderKey); addKey ("Chaos", nb::ZoneSource::Scene, 1, kOrderKey + 1); }
    if (c.jackKey) addKey ("IDM Jack", nb::ZoneSource::Jack, 0, kOrderKey + 2);

    for (const auto& [id, x] : v) { auto* e = xml->createNewChildElement ("PARAM"); e->setAttribute ("id", id); e->setAttribute ("value", (double) x); }
    auto* scenes = xml->createNewChildElement ("SCENES"); scenes->setAttribute ("edit", 0);
    nb::Pattern empty; empty.length = c.scenes.front().length;
    for (int s = 0; s < nb::kNumScenes; ++s)
    {
        auto* se = scenes->createNewChildElement ("SCENE"); se->setAttribute ("index", s);
        io::writePattern (*se, s < (int) c.scenes.size() ? c.scenes[(size_t) s] : empty);
    }
    auto* meta = xml->createNewChildElement ("META");
    meta->setAttribute ("preset", -1); meta->setAttribute ("kit", ownKit (c)); meta->setAttribute ("version", nb::kVersion);
    xml->addChildElement (smp);
    xml->addChildElement (io::toXml (*P).release());
    NeoBeatProcessor::writeJack (*xml, nsr::JackSettings(), false, 0xffffu);
    bc::BandsState bands; bands.dsp.length = c.bandsLength;
    if (c.bandsClimb != 0) { bands.dsp.sideOffset = juce::jlimit (-15, 15, c.bandsClimb); bands.dsp.sideFeedback = 0.3f; }
    NeoBeatProcessor::writeBands (*xml, bands);
    return xml;
}

juce::String PresetDesigner::baseName (const Candidate& c) const
{
    auto folder = listened.folder.getFileName().trim();
    if (folder.length() > 28) folder = folder.substring (0, 28).trim();
    return (folder.isEmpty() ? juce::String ("Design") : folder) + " " + juce::String (c.vibe);
}
NeoBeatProcessor::PresetInfo PresetDesigner::infoOf (const Candidate& c) const
{
    NeoBeatProcessor::PresetInfo i;
    i.genre = juce::String (c.family); i.tempo = c.bpm; i.swing = c.swing;
    auto tag = [] (const std::string& s) { return juce::String (s).toLowerCase().replaceCharacter (' ', '-'); };
    i.tags = juce::StringArray::fromTokens (juce::String (c.vibe).toLowerCase().replace (" + ", " "), " ", "");
    i.tags.addIfNotAlreadyThere (tag (c.family)); i.tags.add (juce::String (juce::roundToInt (c.bpm)) + "bpm"); i.tags.add ("designed"); i.tags.add ("drums"); i.tags.add ("samples");
    if (! c.chains.empty()) i.tags.add ("effects");
    i.notes = "Designed from " + listened.folder.getFileName() + ": " + juce::String (c.vibe) + ", its rhythm after " + juce::String (c.parent) + ".";
    if (c.scenes.size() > 1) i.notes << " Scene A is order, scene B chaos: they take turns; the World lever or the keys " << juce::MidiMessage::getMidiNoteName (kOrderKey, true, true, 3) << " and " << juce::MidiMessage::getMidiNoteName (kOrderKey + 1, true, true, 3) << " hold one of them.";
    if (c.jackKey) i.notes << " Hold " << juce::MidiMessage::getMidiNoteName (kOrderKey + 2, true, true, 3) << " for IDM Jack.";
    i.layers.add ("drums"); for (const auto& e : c.effects) if (e.what == "warble") i.layers.addIfNotAlreadyThere ("matrixxxer");
    return i;
}

PresetDesigner::Audio PresetDesigner::audioOf (int sound, juce::AudioFormatManager& formats, const std::vector<Audio>* also) const
{
    const auto i = (size_t) sound;
    if (sound < 0 || i >= sounds.size()) return nullptr;
    if (also != nullptr && i < also->size() && (*also)[i] != nullptr) return (*also)[i];
    if (i < audio.size() && audio[i] != nullptr) return audio[i];
    // let go of since: read again
    if (formats.getNumKnownFormats() == 0) formats.registerBasicFormats();
    const juce::String key (sounds[i].path);
    if (! key.startsWith ("cut:")) return read (formats, juce::File (key), kMostSeconds);
    const auto rest = key.substring (4), range = rest.upToFirstOccurrenceOf (":", false, false);
    return NeoBeatProcessor::cutFrom (read (formats, juce::File (rest.fromFirstOccurrenceOf (":", false, false)), kMostSeconds), range.upToFirstOccurrenceOf ("-", false, false).getLargeIntValue(),
                                      range.fromFirstOccurrenceOf ("-", false, false).getLargeIntValue(), sounds[i].path);
}
std::map<std::string, PresetDesigner::Audio> PresetDesigner::audioFor (const Candidate& c, const std::vector<Audio>* also) const
{
    std::map<std::string, Audio> out;
    juce::AudioFormatManager formats;
    for (const auto& l : c.lanes)
        if (l.sound >= 0 && l.sound < (int) sounds.size() && out.count (sounds[(size_t) l.sound].path) == 0)
            if (auto a = audioOf (l.sound, formats, also)) out[sounds[(size_t) l.sound].path] = a;
    return out;
}

juce::File PresetDesigner::numbered (const juce::String& base)
{
    const auto folder = shared::Settings::load().presets();
    folder.createDirectory();
    const auto stem = juce::File::createLegalFileName (base);
    for (int k = 1; k < 10000; ++k)
        if (const auto f = folder.getChildFile (stem + " " + juce::String (k).paddedLeft ('0', 2) + ".NJQ"); ! f.exists()) return f;
    return folder.getNonexistentChildFile (stem, ".NJQ", false);
}
bool PresetDesigner::write (const Candidate& c, juce::File& file, juce::String& error, const std::vector<Audio>* also) const
{
    file = numbered (baseName (c));
    auto state = stateOf (c);
    auto info = infoOf (c); info.name = file.getFileNameWithoutExtension();
    const auto held = audioFor (c, also);
    auto kit = std::make_unique<njq::Kit>();
    NeoBeatProcessor::kitFromState (*kit, *state, info.name, proc.library(), held);
    kit->category = info.genre;
    return NeoBeatProcessor::writePresetFile (file, info, *kit, std::move (state), held, error);
}

// ------------------------------------------------------------------ trying, opening, saving, rating
bool PresetDesigner::play (int card, bool top)
{
    if (card < 0 || card >= (int) row.size()) return false;
    if (snapshot == nullptr)
    {
        snapshot = proc.stateXml(); proc.keepForHost (snapshot.get()); snapNjq = proc.currentNjq; snapName = proc.presetName;
        proc.browsing = true;
    }
    const auto& c = row[(size_t) card].c;
    for (auto& [key, a] : audioFor (c)) proc.take (a);
    auto xml = stateOf (c);
    proc.applyState (*xml, NeoBeatProcessor::Apply::Audition);
    playing = card;
    if (top) proc.fromTheTop.store (true);
    if (! proc.hostSynced.load()) proc.auditionRun.store (true);
    return true;
}
void PresetDesigner::stop() { proc.auditionRun.store (false); }
void PresetDesigner::putBack()
{
    if (snapshot == nullptr) return;
    proc.auditionRun.store (false);
    proc.applyState (*snapshot, NeoBeatProcessor::Apply::Audition);
    proc.endAudition();
    proc.currentNjq = snapNjq; proc.presetName = snapName;
    snapshot.reset(); proc.keepForHost (nullptr); playing = -1;
    proc.browsing = false;
    proc.projectChanged();
}
bool PresetDesigner::open (int card, juce::String& error)
{
    if (card < 0 || card >= (int) row.size()) { error = "That candidate is not there any more."; return false; }
    putBack();                                     // what was there is what undo goes back to
    const auto k = row[(size_t) card];
    for (auto& [key, a] : audioFor (k.c)) proc.take (a);
    auto xml = stateOf (k.c);
    proc.applyState (*xml, NeoBeatProcessor::Apply::Preset);
    proc.currentNjq = k.file.existsAsFile() ? k.file.getFullPathName() : juce::String();
    proc.presetName = k.file.existsAsFile() ? k.file.getFileNameWithoutExtension() : baseName (k.c);
    proc.showStart.store (false);
    return true;
}
bool PresetDesigner::save (int card, juce::String& error)
{
    if (card < 0 || card >= (int) row.size()) { error = "That candidate is not there any more."; return false; }
    auto& k = row[(size_t) card];
    if (k.file.existsAsFile()) return true;        // it has its file already
    juce::File f;
    if (! write (k.c, f, error)) return false;
    k.file = f; proc.addRecent (f);
    if (k.c.stars > 0) rate (card, k.c.stars);     // the browser shows the same stars
    return true;
}
void PresetDesigner::rate (int card, int stars)
{
    if (card < 0 || card >= (int) row.size()) return;
    auto& k = row[(size_t) card];
    k.c.stars = juce::jlimit (0, 5, stars);
    nsd::Designer d; d.sounds = sounds;
    taste.rate (d.rated (k.c, k.c.stars));
    tasteFile().getParentDirectory().createDirectory();
    taste.save (tasteFile().getFullPathName().toStdString());
    if (k.file.existsAsFile())
    {
        auto r = NeoBeatProcessor::loadRatings(); r[k.file.getFileName()].stars = k.c.stars; NeoBeatProcessor::saveRatings (r);
    }
}
void PresetDesigner::remove (int card)
{
    if (card < 0 || card >= (int) row.size()) return;
    if (playing == card) { stop(); playing = -1; } else if (playing > card) --playing;
    if (const auto f = row[(size_t) card].file; f.existsAsFile()) { f.moveToTrash(); NeoBeatProcessor::moveRating (f.getFileName(), {}); }
    row.erase (row.begin() + card);
}

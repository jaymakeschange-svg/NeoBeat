// NeoBeat 3.0 — the plugin processor: host parameters, the scenes, the project, files, presets, undo,
// import, export and state. The sound is the framework-free Workstation; this class feeds it and keeps
// it in sync.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <mutex>
#include <juce_audio_formats/juce_audio_formats.h>
#include "../engine/Export.h"
#include "../engine/Factory.h"
#include "../engine/Kits.h"
#include "../engine/Workstation.h"
#include "../neobeat/shared/Learner.h"
#include "../neobeat/shared/Njq.h"
#include "../neobeat/shared/Chaos.h"

// The four scenes the editor edits and the audio thread plays, shared without locks.
struct PatternStore
{
    static constexpr int kPerScene = nb::Pattern::kTracks * nb::Pattern::kMaxSteps;
    std::vector<std::atomic<uint32_t>> cells = std::vector<std::atomic<uint32_t>> ((size_t) (nb::kNumScenes * kPerScene));
    std::array<std::atomic<int>, nb::kNumScenes> lengths;
    std::array<std::atomic<uint32_t>, nb::kNumScenes> sceneVersion;
    std::atomic<uint32_t> version { 1 };
    std::atomic<int> edit { 0 };      // the scene the editor shows and edits

    PatternStore() { for (auto& l : lengths) l.store (32); for (auto& v : sceneVersion) v.store (1); }

    static uint32_t pack (nb::Step s) noexcept { return (uint32_t) s.vel | ((uint32_t) s.roll << 8) | ((uint32_t) (uint8_t) s.nudge << 16); }
    static nb::Step unpack (uint32_t v) noexcept
    {
        nb::Step s; s.vel = (uint8_t) (v & 0xff); s.roll = (uint8_t) ((v >> 8) & 0xff); s.nudge = (int8_t) (uint8_t) ((v >> 16) & 0xff);
        return s;
    }
    static size_t at (int scene, int track, int step) noexcept { return (size_t) (scene * kPerScene + track * nb::Pattern::kMaxSteps + step); }
    void touch (int scene) noexcept { sceneVersion[(size_t) scene].fetch_add (1, std::memory_order_release); version.fetch_add (1, std::memory_order_release); }

    // ---- the scene being edited
    int scene() const noexcept { return edit.load (std::memory_order_relaxed); }
    int length() const noexcept { return lengths[(size_t) scene()].load(); }
    nb::Step get (int track, int step) const noexcept { return getIn (scene(), track, step); }
    void set (int track, int step, nb::Step s) noexcept { setIn (scene(), track, step, s); }
    void setLength (int len) noexcept { setLengthIn (scene(), len); }
    void load (const nb::Pattern& p) noexcept { loadScene (scene(), p); }
    void snapshot (nb::Pattern& p) const noexcept { snapshotScene (scene(), p); }

    // ---- any scene
    nb::Step getIn (int scene, int track, int step) const noexcept { return unpack (cells[at (scene, track, step)].load (std::memory_order_relaxed)); }
    void setIn (int scene, int track, int step, nb::Step s) noexcept { cells[at (scene, track, step)].store (pack (s), std::memory_order_relaxed); touch (scene); }
    int lengthOf (int scene) const noexcept { return lengths[(size_t) scene].load(); }
    void setLengthIn (int scene, int len) noexcept { lengths[(size_t) scene].store (juce::jlimit (1, nb::Pattern::kMaxSteps, len)); touch (scene); }
    void loadScene (int scene, const nb::Pattern& p) noexcept
    {
        for (int t = 0; t < nb::Pattern::kTracks; ++t)
            for (int s = 0; s < nb::Pattern::kMaxSteps; ++s)
                cells[at (scene, t, s)].store (pack (p.steps[(size_t) t][(size_t) s]), std::memory_order_relaxed);
        lengths[(size_t) scene].store (juce::jlimit (1, nb::Pattern::kMaxSteps, p.length));
        touch (scene);
    }
    void snapshotScene (int scene, nb::Pattern& p) const noexcept
    {
        p.length = lengths[(size_t) scene].load();
        for (int t = 0; t < nb::Pattern::kTracks; ++t)
            for (int s = 0; s < nb::Pattern::kMaxSteps; ++s)
                p.steps[(size_t) t][(size_t) s] = getIn (scene, t, s);
    }
};

class PresetDesigner;
class NeoBeatProcessor final : public juce::AudioProcessor, private juce::Timer
{
    // Declared first: the parameter layout reads the sound library it builds.
    std::unique_ptr<nb::Workstation> ws;

public:
    static constexpr int kPads = nb::kNumPads;
    static constexpr int kPadNoteBase = 36;
    static constexpr int kKeyRoot = 60;
    static constexpr int kRooms = 8;      // SEQUENCER (Drums), MATRIXXXER, LAYERMAX, KEY MAP (Sampler), JACK, FX, MOD, MIX
    static constexpr int kJackRoom = 4;

    NeoBeatProcessor();
    ~NeoBeatProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "NeoBeat"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { for (const auto& t : project.tabFx) if (t.used()) return 12.0; return 2.0; }      // effects on a tab ring on
    int getNumPrograms() override { return (int) nb::patternsHere().size(); }
    int getCurrentProgram() override { return std::max (0, nb::patternPlace (currentPreset.load())); }
    void setCurrentProgram (int index) override { if (index >= 0 && index < getNumPrograms()) onWindowThread ([this, index] { loadPreset (nb::patternsHere()[(size_t) index]); }); }
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- the editor (message thread)
    void loadPreset (int index, bool quiet = false);          // one of the 128 patterns, into the scene being edited
    void loadKit (int index, bool quiet = false);
    void audition (int pad, float velocity) noexcept { ws->audition (pad, velocity); }
    void auditionNote (int note, float velocity, float seconds = 0.0f) noexcept { ws->auditionNote (note, velocity, seconds); }      // seconds: let go by itself after that long
    void auditionNoteOff (int note) noexcept { ws->auditionNoteOff (note); }
    // ---- the frame (step 3): a new instance opens on the start screen; a reopened project, a loaded preset or a
    // default preset skips it. The editor's size is kept with the project (0: fit the screen).
    std::atomic<bool> showStart { true };
    std::atomic<float> editorScale { 0.0f };
    juce::Array<juce::File> recent() const;
    void addRecent (const juce::File& f);
    void midiTest (int lane) noexcept { ws->midiTest (lane); }
    bool loadSample (int pad, const juce::File& file);
    void clearSample (int pad);
    juce::String padName (int pad) const;
    void lookForMissing();                       // sounds that were not there before: a drive plugged in since
    juce::String laneSound (int pad) const;      // the lane's own sound by the name a preset or a set keeps it under; empty: a stock one
    juce::String padGroup (int pad) const;
    bool padUsesSample (int pad) const noexcept { return useSample[(size_t) pad].load(); }
    juce::String paramId (int pad, const char* name) const { return "p" + juce::String (pad + 1) + "_" + name; }
    void setParam (const juce::String& id, float value);
    float getParam (const juce::String& id) const;
    static int whole (float v) noexcept { return (int) std::lround (v); }      // a parameter that counts something: never cut, always the nearest

    // scenes: the one shown is the one played (unless the chain runs)
    int scene() const noexcept { return pattern.scene(); }
    void setScene (int s);
    void copyScene (int from, int to);
    void clearScene (int s);

    // the project: edit it, then call projectChanged()
    nb::Project project;
    void projectChanged();
    std::map<std::string, std::shared_ptr<const nb::SampleData>> files;
    void take (std::shared_ptr<const nb::SampleData> s) { if (s != nullptr) { files[s->path] = s; keepAlive.push_back (s); } }     // a sound already read
    void dropUnusedSounds();        // lets go of the sounds nothing in the project names any more
    std::shared_ptr<const nb::SampleData> loadFile (const juce::File& f);
    int addGridSounds (const juce::Array<juce::File>& sounds, int row);        // from this row down, one to a row; how many could be read
    void rowBackToLane (int row);                                              // that row plays its lane's sound again
    // The sound files a folder is searched for, and that a window for choosing one shows. A Mac reads what an iPhone or its own
    // Voice Memos records as well.
   #if JUCE_MAC
    static constexpr const char* kSoundFiles = "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a;*.caf";
   #else
    static constexpr const char* kSoundFiles = "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3";
   #endif
    static juce::Array<juce::File> soundsIn (const juce::StringArray& dropped);      // the sound files among them, those of a folder in order
    int loadGridFolder (const juce::File& folder);   // returns how many samples
    nb::RenderService& renderer() noexcept { return ws->render(); }
    nb::Workstation& workstation() noexcept { return *ws; }
    void snapshotPattern (nb::Pattern& p) const noexcept { pattern.snapshot (p); }
    std::unique_ptr<nb::RenderInputs> renderInputs() const;

    // ---- undo: one history per room. Call undoCommit after every gesture; what changed since the last
    // call becomes one step in that room's history.
    void undoCommit (int room);
    bool historyBegun() const noexcept { return startupDone; }      // it begins once a new NeoBeat has settled, about half a second in
    uint64_t editStamp() const;                 // the same for as long as nothing an edit can change has changed
    bool browsing = false;          // the browser is trying presets (message thread): no undo steps meanwhile
    // What Ableton saves while a preset is only being tried: what was there before, not the one being tried. Whoever
    // tries sets it (the browser, Preset Design), and takes it away again with null.
    void keepForHost (const juce::XmlElement* before);
    // Preset Design (step 9): made when its room is first opened, and kept, so the row is still there when the window
    // has been closed and opened again.
    PresetDesigner& designer();
    bool canUndo (int room) const { return room >= 0 && room < kRooms && ! history[(size_t) room].undo.empty(); }
    bool canRedo (int room) const { return room >= 0 && room < kRooms && ! history[(size_t) room].redo.empty(); }
    juce::String undoLabel (int room) const { return canUndo (room) ? history[(size_t) room].undo.back().label : juce::String(); }
    int undoDepth (int room) const { return room >= 0 && room < kRooms ? (int) history[(size_t) room].undo.size() : 0; }
    juce::String redoLabel (int room) const { return canRedo (room) ? history[(size_t) room].redo.back().label : juce::String(); }
    void undo (int room);
    void redo (int room);

    // ---- the global randomiser. Spec: docs/DECISIONS.md, "B - the global randomiser".
    //
    // One press rolls every included pad once: all of its own parameters, and the parameters of
    // the effects on its lane. It writes values, deliberately - the randomiser is a destination,
    // for auditioning: press, listen, press again. Each press is one undo step in the JACK room, so
    // rolling past something good costs nothing.
    //
    // Its target list is sixteen pads, one action each, and the same list is IDM Jack's include
    // list: choosing a pad puts all of its parameters in. Jack does NOT use roll() or write
    // anything - the spec requires its parameter chaos to be a per-hit overlay at playback.
    nsr::Chaos chaos;
    void roll();
    void refreshPadTargetNames();                  // pad names follow the sounds loaded on them
    bool padIncluded (int pad) const noexcept;
    void includeAll (bool on);

    // ---- BANDS, the spectral delay on a send. Decisions: docs/DECISIONS.md, "BANDS in NeoBeat"
    // and "Next in the same build". Each lane's send is the host parameter p<N>_bands; ALL is
    // "bands_all". The bank's own settings live here, set by the BANDS window.
    bc::BandsState bandsState;
    void bandsApply() { ws->bandsSettings.write (bandsState); }
    bool bandsRunning() const noexcept { return ws->bandsRunning.load (std::memory_order_relaxed); }

    // ---- IDM Jack. Spec: docs/PROPOSED-FEATURES.md, "IDM Jack"; decisions: docs/DECISIONS.md.
    //
    // The engine is in the workstation, on the audio thread. Here: the panel's settings, and the
    // pass that will play next. ON is the host parameter "jack", so a controller or automation can
    // hold it; the audio thread reads it every block, so engaging is never late by a timer tick.
    // The next pass - its seed, and its settings after self-randomise - is prepared ahead, when the
    // previous one is let go, so it is already waiting when ON arrives.
    nsr::JackSettings jack;                         // what the panel shows
    nsr::JackSettings jackPlaying;                  // what plays: `jack`, self-randomised for this pass
    bool jackLockSeed = false;                      // off: each switch-on a new pass; on: the same again
    void jackApply();                               // settings and include list to the audio thread
    void jackSetHeld (bool on);                     // the panel's ON (sets the host parameter)
    bool jackHeldParam() const noexcept { return jackParam != nullptr && jackParam->load() > 0.5f; }
    int jackState() const noexcept { return ws->jackState.load (std::memory_order_relaxed); }
    int jackBursts() const noexcept { return ws->jackBursts.load (std::memory_order_relaxed); }
    int jackSeized() const noexcept { return ws->jackSeized.load (std::memory_order_relaxed); }
    uint32_t jackMask() const noexcept;

    // ---- .NJQ: a kit and its sequence in one file
    bool saveNjq (const juce::File& file, const juce::String& name, juce::String& error);
    bool loadNjq (const juce::File& file, juce::String& error);
    juce::Array<juce::File> njqFiles() const;         // the preset folder's
    juce::String currentNjq;                           // the last one saved or loaded (for "make this a default?")
    std::atomic<double> suggestedBpm { 0.0 };          // a loaded kit's tempo, when the host keeps its own
    // "make this a default sequence": into the preset folder (so it is listed), and optionally what a new NeoBeat opens with
    bool makeDefault (const juce::File& njq, bool startWithIt, juce::String& error);

    // ---- whole presets (step 7): every layer, the levers, the Stereoroom and their sounds, in one .NJQ
    enum class Apply { Host, Preset, Audition };
    static constexpr uint32_t kLockKit = 1, kLockPattern = 2;      // the browser's Lock
    struct PresetInfo
    {
        juce::String name, type = "preset", genre, notes;          // type: preset, layer or kit
        juce::StringArray tags, layers;
        double tempo = 120.0; float swing = 0.62f;
        int format = 0;
    };
    bool savePreset (const juce::File& file, const PresetInfo& info, juce::String& error);
    bool openPreset (const juce::File& file, Apply how, uint32_t lock, juce::String& error);
    using Sounds = std::map<std::string, std::shared_ptr<const nb::SampleData>>;
    static bool writePresetFile (const juce::File& file, const PresetInfo& info, njq::Kit& kit, std::unique_ptr<juce::XmlElement> state, const Sounds& sounds, juce::String& error);
    static void kitFromState (njq::Kit& kit, const juce::XmlElement& state, const juce::String& name, const nb::Library& lib, const Sounds& sounds);
    static void writeJack (juce::XmlElement& xml, const nsr::JackSettings& jack, bool lockSeed, uint32_t lanes);
    static void writeBands (juce::XmlElement& xml, const bc::BandsState& bands);
    static float rmsOf (const nb::SampleData&);                    // the level a sample is played against
    static std::shared_ptr<const nb::SampleData> cutFrom (std::shared_ptr<const nb::SampleData> whole, juce::int64 from, juce::int64 to, const std::string& key);
    static bool readPresetInfo (const juce::File& file, PresetInfo& info);
    juce::File freePresetFile (const juce::String& name) const;    // the name, or the next free number after it
    static juce::File freeFile (const juce::File& folder, const juce::String& name, const juce::String& ending);      // the same in any folder
    juce::StringArray autoTags() const;
    juce::String presetName;                                       // the whole preset loaded or saved last (empty: a stock pattern)
    std::unique_ptr<juce::XmlElement> stateXml();
    void applyState (juce::XmlElement& xml, Apply how, uint32_t lock = 0);
    void setQuietly (const juce::String& id, float plain, Apply how);
    void endAudition();       // the browser closed without loading: back to what the parameters hold
    struct Rating { int stars = 0; bool favourite = false; };
    using Ratings = std::map<juce::String, Rating>;
    static juce::File ratingsFile();
    static Ratings loadRatings();
    static void saveRatings (const Ratings&);
    static void moveRating (const juce::String& from, const juce::String& to);      // a file's new name; empty: the file is gone
    bool kitIntoLayer (const juce::File& file, int drums, juce::String& error);   // drums -1: a new Drums layer
    bool saveLayer (const juce::File& file, int drums, const PresetInfo& info, juce::String& error);
    bool editPresetInfo (juce::File& file, const PresetInfo& info, juce::String& error);

    // ---- a folder of samples into the lanes
    struct ImportReport { int found = 0, lanes = 0, rows = 0; juce::StringArray lines; };
    ImportReport importFolder (const juce::File& folder, bool pickMostMusical);
    void matchLevel (int pad);                         // bring a lane's sample to the stock sounds' loudness
    void rateLane (int pad, float stars);              // teach the learner
    void teachLane (int pad);                          // "this sound belongs on this lane" (you put it there)
    float laneRating (int pad);
    static nbk::Learner& learner();                    // shared with Batchcut through one file
    static void saveLearner();

    // ---- export the sequencer's pattern
    struct ExportOptions
    {
        juce::File folder; juce::String name = "NeoBeat";
        nb::ExportRange range;
        bool wav = true, stems = false, midi = true, straightMidi = false;
    };
    bool startExport (const ExportOptions&);
    bool exporting() const noexcept { return exportBusy.load(); }
    float exportProgress() const noexcept { return exportDone.load(); }
    juce::String exportResult() const { const juce::ScopedLock l (exportLock); return exportMessage; }
    juce::StringArray exportedFiles() const { const juce::ScopedLock l (exportLock); return exportFiles; }

    // user presets ("keep their samples": referenced files are copied next to the preset)
    static juce::File userRoot();
    juce::StringArray userPresets (const juce::String& section) const;
    bool saveUserPreset (const juce::String& section, const juce::String& name);
    bool loadUserPreset (const juce::String& section, const juce::String& name);

    juce::AudioProcessorValueTreeState apvts;
    PatternStore pattern;

    // ---- the Drums layers after the first (step 4). Drums layer d: 0 is the first (Ableton's lanes, `pattern`),
    // 1..3 are project.drums[d - 1] with their scenes in copyPatterns[d - 1]. The editor works on one at a time
    // through these, whichever it is.
    std::array<PatternStore, nb::kMaxDrums - 1> copyPatterns;
    PatternStore& patternOf (int drums) noexcept { return drums <= 0 || drums > (int) project.drums.size() ? pattern : copyPatterns[(size_t) drums - 1]; }
    float laneValue (int drums, int pad, const char* name) const;
    void setLaneValue (int drums, int pad, const char* name, float value);
    nb::LaneTone& laneTone (int drums, int pad) noexcept { return drums <= 0 || drums > (int) project.drums.size() ? project.lanes[(size_t) pad] : project.drums[(size_t) drums - 1].lanes[(size_t) pad]; }
    int addDrumsLayer();                               // the new layer's index (1..3), or -1 when there are four
    void removeDrumsLayer (int drums);                 // 1..3; the ones after it move up
    void loadKitInto (int drums, int kit);
    // A stock sound made in a room of its own comes with that room: its lane's Space goes on, at the sound's own amount, where it
    // is seen and can be turned down or off. was: the sound before it; Space goes off again with the last one that had a room.
    void spaceWithSound (nb::LaneTone& t, int sound, int was) const;
    void loadPresetInto (int drums, int index);       // a factory pattern into the scene being edited
    bool loadSampleInto (int drums, int pad, const juce::File& file);
    void auditionLane (int drums, int pad, float velocity) noexcept;
    nb::PadSettings laneSettings (int drums, int pad);           // as it sounds now, its own effects laid over it
    juce::String laneName (int drums, int pad) const;
    uint32_t hitCountOf (int drums, int pad) const noexcept;
    int addSamplerLayer();                             // the new Sampler's index (1..3), or -1 when there are four
    void removeSamplerLayer (int sampler);             // 1..3: its zones go with it
    const nb::Library& library() const noexcept { return ws->kit().lib(); }
    std::atomic<int> currentPreset { 0 }, currentKit { 0 }, playStep { -1 }, playScene { 0 }, queuedScene { -1 }, playLink { -1 }, selectedPad { 0 };
    std::atomic<double> displayBpm { 120.0 };
    std::atomic<float> outLevel { 0.0f };              // the output's peak now, 0..1 and over
    std::atomic<bool> auditionRun { false };           // the preset bar's audition: NeoBeat's own transport, briefly
    std::atomic<bool> fromTheTop { false };            // that transport starts again at bar 1 (Preset Design, a new candidate)
    std::atomic<bool> hostSynced { false };
    uint32_t hitCount (int pad) const noexcept { return ws->kit().hitCounter[(size_t) pad].load (std::memory_order_relaxed); }
    uint32_t lateHits() const noexcept { return ws->lateHits(); }

    // Mono tap of the selected pad, for the editor's displays.
    juce::AbstractFifo tapFifo { 16384 };
    std::vector<float> tapBuffer = std::vector<float> (16384, 0.0f);

    void fillKit (njq::Kit& kit, const juce::String& name);
    bool loadKitFile (njq::Kit& kit, const juce::File& file, Apply how, uint32_t lock, juce::String& error);
    void mergeLocked (juce::XmlElement& incoming, const juce::XmlElement& now, uint32_t lock);
private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout (const nb::Library& lib);
    void readParameters() noexcept;
    void pushTap (const float* data, int n) noexcept;
    void timerCallback() override;
    std::array<nb::PadSettings, kPads> padSettingsNow() const;
    nb::PadSettings padSettingsOf (int pad) const;
    nb::PadSettings copySettings (const nb::DrumsCopy&, int pad);
    void reloadProjectFiles();
    void onWindowThread (std::function<void()> what);
    std::recursive_mutex turn;              // whoever saves, opens or changes the whole project for a host has it to himself
    std::unique_ptr<juce::XmlElement> sectionXml (const juce::String& section);
    void applySectionXml (const juce::String& section, const juce::XmlElement& e);
    void setPadSample (int pad, std::shared_ptr<const nb::SampleData> ptr);
    void setLaneSound (int pad, juce::String name);                 // by its kept name: the sound, or the stock one while it cannot be found
    void takeSoundsOf (const juce::File& preset);                   // every sound inside an .NJQ, under the name its state knows it by
    void takeSoundsOf (const njq::Kit& kit);
    bool canReadAgain (const std::string& name) const;
    void laneEffectsOff (int pad);
    void sampleLaneNeutral (int pad);
    void hollowSwitchesFromKnobs();
    std::shared_ptr<const nb::SampleData> resolveSample (const juce::String& key);
    void publishLive();
    void registerPadTargets();
    void rollPad (int pad, gen::Rng& rng);

    // undo
    using Sections = std::map<juce::String, juce::MemoryBlock>;
    struct Entry { juce::String label; Sections before, after; };
    struct History { std::vector<Entry> undo, redo; };
    Sections captureSections();
    void applySections (const Sections&);
    std::array<History, kRooms> history;
    Sections baseline;
    bool baselineValid = false;

    std::vector<nb::Pattern> sceneCopy = std::vector<nb::Pattern> ((size_t) nb::kNumScenes);
    std::array<uint32_t, nb::kNumScenes> seenScene {};
    std::array<std::array<uint32_t, nb::kNumScenes>, nb::kMaxDrums - 1> seenCopyScene {};
    std::unique_ptr<nb::Pattern> copySceneTmp = std::make_unique<nb::Pattern>();      // the audio thread's alone: the window has others on their way
    void publishDrums();
    std::unique_ptr<nb::DrumsLiveState> drumsNow();         // the Drums layers after the first as the engine takes them
    void writeCopyScenes (juce::XmlElement& root);
    void readCopyScenes (const juce::XmlElement& root);
    std::map<std::string, float> copySampleRms;     // measured once per file: publishDrums runs on every knob move
    std::array<std::atomic<float>*, nb::kLevers> leverParams {};
    void shiftLayerMix (int from, int to, int count);
    std::vector<nb::MidiIn> midiIn;
    std::vector<nb::MidiOut> midiOut;
    std::vector<float> tapScratch;
    double sampleRate = 48000.0;
    int maxBlock = 512;
    bool prepared = false;
    bool soundsAwaited = false;             // an export has waited for its sounds (waitForSounds)
    void waitForSounds();

    std::atomic<uint64_t> projectVersion { 1 };
    uint64_t publishedVersion = 0; std::atomic<uint64_t> submittedHash { 0 };
    juce::uint32 lastSubmit = 0;
    int ticks = 0, sinceTidy = 0;
    std::atomic<bool> stateRestored { false };
    bool freshDone = false;
public:
    void startFresh();                          // a new NeoBeat on its start screen: no layer, no sequence (editor's thread)
    static bool startEmpty;                     // a new NeoBeat starts with no layer (the test tools turn it off)
private:
    bool startupDone = false;
    std::atomic<bool> soundLost { false }; int sinceLost = 0;      // a block came out that was not numbers: see processBlock

    std::array<std::atomic<bool>, kPads> useSample {};
    std::array<std::shared_ptr<const nb::SampleData>, kPads> samples {};    // message-thread owner
    std::array<juce::String, kPads> notFound {};                            // a lane's sound whose file is not there now: its name is kept, so it comes back
    juce::String searchedPreset;                                            // the preset already looked through for sounds that are missing
    struct LaneSamples { std::array<std::shared_ptr<const nb::SampleData>, kPads> lane; };
    nb::RtPublisher<LaneSamples> liveSamples;                               // what the audio thread reads, without ever waiting for the editor
    void publishSamples();
    std::array<std::atomic<float>, kPads> sampleRms {};
    std::vector<std::shared_ptr<const nb::SampleData>> keepAlive;           // never freed on the audio thread
    juce::AudioFormatManager formats;

    struct PadParams { std::atomic<float>* sound, * tune, * decay, * tone, * drive, * hollow, * evolve, * pan, * level, * choke, * mute, * width, * bands; };
    std::array<PadParams, kPads> padParams {};
    std::atomic<float>* masterParam = nullptr, * swingParam = nullptr, * tempoParam = nullptr, * modeParam = nullptr, * runParam = nullptr, * sceneParam = nullptr, * jackParam = nullptr, * bandsAllParam = nullptr;
    int jackSeenState = 0;
    uint64_t jackPasses = 0;
    void jackNextPass();

    std::unique_ptr<PresetDesigner> presetDesigner;

    // export (its own thread)
    struct ExportThread;
    std::unique_ptr<ExportThread> exportThread;
    std::atomic<bool> exportBusy { false };
    std::atomic<float> exportDone { 0.0f };
    juce::CriticalSection keptLock;                 // what keepForHost keeps, as Ableton would save it
    juce::MemoryBlock kept;
    juce::CriticalSection exportLock;
    juce::String exportMessage;
    juce::StringArray exportFiles;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NeoBeatProcessor)
};

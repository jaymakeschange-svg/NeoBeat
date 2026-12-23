// NeoBeat 3.1 — Preset Design (step 9), the plugin's side. A folder of one-shots is read on a thread of its own, the
// shared designer (Source/neobeat/shared/PresetDesign.h) makes sixty candidates from what was heard, and this class
// turns a candidate into a preset: a state NeoBeat can play at once, open for good, or save as a numbered file.
//
// Nothing a candidate does reaches Ableton while it is only being tried: it plays the way the browser tries presets,
// and leaving the room puts back what was there. The ten best save themselves (the user, 22 December).
#pragma once

#include "PluginProcessor.h"
#include "../neobeat/shared/PresetDesign.h"
#include <mutex>

class PresetDesigner final : private juce::Thread
{
public:
    explicit PresetDesigner (NeoBeatProcessor&);
    ~PresetDesigner() override;

    // ---------------------------------------------------------------- what to make
    struct Choices
    {
        juce::StringArray vibes;      // one, or two that share the work
        bool surprise = false;        // every candidate draws its own
        float far = 0.5f;             // 0 subtle .. 1 wild
        int tempo = 0;                // 0 the vibe's own, 1 yours, 2 Ableton's
        float bpm = 120.0f;           // yours
        bool cuts = false;            // every vibe may use the hits cut out of long recordings (City always does)
    };
    Choices choices;
    // The fourteen, each replaced by a file of its name in the Vibes folder when there is one. `trouble`: what in those
    // files could not be read, in words.
    static std::vector<nsd::Vibe> vibes (juce::String* trouble = nullptr);
    static juce::File vibeFolder();
    static bool writeVibeFiles();                 // the built-in texts, as files to edit; those already there are left alone

    // ---------------------------------------------------------------- what it is doing
    enum class Busy { No, Listening, Designing };
    Busy busy() const noexcept { return (Busy) job.load(); }
    float progress() const noexcept { return done.load(); }
    // The editor's thread calls this now and then: it takes over what the thread has finished. True: something changed.
    bool poll();

    // ---------------------------------------------------------------- the folder
    void listen (const juce::File& folder);
    struct Heard
    {
        juce::File folder;
        int files = 0, looked = 0, usable = 0, cuts = 0;           // in the folder, listened to, of use, cut out of long ones
        std::array<int, nsd::kParts> parts {}, cutParts {};        // how many of each part of a kit, and among the cut ones
        std::vector<std::pair<juce::String, juce::String>> aside;  // a file, and why it is no use as a one-shot
    };
    const Heard& heard() const noexcept { return listened; }
    bool ready() const noexcept { return listened.usable + listened.cuts > 0; }
    static constexpr int kEnough = 30;            // with fewer one-shots than this, the cut hits join in by themselves

    // ---------------------------------------------------------------- the row
    struct Card { nsd::Candidate c; juce::File file; };             // file: where it is saved, if it is
    std::vector<Card> row;
    static constexpr int kCount = 60, kBest = 10, kMore = 6;
    static constexpr int kOrderKey = 52;          // the keys just over the lanes': order, chaos, IDM Jack
    void design();                                // sixty new ones; the ten best save themselves
    void moreLike (int card);                     // a few like this one, put beside it
    juce::String soundName (int sound) const;     // as it is shown: empty for NeoBeat's own

    int playing = -1;                             // the card NeoBeat is trying
    bool trying() const noexcept { return snapshot != nullptr; }
    bool play (int card, bool fromTheTop = true);
    void stop();                                  // the sound stops; the card stays loaded
    void putBack();                               // what was there before the first one was played
    bool open (int card, juce::String& error);    // into the main window, for good
    bool save (int card, juce::String& error);    // a numbered file in the presets folder
    void rate (int card, int stars);              // 1..5, 0 takes it back; the vibe learns from it
    void remove (int card);                       // out of the row, and its file into the bin if it was saved

    // a candidate as NeoBeat's whole state, and the tags and notes it is saved with
    std::unique_ptr<juce::XmlElement> stateOf (const nsd::Candidate&) const;
    NeoBeatProcessor::PresetInfo infoOf (const nsd::Candidate&) const;
    juce::String baseName (const nsd::Candidate&) const;            // "<folder> <vibe>", before its number

    // the candidates' own seed: a new one for every press, unless a test asks for the same again
    uint64_t seed = 0;
    static juce::File tasteFile();                // what you rated, beside the learner's file

private:
    using Audio = std::shared_ptr<const nb::SampleData>;
    void run() override;
    void runListen();
    void runDesign();
    static Audio read (juce::AudioFormatManager&, const juce::File&, double mostSeconds, double* wholeSeconds = nullptr);
    // the audio of one of the folder's sounds: what is in memory, or else read again (`also`: what the thread has got so far)
    Audio audioOf (int sound, juce::AudioFormatManager&, const std::vector<Audio>* also) const;
    std::map<std::string, Audio> audioFor (const nsd::Candidate&, const std::vector<Audio>* also = nullptr) const;
    std::pair<int, float> stockFor (const nsd::Candidate&, int lane) const;      // NeoBeat's own sound on a lane, and what brings it level
    void balance (std::vector<Card>&, std::vector<Audio>& got);                  // every lane struck once, and the levels set by what is heard
    bool write (const nsd::Candidate&, juce::File& file, juce::String& error, const std::vector<Audio>* also = nullptr) const;
    static juce::File numbered (const juce::String& base);          // "<base> 01", or the next number that is free
    nsd::Request request() const;

    NeoBeatProcessor& proc;
    std::atomic<int> job { 0 };
    std::atomic<float> done { 0.0f };

    // the editor's thread's own
    Heard listened;
    std::vector<nsd::Sound> sounds;
    std::vector<Audio> audio;                     // one per sound; empty: read again when it is needed
    nsd::Taste taste;
    std::unique_ptr<juce::XmlElement> snapshot;   // what was there before trying
    juce::String snapNjq, snapName;
    float hostBpm = 120.0f;

    // what the thread works on, set before it starts and not touched while it runs
    juce::File wanted;
    nsd::Request asked;
    nbk::Learner learner;
    nsd::Taste known;                             // what was rated, as it was when the design began
    int likeCard = -1, nextId = 0;
    nsd::Candidate likeThis;

    // what the thread has finished
    std::mutex lock;
    struct Finished { bool heard = false, cards = false; Heard h; std::vector<nsd::Sound> sounds; std::vector<Audio> audio; std::vector<Card> row; int after = -1; };
    Finished finished;
};

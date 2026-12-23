// NeoBeat 3.1 — sounds drawn as still blocks (the look of 22 December: "the representation of the wave sequence is a bit
// too animated, it could rather look like this"). Every peak of a sound is a thin bright line with a dim block behind it,
// and the louder it is the more bands it reaches; where peaks crowd, the blocks lie over each other and grow bright.
//
// LaneShapes finds the peaks: it strikes a lane once through NeoBeat's own voice, with the lane's settings on, so what is
// drawn is what plays. It works on a thread of its own and only when a lane's settings change.
#pragma once

#include "UI.h"
#include <list>

namespace ui
{
struct Shape
{
    struct Peak { float at = 0.0f, level = 0.0f; bool big = false; };      // seconds in; how loud, 0..1; whether it stands over its neighbours
    std::vector<Peak> peaks;
    float seconds = 0.0f, top = 0.0f;                                      // how long it sounds, and its highest peak at a level of 0 dB
};

class LaneShapes final : private juce::Thread
{
public:
    explicit LaneShapes (NeoBeatProcessor&);
    ~LaneShapes() override;
    // ask how the lanes of a Drums layer sound now, and strike the ones that have changed. True when a picture of them
    // would come out differently from the last time this was asked
    bool look (int drums);
    // a lane's shape (the one it had before while a new one is being found; null when there is none yet), and how strongly
    // it is drawn against the loudest of its kit, 0..1
    const Shape* of (int drums, int pad) const { return last[(size_t) juce::jlimit (0, nb::kMaxDrums - 1, drums)][(size_t) pad].get(); }
    float weight (int drums, int pad) const { return weights[(size_t) juce::jlimit (0, nb::kMaxDrums - 1, drums)][(size_t) pad]; }

private:
    struct Job { uint64_t key = 0; nb::PadSettings ps; nb::PadAlgo algo; };
    void run() override;
    static Shape strike (nb::PadVoice&, const nb::Library&, const Job&);
    NeoBeatProcessor& proc;
    std::mutex lock;
    std::map<uint64_t, std::shared_ptr<const Shape>> known;
    std::list<Job> wanted;
    uint64_t busy = 0;                                                     // the one being struck now
    std::array<std::array<std::shared_ptr<const Shape>, 16>, nb::kMaxDrums> last {};
    std::array<std::array<uint64_t, 16>, nb::kMaxDrums> keys {};
    std::array<std::array<float, 16>, nb::kMaxDrums> weights {};
};

// A row of bands, as wide as the picture is in points of the screen, the same above and below its middle.
class Blocks
{
public:
    Blocks (int widthInPoints, int bands) : w (std::max (1, widthInPoints)), K (bands), cell ((size_t) (w * K * 4), 0.0f) {}
    // x0, perSecond, end and long are in points of the screen
    void add (const Shape&, float x0, float perSecond, float end, float gain, float blockLength, juce::Colour, float line, float fill, bool thin);
    // into a picture whose points are the screen's: the middle at y, each band `bandHeight` high with a gap of `gap` between them
    void draw (juce::Image::BitmapData&, float y, float bandHeight, float gap) const;
private:
    int w, K;
    std::vector<float> cell;                                               // premultiplied red, green, blue and cover
};
} // namespace ui

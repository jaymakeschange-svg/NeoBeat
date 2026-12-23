// NeoBeat 3.0 — the BANDS window: the spectral delay, on a send.
//
// Decisions: docs/DECISIONS.md, "BANDS in NeoBeat - per-pad send" and "Next in the same build".
// A window, opened from the header next to FRICTION and BOUNCE, because that is how NeoBeat's
// effects already open (the user's choice, 27 Nov). The panel inside is the shared BandsRoom -
// the same one the family uses - so nothing about the bank is drawn twice.
//
// What reaches it: each lane's BANDS knob (in the lane's SOUND panel), and ALL here, which sends
// every lane at least that much. A lane at full send sounds the way the bank was set by ear: its
// own sound at the Dry level, the bank over it at Wet.
#include "UI.h"
#include "../neobeat/shared/rooms/BandsRoom.h"

namespace ui
{
class BandsWindow final : public juce::Component, public Part
{
public:
    explicit BandsWindow (Ctx& c)
        : ctx (c),
          room (c.proc.bandsState, [this] { ctx.proc.bandsApply(); },
                [this] { return ctx.proc.workstation().bandsBeat.load (std::memory_order_relaxed); }),
          all (c, "ALL", 0.0f, 1.0f, 0.0f)
    {
        addAndMakeVisible (room);
        addAndMakeVisible (all);
        all.attach (ctx.proc.apvts.getParameter ("bands_all"));
        all.toText = [] (float v) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; };
        all.setTooltip ("Every lane through Bands at least this much, whatever its own send. "
                        "At 0 only the lanes whose Bands knob is up go through.");
        addAndMakeVisible (close);
        close.onClick = [this] { ctx.bandsOpen = false; if (ctx.refreshAll) ctx.refreshAll(); };
    }

    void paint (juce::Graphics& g) override
    {
        glass::on (glass::On::Page); glass::sheet (g, *this, getLocalBounds().toFloat().reduced (3.0f), 20.0f);
        g.setColour (glass::ink (0)); g.setFont (glass::display (20.0f)); g.drawText ("Bands, the spectral delay", 22, 12, 420, 26, juce::Justification::centredLeft);
        // which lanes go through, in words: the knobs that decide it live in another panel
        juce::String lanes;
        const float allV = ctx.proc.apvts.getRawParameterValue ("bands_all")->load();
        if (allV > 0.0f) lanes = "every lane (All at " + juce::String (juce::roundToInt (allV * 100.0f)) + "%)";
        else
            for (int p = 0; p < NeoBeatProcessor::kPads; ++p)
                if (ctx.proc.apvts.getRawParameterValue (ctx.proc.paramId (p, "bands"))->load() > 0.0f)
                    lanes << (lanes.isEmpty() ? "lanes " : ", ") << juce::String (p + 1);
        g.setColour (glass::ink (1)); g.setFont (glass::sans (12.5f));
        g.drawText (lanes.isEmpty() ? juce::String ("No lane sends to it yet: turn up Bands under a lane's knobs, or All")
                                    : "Sending: " + lanes + (ctx.proc.bandsRunning() ? "" : " (idle)"), 22, 38, 760, 20, juce::Justification::centredLeft, true);
    }

    void resized() override
    {
        close.setBounds (getWidth() - 100, 20, 80, 28);
        all.setBounds (getWidth() - 196, 4, 84, 66);
        room.setBounds (10, 72, getWidth() - 20, getHeight() - 80);   // the panel needs 1280 x 736
    }

    void refresh() override { room.refresh(); repaint(); }
    void tick() override
    {
        all.syncFromParam();          // the host or automation can move ALL too
        const bool r = ctx.proc.bandsRunning();
        if (r != lastRunning) { lastRunning = r; repaint(); }
    }
    void mouseDown (const juce::MouseEvent&) override {}   // swallow clicks so the shell under it stays put

private:
    Ctx& ctx;
    bc::BandsRoom room;
    Knob all;
    Pill close { "CLOSE" };
    bool lastRunning = false;
};

std::unique_ptr<juce::Component> makeBandsWindow (Ctx& c) { return std::make_unique<BandsWindow> (c); }
} // namespace ui

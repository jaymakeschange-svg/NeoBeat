// NeoBeat 3.0 - the TONE window: the sound chain every sound passes through, opened from the header beside
// MASTER (the user's design, 18 Dec 2026: "a panel in the plugin next to master volume that has different tone
// modes"). Build step 3 gives it its place in the new top bar; the controls stay as they are here.
//
// The chain, in order: the lanes > Colour > bus compressor > transient designer > disperser > mastering EQ >
// master volume > peak control (Source/dsp/MasterChain.h). Colour, the compressor, the transient designer, the
// EQ and the peak control are Airwindows' BussColors4, Logical4, Point, Stonefire and ClipOnly2.
#include "UI.h"

namespace ui
{
class ToneWindow final : public juce::Component, public Part
{
public:
    explicit ToneWindow (Ctx& c) : ctx (c)
    {
        auto& s = ctx.P().chain;
        // ---- Colour: the eight consoles, and how much of the coloured sound
        for (int m = 0; m < nb::ChainSettings::kColourModes; ++m)
        {
            auto* b = modes.add (new Pill (juce::String (nb::colourModeName (m)).toUpperCase()));
            b->onClick = [this, m] { ctx.P().chain.colourMode = m; ctx.changed (false); syncModes(); };
            b->setTooltip (modeTip (m));
            addAndMakeVisible (b);
        }
        colour = knob ("AMOUNT", 0.0f, 1.0f, s.colourAmount, [] (nb::ChainSettings& x, float v) { x.colourAmount = v; }, percent,
                       "How much of the coloured sound is in the mix. Colour is always on: at 20% it is a light tint.");
        // ---- the bus compressor
        compOn = toggle (s.compOn, [] (nb::ChainSettings& x, bool v) { x.compOn = v; }, "The bus compressor, gluing the whole mix together a little.");
        comp[0] = knob ("THRESHOLD", 0.0f, 1.0f, s.compThreshold, [] (nb::ChainSettings& x, float v) { x.compThreshold = v; }, percent,
                        "How loud the mix must get before the compressor turns it down.");
        comp[1] = knob ("RATIO", 0.0f, 1.0f, s.compRatio, [] (nb::ChainSettings& x, float v) { x.compRatio = v; }, percent,
                        "How hard it turns the loud parts down. Low settings are gentle and hard to hear.");
        comp[2] = knob ("SPEED", 0.0f, 1.0f, s.compSpeed, [] (nb::ChainSettings& x, float v) { x.compSpeed = v; }, percent,
                        "How quickly it reacts and lets go.");
        comp[3] = knob ("MAKEUP", 0.0f, 1.0f, s.compMakeup, [] (nb::ChainSettings& x, float v) { x.compMakeup = v; }, percent,
                        "Gives back the level the compressor took away.");
        comp[4] = knob ("MIX", 0.0f, 1.0f, s.compMix, [] (nb::ChainSettings& x, float v) { x.compMix = v; }, percent,
                        "How much of the compressed sound is in the mix, against the sound as it came in.");
        // ---- the transient designer
        pointOn = toggle (s.transientOn, [] (nb::ChainSettings& x, bool v) { x.transientOn = v; }, "Shapes the start of every hit in the mix.");
        point[0] = knob ("AMOUNT", -1.0f, 1.0f, s.transient, [] (nb::ChainSettings& x, float v) { x.transient = v; }, signedPercent,
                         "Up makes the start of each hit sharper and clearer, down makes it softer.");
        point[1] = knob ("SPEED", 0.0f, 1.0f, s.transientSpeed, [] (nb::ChainSettings& x, float v) { x.transientSpeed = v; }, percent,
                         "How short the part of the hit that it shapes is: faster takes only the very start.");
        point[2] = knob ("CEILING", 0.0f, 12.0f, s.transientCeilingDb, [] (nb::ChainSettings& x, float v) { x.transientCeilingDb = v; },
                         [] (float v) { return juce::String (v, 1) + " dB"; },
                         "The most it may lift any hit, so a sharp attack cannot jump out.");
        // ---- the disperser
        dispOn = toggle (s.disperserOn, [] (nb::ChainSettings& x, bool v) { x.disperserOn = v; },
                         "Smears each hit in time, low notes later than high ones, without changing how loud any of them is.");
        disp[0] = knob ("AMOUNT", 0.0f, 1.0f, s.disperserAmount, [] (nb::ChainSettings& x, float v) { x.disperserAmount = v; },
                        [] (float v) { return juce::String (juce::roundToInt (v * 32.0f)) + " stages"; },
                        "How many filters are stacked: more gives a longer, more audible smear.");
        disp[1] = knob ("FREQUENCY", 20.0f, 20000.0f, s.disperserFrequency, [] (nb::ChainSettings& x, float v) { x.disperserFrequency = v; },
                        [] (float v) { return v >= 1000.0f ? juce::String (v / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; },
                        "The pitch the smear is centred on.", true);
        disp[2] = knob ("PINCH", 0.0f, 1.0f, s.disperserPinch, [] (nb::ChainSettings& x, float v) { x.disperserPinch = v; }, percent,
                        "How narrow the smear is around that pitch: higher is narrower and more pointed.");
        // ---- the mastering EQ
        const auto band = [] (float v) { const int q = juce::roundToInt ((v - 0.5f) * 200.0f); return q == 0 ? juce::String ("flat") : (q > 0 ? "+" : "") + juce::String (q) + "%"; };
        eq[0] = knob ("AIR", 0.0f, 1.0f, s.air, [] (nb::ChainSettings& x, float v) { x.air = v; }, band, "The very top of the sound. Pushed near its end, it adds a bright edge.");
        eq[1] = knob ("FIRE", 0.0f, 1.0f, s.fire, [] (nb::ChainSettings& x, float v) { x.fire = v; }, band, "The middle, where most of a drum's body is.");
        eq[2] = knob ("STONE", 0.0f, 1.0f, s.stone, [] (nb::ChainSettings& x, float v) { x.stone = v; }, band, "The bass. Pushed near its end, it adds warmth you can hear.");
        eq[3] = knob ("RANGE", 0.0f, 1.0f, s.range, [] (nb::ChainSettings& x, float v) { x.range = v; }, percent, "Where the bass ends and the middle begins.");
        addAndMakeVisible (defaults);
        defaults.onClick = [this] { ctx.P().chain = nb::ChainSettings(); ctx.changed (false); refresh(); };
        defaults.setTooltip ("Every setting in this window back to how NeoBeat starts");
        addAndMakeVisible (close);
        close.onClick = [this] { ctx.toneOpen = false; if (ctx.refreshAll) ctx.refreshAll(); };
        syncModes();
    }

    void paint (juce::Graphics& g) override
    {
        glass::on (glass::On::Page); glass::sheet (g, *this, getLocalBounds().toFloat().reduced (3.0f), 20.0f);
        g.setColour (glass::ink (0)); g.setFont (glass::display (20.0f)); g.drawText ("Tone", 22, 12, 200, 26, juce::Justification::centredLeft);
        g.setColour (glass::ink (1)); g.setFont (glass::sans (12.5f));
        g.drawText ("What every sound passes through, in this order: the lanes, Colour, the bus compressor, the transient designer, the disperser, the mastering EQ, the master, and the peak control.", 22, 38, getWidth() - 280, 20, juce::Justification::centredLeft, true);
        for (const auto& gr : groups)
        {
            paintWell (g, gr.area.toFloat());
            g.setColour (glass::ink (0)); g.setFont (glass::display (14.5f)); g.drawText (glass::say (gr.title), gr.area.withHeight (28).withTrimmedLeft (12), juce::Justification::centredLeft, true);
        }
    }

    void resized() override
    {
        close.setBounds (getWidth() - 100, 18, 80, 28);
        defaults.setBounds (getWidth() - 246, 18, 138, 28);
        groups.clear();
        const int top = 70, h = getHeight() - top - 16;
        int x = 16;
        auto group = [&] (const juce::String& title, int w) { groups.push_back ({ title, { x, top, w, h } }); x += w + 10; return juce::Rectangle<int> (x - w - 10, top, w, h); };
        // Colour: the modes in two rows of four, the amount under them
        auto a = group ("COLOUR", 248);
        for (int m = 0; m < modes.size(); ++m) modes[m]->setBounds (a.getX() + 8 + (m % 4) * 58, a.getY() + 34 + (m / 4) * 34, 56, 28);
        colour->setBounds (a.getCentreX() - 39, a.getY() + 108, 78, 90);
        auto b = group ("BUS COMPRESSOR", 234);
        compOn->setBounds (b.getRight() - 58, b.getY() + 5, 48, 20);
        for (int i = 0; i < 5; ++i) comp[i]->setBounds (b.getX() + 4 + (i % 3) * 76, b.getY() + 34 + (i / 3) * 94, 74, 90);
        auto t = group ("TRANSIENT DESIGNER", 234);
        pointOn->setBounds (t.getRight() - 58, t.getY() + 5, 48, 20);
        for (int i = 0; i < 3; ++i) point[i]->setBounds (t.getX() + 4 + i * 76, t.getY() + 34, 74, 90);
        auto d = group ("DISPERSER", 234);
        dispOn->setBounds (d.getRight() - 58, d.getY() + 5, 48, 20);
        for (int i = 0; i < 3; ++i) disp[i]->setBounds (d.getX() + 4 + i * 76, d.getY() + 34, 74, 90);
        auto e = group ("MASTERING EQ", 312);
        for (int i = 0; i < 4; ++i) eq[i]->setBounds (e.getX() + 4 + i * 76, e.getY() + 34, 74, 90);
    }

    void refresh() override
    {
        const auto& s = ctx.P().chain;
        colour->setValue (s.colourAmount);
        compOn->setToggleState (s.compOn, juce::dontSendNotification);
        const float cv[] = { s.compThreshold, s.compRatio, s.compSpeed, s.compMakeup, s.compMix };
        for (int i = 0; i < 5; ++i) comp[i]->setValue (cv[i]);
        pointOn->setToggleState (s.transientOn, juce::dontSendNotification);
        const float pv[] = { s.transient, s.transientSpeed, s.transientCeilingDb };
        for (int i = 0; i < 3; ++i) point[i]->setValue (pv[i]);
        dispOn->setToggleState (s.disperserOn, juce::dontSendNotification);
        const float dv[] = { s.disperserAmount, s.disperserFrequency, s.disperserPinch };
        for (int i = 0; i < 3; ++i) disp[i]->setValue (dv[i]);
        const float ev[] = { s.air, s.fire, s.stone, s.range };
        for (int i = 0; i < 4; ++i) eq[i]->setValue (ev[i]);
        syncModes();
        for (auto* tg : { compOn, pointOn, dispOn }) tg->setButtonText (tg->getToggleState() ? "ON" : "OFF");
        dim();
        repaint();
    }

    void mouseDown (const juce::MouseEvent&) override {}   // swallow clicks so the shell under it stays put

private:
    using Set = void (*) (nb::ChainSettings&, float);
    using SetB = void (*) (nb::ChainSettings&, bool);
    static juce::String percent (float v) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }
    static juce::String signedPercent (float v) { const int q = juce::roundToInt (v * 100.0f); return (q > 0 ? "+" : "") + juce::String (q) + "%"; }

    Knob* knob (const char* label, float lo, float hi, float v, Set set, std::function<juce::String (float)> fmt, const char* tip, bool log = false)
    {
        auto* k = knobs.add (new Knob (ctx, label, lo, hi, v, log));
        k->setValue (v);
        k->onChange = [this, set] (float x) { set (ctx.P().chain, x); ctx.changed (false); };
        k->toText = std::move (fmt);
        k->setTooltip (tip);
        addAndMakeVisible (k);
        return k;
    }
    Pill* toggle (bool on, SetB set, const char* tip)
    {
        auto* b = toggles.add (new Pill (on ? "ON" : "OFF", true));
        b->setToggleState (on, juce::dontSendNotification);
        b->onClick = [this, b, set] { set (ctx.P().chain, b->getToggleState()); b->setButtonText (b->getToggleState() ? "ON" : "OFF"); ctx.changed (false); dim(); };
        b->setTooltip (tip);
        addAndMakeVisible (b);
        return b;
    }
    // a stage that is off shows its knobs faded: they keep their settings for when it is on again
    void dim()
    {
        for (int i = 0; i < 5; ++i) comp[i]->setAlpha (compOn->getToggleState() ? 1.0f : 0.45f);
        for (int i = 0; i < 3; ++i) point[i]->setAlpha (pointOn->getToggleState() ? 1.0f : 0.45f);
        for (int i = 0; i < 3; ++i) disp[i]->setAlpha (dispOn->getToggleState() ? 1.0f : 0.45f);
    }
    void syncModes() { for (int m = 0; m < modes.size(); ++m) modes[m]->setToggleState (m == ctx.P().chain.colourMode, juce::dontSendNotification); }
    static juce::String modeTip (int m)
    {
        // Airwindows names the console each mode is drawn from (BussColors4's own notes)
        static const char* from[] = { "a Focusrite desk", "an SSL desk", "a Neve desk", "an Elation desk", "a Precision 8 desk", "an API desk", "a Calibre desk", "a Manley desk" };
        return juce::String (nb::colourModeName (m)) + ": the colour of " + from[juce::jlimit (0, 7, m)] + ", as Airwindows models it";
    }

    struct Group { juce::String title; juce::Rectangle<int> area; };
    Ctx& ctx;
    juce::OwnedArray<Pill> modes, toggles;
    juce::OwnedArray<Knob> knobs;
    Knob* colour = nullptr;
    Knob* comp[5] {};
    Knob* point[3] {};
    Knob* disp[3] {};
    Knob* eq[4] {};
    Pill* compOn = nullptr;
    Pill* pointOn = nullptr;
    Pill* dispOn = nullptr;
    Pill defaults { "BACK TO DEFAULTS" }, close { "CLOSE" };
    std::vector<Group> groups;
};

std::unique_ptr<juce::Component> makeToneWindow (Ctx& c) { return std::make_unique<ToneWindow> (c); }
} // namespace ui

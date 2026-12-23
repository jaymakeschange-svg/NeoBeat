// NeoBeat 2.0 — the project as XML (host state, user presets). Each struct is described once by a
// visit() that both the writer and the reader walk, so the two can never drift apart.
#pragma once

#include <cmath>

#include <juce_core/juce_core.h>
#include "../engine/Project.h"
#include "../engine/TabFx.h"
#include "../neobeat/shared/NumberIn.h"
#include "../neobeat/shared/PatternXml.h"

namespace io
{
struct Writer
{
    juce::XmlElement& e;
    void operator() (const char* n, float& v) { e.setAttribute (n, (double) v); }
    void operator() (const char* n, double& v) { e.setAttribute (n, v); }
    void operator() (const char* n, int& v) { e.setAttribute (n, v); }
    void operator() (const char* n, bool& v) { e.setAttribute (n, v ? 1 : 0); }
    void operator() (const char* n, uint32_t& v) { e.setAttribute (n, juce::String::toHexString ((int) v)); }
    void operator() (const char* n, std::string& v) { e.setAttribute (n, juce::String (v)); }
};
// A number from a file. What is none (nan, inf) is as good as missing: one of those in a mix silences the track until it
// is loaded again.
using nsr::numberIn;
using nsr::numberOf;
using nsr::keepWithin;
struct Reader
{
    const juce::XmlElement& e;
    void operator() (const char* n, float& v) { v = (float) numberIn (e, n, v); }
    void operator() (const char* n, double& v) { v = numberIn (e, n, v); }
    void operator() (const char* n, int& v) { if (e.hasAttribute (n)) v = e.getIntAttribute (n, v); }
    void operator() (const char* n, bool& v) { if (e.hasAttribute (n)) v = e.getIntAttribute (n, v ? 1 : 0) != 0; }
    void operator() (const char* n, uint32_t& v) { if (e.hasAttribute (n)) v = (uint32_t) e.getStringAttribute (n).getHexValue32(); }
    void operator() (const char* n, std::string& v) { if (e.hasAttribute (n)) v = e.getStringAttribute (n).toStdString(); }
};

template <class V> void visit (nb::RateSpec& r, V& v, const char* pre)
{
    const juce::String p (pre);
    v ((p + "tempo").toRawUTF8(), r.tempo); v ((p + "beats").toRawUTF8(), r.beats); v ((p + "ms").toRawUTF8(), r.ms); v ((p + "swing").toRawUTF8(), r.swing);
}
template <class V> void visit (nb::StretchParams& p, V& v)
{
    visit (p.rate, v, "rate_");
    v ("stretch", p.stretch); v ("creep", p.creep); v ("holdFade", p.holdFade); v ("snap", p.snap); v ("slipMs", p.slipMs); v ("grit", p.grit); v ("tear", p.tear);
    v ("tape", p.tape); v ("attackMs", p.attackMs); v ("wet", p.wet); v ("seed", p.seed); v ("peel", p.peel); v ("freeze", p.freeze);
    v ("screechHz", p.screechHz); v ("adhesive", p.adhesive); v ("grainMs", p.grainMs); v ("rasp", p.rasp); v ("roll", p.roll);
    v ("rollBody", p.rollBody); v ("rollSize", p.rollSize); v ("strip", p.strip); v ("width", p.width); v ("gateBeats", p.gateBeats);
    v ("gateMs", p.gateMs); v ("decayMs", p.decayMs); v ("rush", p.rush); v ("panRandom", p.panRandom); v ("drive", p.drive); v ("lowCut", p.lowCut);
}
template <class V> void visit (nb::StretchLine& l, V& v)
{
    v ("on", l.on); v ("fLo", l.fLo); v ("fHi", l.fHi); v ("edge", l.edge); v ("offset", l.offset); v ("tilt", l.tilt); v ("spray", l.spray); v ("level", l.level); v ("pan", l.pan);
}
template <class V> void visit (nb::BounceParams& p, V& v)
{
    visit (p.rate, v, "rate_");
    v ("gridBeats", p.gridBeats); v ("gridMs", p.gridMs); v ("bounciness", p.bounciness); v ("maxBounces", p.maxBounces); v ("distStart", p.distStart);
    v ("distEnd", p.distEnd); v ("speed", p.speed); v ("panRandom", p.panRandom); v ("panCenter", p.panCenter); v ("width", p.width);
    v ("room", p.room); v ("wet", p.wet); v ("tail", p.tail); v ("seed", p.seed); v ("space", p.space); v ("around", p.around);
    v ("surface", p.surface); v ("ring", p.ring); v ("size", p.size); v ("climb", p.climb); v ("lowCut", p.lowCut); v ("duck", p.duck);
}
// the bounces placed by hand: "which:side:distance", for those alone
inline juce::String placedBounces (const nb::BounceParams& p)
{
    juce::StringArray a;
    for (int k = 0; k < nb::BounceParams::kPlaced; ++k) if (p.placed (k)) a.add (juce::String (k) + ":" + juce::String (p.panAt[(size_t) k]) + ":" + juce::String (p.distAt[(size_t) k]));
    return a.joinIntoString (" ");
}
inline void placeBounces (nb::BounceParams& p, const juce::String& s)
{
    p.panAt = {}; p.distAt = {};
    for (const auto& t : juce::StringArray::fromTokens (s, " ", ""))
    {
        const auto q = juce::StringArray::fromTokens (t, ":", ""); const int k = q[0].getIntValue(); if (q.size() != 3 || k < 0 || k >= nb::BounceParams::kPlaced) continue;
        p.panAt[(size_t) k] = (uint8_t) juce::jlimit (0, 255, q[1].getIntValue()); p.distAt[(size_t) k] = (uint8_t) juce::jlimit (0, 255, q[2].getIntValue());
    }
}

// what a window listens to: a lane, a Layermax row or a node that can be there
inline nb::SlotSource sourceIn (int kind, int index)
{
    nb::SlotSource s; s.kind = (nb::SourceKind) juce::jlimit (0, 3, kind);
    s.index = juce::jlimit (0, s.kind == nb::SourceKind::Pad ? nb::kNumPads - 1 : s.kind == nb::SourceKind::GridRow ? nb::GridPattern::kSize - 1 : 1 << 20, index);
    return s;
}

inline juce::XmlElement* writeFx (juce::XmlElement& parent, const char* tag, const nb::CellFx& c0)
{
    nb::CellFx c = c0;
    auto* e = parent.createNewChildElement (tag);
    e->setAttribute ("kind", (int) c.kind);
    e->setAttribute ("fx", (int) c.fx);
    if (c.kind == nb::CellFx::Library)
    {
        juce::String s; for (float x : c.settings.p) s << juce::String (x, 5) << " ";
        e->setAttribute ("p", s.trim());
        e->setAttribute ("seed", (int) c.settings.seed);
    }
    if (c.kind == nb::CellFx::FrictionStretchFx)
    {
        auto* f = e->createNewChildElement ("FS"); Writer w { *f }; visit (c.stretch, w);
        for (auto& l : c.stretch.lines) { auto* le = f->createNewChildElement ("LINE"); Writer lw { *le }; visit (l, lw); }
    }
    if (c.kind == nb::CellFx::BounceDelayFx) { auto* b = e->createNewChildElement ("BD"); Writer w { *b }; visit (c.bounce, w); if (c.bounce.numPlaced() > 0) b->setAttribute ("placed", placedBounces (c.bounce)); }
    return e;
}

inline nb::CellFx readFx (const juce::XmlElement* e)
{
    nb::CellFx c;
    if (e == nullptr) return c;
    c.kind = (nb::CellFx::Kind) juce::jlimit (0, 3, e->getIntAttribute ("kind", 0));
    c.fx = (nb::MatrixFx) juce::jlimit (0, (int) nb::MatrixFx::Count - 1, e->getIntAttribute ("fx", 0));
    if (c.kind == nb::CellFx::Library)
    {
        c.settings = nb::FxSettings::defaults (c.fx);
        auto toks = juce::StringArray::fromTokens (e->getStringAttribute ("p"), " ", "");
        const auto& info = nb::matrixFxInfo()[(size_t) c.fx].params;
        for (int i = 0; i < toks.size() && i < (int) c.settings.p.size(); ++i)
            c.settings.p[(size_t) i] = numberOf (toks[i], info[(size_t) i].lo, info[(size_t) i].hi, c.settings.p[(size_t) i]);
        c.settings.seed = (uint32_t) e->getIntAttribute ("seed", 1);
    }
    if (auto* f = e->getChildByName ("FS"))
    {
        Reader r { *f }; visit (c.stretch, r);
        c.stretch.lines.clear();
        for (auto* le : f->getChildWithTagNameIterator ("LINE")) { nb::StretchLine l; Reader lr { *le }; visit (l, lr); c.stretch.lines.push_back (l); }
        c.stretch.tidy();
    }
    if (auto* b = e->getChildByName ("BD")) { Reader r { *b }; visit (c.bounce, r); placeBounces (c.bounce, b->getStringAttribute ("placed")); c.bounce.tidy(); }
    return c;
}

template <class V> void visit (nb::Zone& z, V& v)
{
    v ("name", z.name); v ("layer", z.layer); v ("loKey", z.loKey); v ("hiKey", z.hiKey); v ("loVel", z.loVel); v ("hiVel", z.hiVel); v ("root", z.root);
    int src = (int) z.src; v ("src", src); z.src = (nb::ZoneSource) juce::jlimit (0, 7, src);
    v ("index", z.index); v ("file", z.file); v ("tune", z.tune); v ("gainDb", z.gainDb); v ("pan", z.pan); v ("keytrack", z.keytrack);
    v ("rrGroup", z.rrGroup); v ("choke", z.choke); v ("sampler", z.sampler);
    z.sampler = juce::jlimit (0, nb::kMaxSamplers - 1, z.sampler);
}
template <class V> void visit (nb::Mark& m, V& v)
{
    int t = (int) m.type; v ("type", t); m.type = (nb::MarkType) juce::jlimit (0, 4, t);
    v ("start", m.start); v ("length", m.length); v ("row", m.row); v ("intensity", m.intensity); v ("inertia", m.inertia);
    v ("level", m.level); v ("depth", m.depth); v ("rate", m.rate); v ("pan", m.pan);
}
template <class V> void visitSeq (nb::SeqPreset& p, V& v)
{
    v ("name", p.name); int e = (int) p.engine; v ("engine", e); p.engine = (nb::MarkEngine) juce::jlimit (0, 3, e);
    v ("root", p.root); v ("scale", p.scale); v ("grid", p.grid); v ("bars", p.bars); v ("mirror", p.mirror); v ("baseOctave", p.baseOctave);
    v ("grainMs", p.grainMs); v ("spray", p.spray); v ("samplePad", p.samplePad); v ("level", p.level);
}
template <class V> void visit (nb::LfoSpec& l, V& v, const char* pre)
{
    const juce::String p (pre);
    v ((p + "shape").toRawUTF8(), l.shape); v ((p + "sync").toRawUTF8(), l.sync); v ((p + "beats").toRawUTF8(), l.beats); v ((p + "hz").toRawUTF8(), l.hz);
    int s = (int) l.scope; v ((p + "scope").toRawUTF8(), s); l.scope = (nb::Scope) juce::jlimit (0, 2, s);
}

// ---------------------------------------------------------------- sections (also used by user presets)
inline void writeOneShot (juce::XmlElement& e, const nb::OneShotPreset& p)
{
    e.setAttribute ("name", juce::String (p.name));
    for (const auto& c : p.cells)
    {
        auto* ce = e.createNewChildElement ("CELL");
        ce->setAttribute ("pad", c.pad); ce->setAttribute ("step", c.step); ce->setAttribute ("span", c.span); ce->setAttribute ("height", (double) c.height);
        if (c.scene != 0) ce->setAttribute ("scene", c.scene);
        writeFx (*ce, "FX", c.fx);
    }
}
inline void readOneShot (const juce::XmlElement& e, nb::OneShotPreset& p)
{
    p = {};
    p.name = e.getStringAttribute ("name", "INIT").toStdString();
    for (auto* ce : e.getChildWithTagNameIterator ("CELL"))
    {
        nb::OneShotCell c;
        c.pad = juce::jlimit (0, 15, ce->getIntAttribute ("pad")); c.step = juce::jlimit (0, nb::Pattern::kMaxSteps - 1, ce->getIntAttribute ("step"));
        c.scene = juce::jlimit (0, nb::kNumScenes - 1, ce->getIntAttribute ("scene", 0));
        c.span = juce::jlimit (1, 64, ce->getIntAttribute ("span", 2)); c.height = (float) juce::jlimit (0.0, 1.0, numberIn (*ce, "height", 0.5));
        c.fx = readFx (ce->getChildByName ("FX"));
        if (p.cells.size() < 2048) p.cells.push_back (c);
    }
}
inline void writeSample (juce::XmlElement& e, const nb::SamplePreset& p)
{
    e.setAttribute ("name", juce::String (p.name)); e.setAttribute ("pad", p.pad); e.setAttribute ("file", juce::String (p.file)); e.setAttribute ("seconds", (double) p.seconds);
    for (const auto& o : p.ops)
    {
        auto* oe = e.createNewChildElement ("OP");
        oe->setAttribute ("c0", o.c0); oe->setAttribute ("c1", o.c1); oe->setAttribute ("fLo", (double) o.fLo); oe->setAttribute ("fHi", (double) o.fHi); oe->setAttribute ("mix", (double) o.mix);
        writeFx (*oe, "FX", o.fx);
    }
}
inline void readSample (const juce::XmlElement& e, nb::SamplePreset& p)
{
    p = {};
    p.name = e.getStringAttribute ("name", "INIT").toStdString(); p.pad = juce::jlimit (0, 15, e.getIntAttribute ("pad", 15));
    p.file = e.getStringAttribute ("file").toStdString(); p.seconds = (float) juce::jlimit (0.05, 60.0, numberIn (e, "seconds", 2.0));
    for (auto* oe : e.getChildWithTagNameIterator ("OP"))
    {
        nb::SampleOp o;
        o.c0 = juce::jlimit (0, 32, oe->getIntAttribute ("c0")); o.c1 = juce::jlimit (0, 32, oe->getIntAttribute ("c1", 4));
        o.fLo = (float) juce::jlimit (10.0, 24000.0, numberIn (*oe, "fLo", 200.0)); o.fHi = (float) juce::jlimit (10.0, 24000.0, numberIn (*oe, "fHi", 4000.0));
        o.mix = (float) juce::jlimit (0.0, 1.0, numberIn (*oe, "mix", 1.0));
        o.fx = readFx (oe->getChildByName ("FX"));
        if (p.ops.size() < 64) p.ops.push_back (o);
    }
}
inline void writeSeq (juce::XmlElement& e, const nb::SeqPreset& p0)
{
    nb::SeqPreset p = p0; Writer w { e }; visitSeq (p, w);
    for (auto m : p.marks) { auto* me = e.createNewChildElement ("MARK"); Writer mw { *me }; visit (m, mw); }
}
inline void readSeq (const juce::XmlElement& e, nb::SeqPreset& p)
{
    p = {};
    Reader r { e }; visitSeq (p, r);
    p.scale = juce::jlimit (0, (int) nb::scaleNames().size() - 1, p.scale); p.grid = juce::jlimit (0, 3, p.grid); p.bars = juce::jlimit (1, 32, p.bars);
    p.root = juce::jlimit (0, 11, p.root); p.baseOctave = juce::jlimit (0, 9, p.baseOctave); p.samplePad = juce::jlimit (-1, nb::kNumPads - 1, p.samplePad);
    keepWithin (p.grainMs, 1, 1000, 40); keepWithin (p.spray, 0, 1, 0.35); keepWithin (p.level, 0, 4, 0.7);
    for (auto* me : e.getChildWithTagNameIterator ("MARK"))
    {
        nb::Mark m; Reader mr { *me }; visit (m, mr);
        m.row = juce::jlimit (0, nb::SeqPreset::kRows - 1, m.row);
        keepWithin (m.start, 0, 4096, 0); keepWithin (m.length, 0.01, 4096, 1); keepWithin (m.intensity, 0, 1, 0.6); keepWithin (m.inertia, 0, 5, 0.08);
        keepWithin (m.level, 0, 4, 0.8); keepWithin (m.depth, 0, 2400, 35); keepWithin (m.rate, 0.01, 100, 6); keepWithin (m.pan, -1, 1, 0);
        if (p.marks.size() < 512) p.marks.push_back (m);
    }
}
inline void writeKeyMap (juce::XmlElement& e, const nb::KeyMapState& k)
{
    for (const auto& l : k.layers) { auto* le = e.createNewChildElement ("LAYER"); le->setAttribute ("name", juce::String (l.name)); le->setAttribute ("colour", juce::String::toHexString ((int) l.colour)); le->setAttribute ("on", l.on ? 1 : 0); }
    for (auto z : k.zones) { auto* ze = e.createNewChildElement ("ZONE"); Writer w { *ze }; visit (z, w); writeFx (*ze, "FX", z.fx); }
}
inline void readKeyMap (const juce::XmlElement& e, nb::KeyMapState& k)
{
    k.layers.clear(); k.zones.clear();
    for (auto* le : e.getChildWithTagNameIterator ("LAYER"))
        k.layers.push_back ({ le->getStringAttribute ("name").toStdString(), (uint32_t) le->getStringAttribute ("colour", "ff7fe0d0").getHexValue32(), le->getIntAttribute ("on", 1) != 0 });
    for (auto* ze : e.getChildWithTagNameIterator ("ZONE"))
    {
        nb::Zone z; Reader r { *ze }; visit (z, r);
        z.loKey = juce::jlimit (0, 127, z.loKey); z.hiKey = juce::jlimit (z.loKey, 127, z.hiKey);
        z.loVel = juce::jlimit (1, 127, z.loVel); z.hiVel = juce::jlimit (z.loVel, 127, z.hiVel);
        z.root = juce::jlimit (0, 127, z.root); z.rrGroup = juce::jlimit (0, 64, z.rrGroup); z.choke = juce::jlimit (0, 16, z.choke);
        keepWithin (z.tune, -48, 48, 0); keepWithin (z.gainDb, -60, 24, 0); keepWithin (z.pan, -1, 1, 0);
        z.fx = readFx (ze->getChildByName ("FX"));
        if (k.zones.size() < 256) k.zones.push_back (z);
    }
    if (k.layers.empty()) k.layers.push_back ({ "Layer", 0xff7fe0d0, true });
}
inline void writeGridPattern (juce::XmlElement& e, const nb::GridPattern& g)
{
    e.setAttribute ("length", g.length); e.setAttribute ("rate", g.rate); e.setAttribute ("swing", (double) g.swing);
    juce::MemoryBlock mb (g.cells.data(), g.cells.size() * sizeof (uint32_t));
    e.setAttribute ("cells", mb.toBase64Encoding());
}
inline void readGridPattern (const juce::XmlElement& e, nb::GridPattern& g)
{
    g.length = juce::jlimit (1, 64, e.getIntAttribute ("length", 64)); g.rate = juce::jlimit (0, 3, e.getIntAttribute ("rate", 1));
    g.swing = (float) juce::jlimit (-1.0, 0.75, numberIn (e, "swing", -1.0));
    juce::MemoryBlock mb;
    if (mb.fromBase64Encoding (e.getStringAttribute ("cells")) && mb.getSize() == g.cells.size() * sizeof (uint32_t))
        std::memcpy (g.cells.data(), mb.getData(), mb.getSize());
}
inline void writeGrid (juce::XmlElement& e, const nb::GridState& g, bool withPatterns = true)
{
    e.setAttribute ("folder", juce::String (g.folder)); e.setAttribute ("current", g.current); e.setAttribute ("play", g.play ? 1 : 0);
    e.setAttribute ("level", (double) g.level); e.setAttribute ("useKit", g.useKit ? 1 : 0);
    for (const auto& f : g.files) e.createNewChildElement ("FILE")->setAttribute ("path", juce::String (f));
    if (withPatterns) for (const auto& p : g.patterns) writeGridPattern (*e.createNewChildElement ("PATTERN"), p);
    for (int row = 0; row < (int) g.follow.size(); ++row)
    {
        const auto& f = g.follow[(size_t) row];
        if (! f.on) continue;
        auto* fe = e.createNewChildElement ("FOLLOW");
        fe->setAttribute ("row", row); fe->setAttribute ("lane", f.lane); fe->setAttribute ("mode", f.mode); fe->setAttribute ("nth", f.nth);
        fe->setAttribute ("offsetMs", (double) f.offsetMs); fe->setAttribute ("velocity", f.velocity ? 1 : 0); fe->setAttribute ("level", (double) f.level);
        fe->setAttribute ("pan", (double) f.pan); fe->setAttribute ("semis", (double) f.semis);
    }
}
inline void readGrid (const juce::XmlElement& e, nb::GridState& g)
{
    g = {};
    g.folder = e.getStringAttribute ("folder").toStdString(); g.current = juce::jlimit (0, 15, e.getIntAttribute ("current"));
    g.play = e.getIntAttribute ("play") != 0; g.level = (float) juce::jlimit (0.0, 4.0, numberIn (e, "level", 0.8)); g.useKit = e.getIntAttribute ("useKit", 1) != 0;
    for (auto* fe : e.getChildWithTagNameIterator ("FILE")) if (g.files.size() < 64) g.files.push_back (fe->getStringAttribute ("path").toStdString());
    int i = 0;
    for (auto* pe : e.getChildWithTagNameIterator ("PATTERN")) if (i < 16) readGridPattern (*pe, g.patterns[(size_t) i++]);
    for (auto* fe : e.getChildWithTagNameIterator ("FOLLOW"))
    {
        const int row = fe->getIntAttribute ("row", -1);
        if (row < 0 || row >= (int) g.follow.size()) continue;
        auto& f = g.follow[(size_t) row];
        f.on = true; f.lane = juce::jlimit (0, nb::kNumPads - 1, fe->getIntAttribute ("lane")); f.mode = juce::jlimit (0, 2, fe->getIntAttribute ("mode"));
        f.nth = juce::jlimit (1, 16, fe->getIntAttribute ("nth", 2)); f.offsetMs = (float) juce::jlimit (-200.0, 200.0, numberIn (*fe, "offsetMs"));
        f.velocity = fe->getIntAttribute ("velocity", 1) != 0; f.level = (float) juce::jlimit (0.0, 2.0, numberIn (*fe, "level", 0.8));
        f.pan = (float) juce::jlimit (-1.0, 1.0, numberIn (*fe, "pan")); f.semis = (float) juce::jlimit (-24.0, 24.0, numberIn (*fe, "semis"));
    }
}

inline void writeMidi (juce::XmlElement& e, const nb::MidiSettings& m)
{
    e.setAttribute ("mode", m.mode); e.setAttribute ("lengthSteps", (double) m.lengthSteps); e.setAttribute ("rolls", m.rolls ? 1 : 0); e.setAttribute ("transpose", m.transpose ? 1 : 0);
    juce::String n, c; for (int i = 0; i < nb::kNumPads; ++i) { n << (int) m.note[(size_t) i] << " "; c << (int) m.channel[(size_t) i] << " "; }
    e.setAttribute ("notes", n.trim()); e.setAttribute ("channels", c.trim());
}
inline void readMidi (const juce::XmlElement& e, nb::MidiSettings& m)
{
    m = {};
    m.mode = juce::jlimit (0, 2, e.getIntAttribute ("mode")); m.lengthSteps = (float) juce::jlimit (0.05, 16.0, numberIn (e, "lengthSteps", 0.5));
    m.rolls = e.getIntAttribute ("rolls", 1) != 0; m.transpose = e.getIntAttribute ("transpose") != 0;
    const auto n = juce::StringArray::fromTokens (e.getStringAttribute ("notes"), " ", ""), c = juce::StringArray::fromTokens (e.getStringAttribute ("channels"), " ", "");
    for (int i = 0; i < nb::kNumPads; ++i)
    {
        if (i < n.size()) m.note[(size_t) i] = (uint8_t) juce::jlimit (0, 127, n[i].getIntValue());
        if (i < c.size()) m.channel[(size_t) i] = (uint8_t) juce::jlimit (1, 16, c[i].getIntValue());
    }
}
inline void writeMod (juce::XmlElement& e, const nb::ModState& m0)
{
    nb::ModState m = m0;
    Writer w { e };
    visit (m.lfo1, w, "lfo1_"); visit (m.lfo2, w, "lfo2_");
    w ("envA", m.envA); w ("envD", m.envD); w ("randBeats", m.randBeats); int rs = (int) m.randScope; w ("randScope", rs); w ("xyX", m.xyX); w ("xyY", m.xyY);
    juce::String t; for (float x : m.table) t << juce::String (x, 4) << " ";
    e.setAttribute ("table", t.trim());
    for (const auto& r : m.routes)
    {
        auto* re = e.createNewChildElement ("ROUTE");
        re->setAttribute ("src", (int) r.src); re->setAttribute ("dest", juce::String (r.dest)); re->setAttribute ("depth", (double) r.depth);
    }
    for (int p = 0; p < nb::kNumPads; ++p)
    {
        const auto& a = m.algos[(size_t) p];
        if (a.type == 0) continue;
        auto* ae = e.createNewChildElement ("ALGO");
        ae->setAttribute ("pad", p); ae->setAttribute ("type", a.type); ae->setAttribute ("amount", (double) a.amount); ae->setAttribute ("mix", (double) a.mix);
        ae->setAttribute ("src", (int) a.src); ae->setAttribute ("srcDepth", (double) a.srcDepth);
    }
}
inline void readMod (const juce::XmlElement& e, nb::ModState& m)
{
    m = {};
    Reader r { e };
    visit (m.lfo1, r, "lfo1_"); visit (m.lfo2, r, "lfo2_");
    r ("envA", m.envA); r ("envD", m.envD); r ("randBeats", m.randBeats); int rs = (int) m.randScope; r ("randScope", rs); m.randScope = (nb::Scope) juce::jlimit (0, 2, rs);
    r ("xyX", m.xyX); r ("xyY", m.xyY);
    for (auto* l : { &m.lfo1, &m.lfo2 }) { l->shape = juce::jlimit (0, 4, l->shape); keepWithin (l->beats, 0.0078125, 256, 1); keepWithin (l->hz, 0.001, 200, 2); }
    keepWithin (m.envA, 0.0001, 10, 0.004); keepWithin (m.envD, 0.001, 60, 0.35); keepWithin (m.randBeats, 0.0078125, 256, 0.25);
    keepWithin (m.xyX, 0, 1, 0.5); keepWithin (m.xyY, 0, 1, 0.5);
    auto toks = juce::StringArray::fromTokens (e.getStringAttribute ("table"), " ", "");
    for (int i = 0; i < toks.size() && i < 64; ++i) m.table[(size_t) i] = numberOf (toks[i], -1.0f, 1.0f);
    for (auto* re : e.getChildWithTagNameIterator ("ROUTE"))
        if (m.routes.size() < 256)
            m.routes.push_back ({ (nb::ModSrc) juce::jlimit (0, (int) nb::ModSrc::Count - 1, re->getIntAttribute ("src")), re->getStringAttribute ("dest").toStdString(),
                                  (float) juce::jlimit (-1.0, 1.0, numberIn (*re, "depth", 0.3)) });
    for (auto* ae : e.getChildWithTagNameIterator ("ALGO"))
    {
        const int p = ae->getIntAttribute ("pad", -1);
        if (p < 0 || p >= nb::kNumPads) continue;
        auto& a = m.algos[(size_t) p];
        a.type = juce::jlimit (0, 5, ae->getIntAttribute ("type")); a.amount = (float) juce::jlimit (0.0, 1.0, numberIn (*ae, "amount", 0.5)); a.mix = (float) juce::jlimit (0.0, 1.0, numberIn (*ae, "mix", 0.5));
        a.src = (nb::ModSrc) juce::jlimit (0, (int) nb::ModSrc::Count - 1, ae->getIntAttribute ("src")); a.srcDepth = (float) juce::jlimit (-1.0, 1.0, numberIn (*ae, "srcDepth", 0.0));
    }
}

// ---------------------------------------------------------------- the whole project
inline void writePadFx (juce::XmlElement& root, const nb::Project& P)
{
    auto* pads = root.createNewChildElement ("PADFX");
    for (int p = 0; p < nb::kNumPads; ++p)
    {
        auto* pe = pads->createNewChildElement ("PAD"); pe->setAttribute ("index", p);
        for (int i = 0; i < nb::kNumInserts; ++i) writeFx (*pe, "INSERT", P.padFx[(size_t) p].inserts[(size_t) i]);
    }
}
inline void writeWindows (juce::XmlElement& root, const nb::Project& P)
{
    auto* win = root.createNewChildElement ("WINDOWS");
    for (int s = 0; s < nb::kNumSlots; ++s)
    {
        const auto& f = P.fs[(size_t) s];
        auto* fe = win->createNewChildElement ("FS");
        fe->setAttribute ("slot", s); fe->setAttribute ("on", f.on ? 1 : 0); fe->setAttribute ("srcKind", (int) f.src.kind); fe->setAttribute ("srcIndex", f.src.index);
        fe->setAttribute ("level", (double) f.level); fe->setAttribute ("replace", f.replace ? 1 : 0);
        writeFx (*fe, "FX", nb::CellFx::friction (f.p));
        const auto& b = P.bd[(size_t) s];
        auto* be = win->createNewChildElement ("BD");
        be->setAttribute ("slot", s); be->setAttribute ("on", b.on ? 1 : 0); be->setAttribute ("srcKind", (int) b.src.kind); be->setAttribute ("srcIndex", b.src.index);
        be->setAttribute ("level", (double) b.level); be->setAttribute ("replace", b.replace ? 1 : 0);
        writeFx (*be, "FX", nb::CellFx::bouncing (b.p));
    }
}
inline void writeMatrix (juce::XmlElement& root, const nb::Project& P)
{
    auto* mx = root.createNewChildElement ("MATRIX");
    mx->setAttribute ("view", P.matrix.view); mx->setAttribute ("seqOn", P.matrix.seqOn ? 1 : 0); mx->setAttribute ("oneShotOn", P.matrix.oneShotOn ? 1 : 0);
    mx->setAttribute ("sampleOn", P.matrix.sampleOn ? 1 : 0); mx->setAttribute ("seqIndex", P.matrix.seqIndex); mx->setAttribute ("oneShotIndex", P.matrix.oneShotIndex);
    mx->setAttribute ("sampleIndex", P.matrix.sampleIndex);
    writeSeq (*mx->createNewChildElement ("SEQ"), P.matrix.seq);
    writeOneShot (*mx->createNewChildElement ("ONESHOT"), P.matrix.oneShot);
    writeSample (*mx->createNewChildElement ("SAMPLE"), P.matrix.sample);
}

// The sound chain and each lane's own effects (step 2 of the 3.0 build, 18 Dec 2026)
inline void writeChain (juce::XmlElement& root, const nb::Project& P)
{
    auto* c = root.createNewChildElement ("CHAIN");
    const auto& s = P.chain;
    c->setAttribute ("colourMode", s.colourMode); c->setAttribute ("colour", (double) s.colourAmount);
    c->setAttribute ("compOn", s.compOn ? 1 : 0); c->setAttribute ("compThreshold", (double) s.compThreshold);
    c->setAttribute ("compRatio", (double) s.compRatio); c->setAttribute ("compSpeed", (double) s.compSpeed);
    c->setAttribute ("compMakeup", (double) s.compMakeup); c->setAttribute ("compMix", (double) s.compMix);
    c->setAttribute ("transientOn", s.transientOn ? 1 : 0); c->setAttribute ("transient", (double) s.transient);
    c->setAttribute ("transientSpeed", (double) s.transientSpeed); c->setAttribute ("transientCeiling", (double) s.transientCeilingDb);
    c->setAttribute ("disperserOn", s.disperserOn ? 1 : 0); c->setAttribute ("disperserAmount", (double) s.disperserAmount);
    c->setAttribute ("disperserFrequency", (double) s.disperserFrequency); c->setAttribute ("disperserPinch", (double) s.disperserPinch);
    c->setAttribute ("air", (double) s.air); c->setAttribute ("fire", (double) s.fire); c->setAttribute ("stone", (double) s.stone);
    c->setAttribute ("range", (double) s.range);
}
inline void readChain (const juce::XmlElement& c, nb::ChainSettings& s)
{
    const nb::ChainSettings d;
    auto f = [&] (const char* k, float v, double lo = 0.0, double hi = 1.0) { return (float) juce::jlimit (lo, hi, numberIn (c, k, v)); };
    s.colourMode = juce::jlimit (0, nb::ChainSettings::kColourModes - 1, c.getIntAttribute ("colourMode", d.colourMode));
    s.colourAmount = f ("colour", d.colourAmount);
    s.compOn = c.getIntAttribute ("compOn", d.compOn ? 1 : 0) != 0;
    s.compThreshold = f ("compThreshold", d.compThreshold); s.compRatio = f ("compRatio", d.compRatio);
    s.compSpeed = f ("compSpeed", d.compSpeed); s.compMakeup = f ("compMakeup", d.compMakeup); s.compMix = f ("compMix", d.compMix);
    s.transientOn = c.getIntAttribute ("transientOn", d.transientOn ? 1 : 0) != 0;
    s.transient = f ("transient", d.transient, -1.0); s.transientSpeed = f ("transientSpeed", d.transientSpeed);
    s.transientCeilingDb = f ("transientCeiling", d.transientCeilingDb, 0.0, 24.0);
    s.disperserOn = c.getIntAttribute ("disperserOn", d.disperserOn ? 1 : 0) != 0;
    s.disperserAmount = f ("disperserAmount", d.disperserAmount); s.disperserFrequency = f ("disperserFrequency", d.disperserFrequency, 20.0, 20000.0);
    s.disperserPinch = f ("disperserPinch", d.disperserPinch);
    s.air = f ("air", d.air); s.fire = f ("fire", d.fire); s.stone = f ("stone", d.stone); s.range = f ("range", d.range);
}
inline void writeLaneTones (juce::XmlElement& ls, const std::array<nb::LaneTone, nb::kNumPads>& lanes)
{
    for (int p = 0; p < nb::kNumPads; ++p)
    {
        const auto& t = lanes[(size_t) p];
        auto* e = ls.createNewChildElement ("LANE");
        e->setAttribute ("index", p);
        e->setAttribute ("hollowOn", t.hollowOn ? 1 : 0);
        e->setAttribute ("bodyOn", t.bodyOn ? 1 : 0); e->setAttribute ("body", (double) t.body);
        e->setAttribute ("fatOn", t.fatOn ? 1 : 0); e->setAttribute ("fat", (double) t.fat);
        e->setAttribute ("spaceOn", t.spaceOn ? 1 : 0); e->setAttribute ("space", (double) t.space);
        e->setAttribute ("transientOn", t.transientOn ? 1 : 0); e->setAttribute ("transient", (double) t.transient);
        e->setAttribute ("place", t.place);
    }
}
inline void writeLanes (juce::XmlElement& root, const nb::Project& P) { writeLaneTones (*root.createNewChildElement ("LANES"), P.lanes); }
inline void readLaneTones (const juce::XmlElement& ls, std::array<nb::LaneTone, nb::kNumPads>& lanes)
{
    for (auto* e : ls.getChildWithTagNameIterator ("LANE"))
    {
        const int p = e->getIntAttribute ("index", -1);
        if (p < 0 || p >= nb::kNumPads) continue;
        auto& t = lanes[(size_t) p];
        const nb::LaneTone d;
        t.hollowOn = e->getIntAttribute ("hollowOn", 0) != 0;
        t.bodyOn = e->getIntAttribute ("bodyOn", 0) != 0; t.body = juce::jlimit (-1.0f, 1.0f, (float) numberIn (*e, "body", d.body));
        t.fatOn = e->getIntAttribute ("fatOn", 0) != 0; t.fat = juce::jlimit (-1.0f, 1.0f, (float) numberIn (*e, "fat", d.fat));
        t.spaceOn = e->getIntAttribute ("spaceOn", 0) != 0; t.space = juce::jlimit (-1.0f, 1.0f, (float) numberIn (*e, "space", d.space));
        t.transientOn = e->getIntAttribute ("transientOn", 0) != 0; t.transient = juce::jlimit (-1.0f, 1.0f, (float) numberIn (*e, "transient", d.transient));
        t.place = juce::jlimit (-1, 7, e->getIntAttribute ("place", -1));
    }
}
inline void readLanes (const juce::XmlElement& ls, nb::Project& P) { readLaneTones (ls, P.lanes); }

// The levers (step 5): each one's name and what it moves. A project saved before step 5 has none and keeps the
// default eight. Their positions are Ableton's parameters, saved with the rest of them.
inline void writeLevers (juce::XmlElement& root, const nb::Project& P)
{
    auto* ls = root.createNewChildElement ("LEVERS");
    for (int l = 0; l < nb::kLevers; ++l)
    {
        auto* e = ls->createNewChildElement ("LEVER");
        e->setAttribute ("index", l); e->setAttribute ("name", juce::String (P.levers[(size_t) l].name));
        for (const auto& t : P.levers[(size_t) l].targets)
        {
            auto* te = e->createNewChildElement ("TARGET");
            te->setAttribute ("dest", juce::String (t.dest)); te->setAttribute ("depth", (double) t.depth);
        }
    }
}
inline void readLevers (const juce::XmlElement& ls, nb::Project& P)
{
    for (auto* e : ls.getChildWithTagNameIterator ("LEVER"))
    {
        const int l = e->getIntAttribute ("index", -1);
        if (l < 0 || l >= nb::kLevers) continue;
        auto& lv = P.levers[(size_t) l];
        lv.name = e->getStringAttribute ("name", "Lever " + juce::String (l + 1)).toStdString();
        lv.targets.clear();
        for (auto* te : e->getChildWithTagNameIterator ("TARGET"))
            lv.targets.push_back ({ te->getStringAttribute ("dest").toStdString(), juce::jlimit (-1.0f, 1.0f, (float) numberIn (*te, "depth", 0.5)) });
    }
}

// The Stereoroom (step 6): the room, and each node that is not as a new preset has it. A node is kept by its
// index (Project.h: Drums layer n's lanes, then Matrixxxer, Layermax and the Samplers), a drawn path as x,y pairs.
inline void writeStereo (juce::XmlElement& root, const nb::Project& P)
{
    auto* st = root.createNewChildElement ("STEREO");
    const auto& g = P.stereo.stage;
    st->setAttribute ("room", g.on ? 1 : 0); st->setAttribute ("size", (double) g.size); st->setAttribute ("decay", (double) g.decay);
    st->setAttribute ("damp", (double) g.damp); st->setAttribute ("level", (double) g.level); st->setAttribute ("monoBelow", (double) g.monoBelowHz);
    const auto fresh = nb::StereoSettings::defaultPlaces();
    for (int k = 0; k < nb::kStageNodes; ++k)
    {
        const auto& pl = P.stereo.places[(size_t) k];
        if (pl == fresh[(size_t) k]) continue;
        auto* e = st->createNewChildElement ("NODE");
        e->setAttribute ("index", k); e->setAttribute ("on", pl.on ? 1 : 0); e->setAttribute ("locked", pl.locked ? 1 : 0);
        e->setAttribute ("x", (double) pl.x); e->setAttribute ("y", (double) pl.y); e->setAttribute ("width", (double) pl.width);
        e->setAttribute ("travel", (int) pl.travel); e->setAttribute ("bars", (double) pl.bars);
        e->setAttribute ("reach", (double) pl.depth); e->setAttribute ("phase", (double) pl.phase);
        if (! pl.path.empty())
        {
            juce::StringArray pts;
            for (float v : pl.path) pts.add (juce::String (v, 4));
            e->setAttribute ("path", pts.joinIntoString (" "));
        }
    }
}
inline void readStereo (const juce::XmlElement& st, nb::Project& P)
{
    auto& g = P.stereo.stage;
    g.on = st.getIntAttribute ("room", 1) != 0;
    g.size = juce::jlimit (0.0f, 1.0f, (float) numberIn (st, "size", 0.5));
    g.decay = juce::jlimit (0.0f, 1.0f, (float) numberIn (st, "decay", 0.5));
    g.damp = juce::jlimit (0.0f, 1.0f, (float) numberIn (st, "damp", 0.5));
    g.level = juce::jlimit (0.0f, 1.0f, (float) numberIn (st, "level", 0.35));
    g.monoBelowHz = juce::jlimit (0.0f, 400.0f, (float) numberIn (st, "monoBelow", 120.0));
    P.stereo.places = nb::StereoSettings::defaultPlaces();
    for (auto* e : st.getChildWithTagNameIterator ("NODE"))
    {
        const int k = e->getIntAttribute ("index", -1);
        if (k < 0 || k >= nb::kStageNodes) continue;
        auto& pl = P.stereo.places[(size_t) k];
        pl.on = e->getIntAttribute ("on") != 0; pl.locked = e->getIntAttribute ("locked") != 0;
        pl.x = juce::jlimit (-1.0f, 1.0f, (float) numberIn (*e, "x"));
        pl.y = juce::jlimit (0.0f, 1.0f, (float) numberIn (*e, "y"));
        pl.width = juce::jlimit (0.0f, 1.0f, (float) numberIn (*e, "width", 0.5));
        pl.travel = (nsr::Travel) juce::jlimit (0, (int) nsr::Travel::Count - 1, e->getIntAttribute ("travel"));
        pl.bars = juce::jlimit (0.25f, 16.0f, (float) numberIn (*e, "bars", 4.0));
        pl.depth = juce::jlimit (0.0f, 1.0f, (float) numberIn (*e, "reach"));
        pl.phase = juce::jlimit (0.0f, 1.0f, (float) numberIn (*e, "phase"));
        pl.path.clear();
        const auto pts = juce::StringArray::fromTokens (e->getStringAttribute ("path"), " ", "");
        for (int i = 0; i + 1 < pts.size() && (int) pl.path.size() < 2 * nb::kPathPoints; i += 2)
        {
            pl.path.push_back (numberOf (pts[i], -1.0f, 1.0f));
            pl.path.push_back (numberOf (pts[i + 1], 0.0f, 1.0f));
        }
    }
}

// Each tab's effect chains, the whole mix's last (22 December): only what is there. An effect is kept by its name, so
// a preset still opens right when the list grows.
inline void writeTabFx (juce::XmlElement& root, const nb::Project& P)
{
    auto* all = root.createNewChildElement ("TABFX");
    for (int t = 0; t < nb::kNumTabs; ++t)
    {
        const auto& T = P.tabFx[(size_t) t];
        if (! T.used() && T.dryDb == 0.0f) continue;
        auto* te = all->createNewChildElement ("TAB");
        te->setAttribute ("index", t); te->setAttribute ("dry", (double) T.dryDb);
        for (int c = 0; c < nb::kTabChains; ++c)
        {
            const auto& C = T.chains[(size_t) c];
            if (! C.used()) continue;
            auto* ce = te->createNewChildElement ("ROW");
            ce->setAttribute ("index", c); ce->setAttribute ("on", C.on ? 1 : 0); ce->setAttribute ("level", (double) C.levelDb);
            for (int s = 0; s < nb::kTabSlots; ++s)
            {
                const auto& e = C.slots[(size_t) s];
                if (e.kind <= 0 || e.kind >= nb::kNumTabKinds) continue;
                auto* se = ce->createNewChildElement ("EFFECT");
                se->setAttribute ("place", s); se->setAttribute ("name", nb::tabKinds()[(size_t) e.kind].id);
                se->setAttribute ("on", e.on ? 1 : 0); se->setAttribute ("free", e.free ? 1 : 0);
                juce::StringArray v; for (float x : e.p) v.add (juce::String (x, 5));
                se->setAttribute ("p", v.joinIntoString (" "));
            }
        }
    }
}
inline void readTabFx (const juce::XmlElement& all, nb::Project& P)
{
    P.tabFx = {};
    for (auto* te : all.getChildWithTagNameIterator ("TAB"))
    {
        const int t = te->getIntAttribute ("index", -1);
        if (t < 0 || t >= nb::kNumTabs) continue;
        auto& T = P.tabFx[(size_t) t];
        T.dryDb = juce::jlimit (-60.0f, 12.0f, (float) numberIn (*te, "dry", 0.0));
        for (auto* ce : te->getChildWithTagNameIterator ("ROW"))
        {
            const int c = ce->getIntAttribute ("index", -1);
            if (c < 0 || c >= nb::kTabChains) continue;
            auto& C = T.chains[(size_t) c];
            C.on = ce->getIntAttribute ("on", 1) != 0;
            C.levelDb = juce::jlimit (-60.0f, 12.0f, (float) numberIn (*ce, "level", 0.0));
            for (auto* se : ce->getChildWithTagNameIterator ("EFFECT"))
            {
                const int s = se->getIntAttribute ("place", -1);
                const int kind = nb::tabKindOf (se->getStringAttribute ("name").toStdString());
                if (s < 0 || s >= nb::kTabSlots || kind == 0) continue;
                auto& e = C.slots[(size_t) s];
                e = nb::newTabEffect (kind, s);
                e.on = se->getIntAttribute ("on", 1) != 0; e.free = se->getIntAttribute ("free", 0) != 0;
                const auto v = juce::StringArray::fromTokens (se->getStringAttribute ("p"), " ", "");
                for (int i = 0; i < v.size() && i < nb::kTabKnobs; ++i) e.p[(size_t) i] = numberOf (v[i], 0.0f, 1.0f, e.p[(size_t) i]);
            }
        }
    }
}

// The Drums layers after the first and how many Sampler layers there are (step 4). Their scenes are written by
// the processor beside this (they live in its pattern stores), under each DRUMS element as SCENE children.
inline void writeSeqKeys (juce::XmlElement& e, const nb::SeqKeys& k)
{
    e.setAttribute ("keysHold", k.hold); e.setAttribute ("keysStart", k.start);
    e.setAttribute ("keysTranspose", k.transpose ? 1 : 0); e.setAttribute ("keysGroup", k.group);
}
inline nb::SeqKeys readSeqKeys (const juce::XmlElement& e)
{
    nb::SeqKeys k;      // a project from before step 8 has none: the defaults, which play as KEY mode always did
    k.hold = juce::jlimit (0, 1, e.getIntAttribute ("keysHold", k.hold));
    k.start = juce::jlimit (0, 2, e.getIntAttribute ("keysStart", k.start));
    k.transpose = e.getIntAttribute ("keysTranspose", k.transpose ? 1 : 0) != 0;
    k.group = juce::jlimit (0, 4, e.getIntAttribute ("keysGroup", k.group));
    return k;
}
inline void writeDrumsLayers (juce::XmlElement& root, const nb::Project& P)
{
    auto* ds = root.createNewChildElement ("DRUMSLAYERS");
    ds->setAttribute ("samplers", P.samplers);
    writeSeqKeys (*ds, P.keys);                            // the first Drums layer's
    ds->setAttribute ("inUse", P.inUse);
    auto* gk = ds->createNewChildElement ("GRIDKEYS"); writeSeqKeys (*gk, P.gridKeys);
    for (const auto& c : P.drums)
    {
        auto* e = ds->createNewChildElement ("DRUMS");
        e->setAttribute ("name", juce::String (c.name)); e->setAttribute ("kit", c.kit);
        e->setAttribute ("scene", c.scene); e->setAttribute ("mode", c.mode); e->setAttribute ("preset", c.preset);
        writeSeqKeys (*e, c.keys);
        auto* pads = e->createNewChildElement ("PADS");
        for (int p = 0; p < nb::kNumPads; ++p)
        {
            const auto& l = c.pads[(size_t) p];
            auto* le = pads->createNewChildElement ("PAD");
            le->setAttribute ("index", p); le->setAttribute ("sound", l.sound);
            le->setAttribute ("tune", (double) l.tune); le->setAttribute ("decay", (double) l.decay); le->setAttribute ("tone", (double) l.tone);
            le->setAttribute ("drive", (double) l.drive); le->setAttribute ("hollow", (double) l.hollow); le->setAttribute ("evolve", (double) l.evolve);
            le->setAttribute ("pan", (double) l.pan); le->setAttribute ("level", (double) l.levelDb); le->setAttribute ("width", (double) l.width);
            le->setAttribute ("choke", l.choke); le->setAttribute ("mute", l.mute ? 1 : 0);
            if (! l.file.empty()) le->setAttribute ("file", juce::String (l.file));
        }
        writeLaneTones (*e->createNewChildElement ("LANES"), c.lanes);
        writeSong (*e->createNewChildElement ("SONG"), c.song);
    }
}
inline void readDrumsLayers (const juce::XmlElement& ds, nb::Project& P)
{
    P.samplers = juce::jlimit (1, nb::kMaxSamplers, ds.getIntAttribute ("samplers", 1));
    P.keys = readSeqKeys (ds);
    P.inUse = juce::jlimit (0, 15, ds.getIntAttribute ("inUse", 15));
    if (auto* gk = ds.getChildByName ("GRIDKEYS")) P.gridKeys = readSeqKeys (*gk); else P.gridKeys = nb::SeqKeys();
    P.drums.clear();
    for (auto* e : ds.getChildWithTagNameIterator ("DRUMS"))
    {
        if ((int) P.drums.size() >= nb::kMaxDrums - 1) break;
        nb::DrumsCopy c;
        c.name = e->getStringAttribute ("name", "Drums " + juce::String ((int) P.drums.size() + 2)).toStdString();
        c.kit = juce::jmax (0, e->getIntAttribute ("kit", 0));
        c.scene = juce::jlimit (0, nb::kNumScenes - 1, e->getIntAttribute ("scene", 0));
        c.mode = juce::jlimit (0, 2, e->getIntAttribute ("mode", 0));
        c.preset = e->getIntAttribute ("preset", -1);
        c.keys = readSeqKeys (*e);
        if (auto* pads = e->getChildByName ("PADS"))
            for (auto* le : pads->getChildWithTagNameIterator ("PAD"))
            {
                const int p = le->getIntAttribute ("index", -1);
                if (p < 0 || p >= nb::kNumPads) continue;
                auto& l = c.pads[(size_t) p];
                const nb::DrumsLane d;
                auto f = [&] (const char* k, float v, double lo = 0.0, double hi = 1.0) { return (float) juce::jlimit (lo, hi, numberIn (*le, k, v)); };
                l.sound = juce::jmax (0, le->getIntAttribute ("sound", 0));
                l.tune = f ("tune", d.tune, -24.0, 24.0); l.decay = f ("decay", d.decay, 0.05, 8.0); l.tone = f ("tone", d.tone, -1.0); l.drive = f ("drive", d.drive);
                l.hollow = f ("hollow", d.hollow); l.evolve = f ("evolve", d.evolve); l.pan = f ("pan", d.pan, -1.0); l.levelDb = f ("level", d.levelDb, -60.0, 24.0);
                l.width = f ("width", d.width, 0.0, 2.0); l.choke = juce::jlimit (0, 4, le->getIntAttribute ("choke", 0)); l.mute = le->getIntAttribute ("mute", 0) != 0;
                l.file = le->getStringAttribute ("file").toStdString();
            }
        if (auto* ls = e->getChildByName ("LANES")) readLaneTones (*ls, c.lanes);
        if (auto* sg = e->getChildByName ("SONG")) readSong (*sg, c.song);
        P.drums.push_back (std::move (c));
    }
}

// each layer's level, mute and solo (the layer panel, step 3)
inline void writeLayerMix (juce::XmlElement& root, const nb::Project& P)
{
    auto* ls = root.createNewChildElement ("LAYERMIX");
    for (int k = 0; k < nb::kNumLayers; ++k)
    {
        const auto& m = P.layerMix[(size_t) k];
        auto* e = ls->createNewChildElement ("LAYER");
        e->setAttribute ("index", k); e->setAttribute ("name", nb::layerName (k));
        e->setAttribute ("level", (double) m.levelDb); e->setAttribute ("mute", m.mute ? 1 : 0); e->setAttribute ("solo", m.solo ? 1 : 0);
        e->setAttribute ("keyLo", m.keyLo); e->setAttribute ("keyHi", m.keyHi);
        e->setAttribute ("velLo", m.velLo); e->setAttribute ("velHi", m.velHi); e->setAttribute ("channel", m.channel);
    }
}
inline void readLayerMix (const juce::XmlElement& ls, nb::Project& P)
{
    for (auto* e : ls.getChildWithTagNameIterator ("LAYER"))
    {
        const int k = e->getIntAttribute ("index", -1);
        if (k < 0 || k >= nb::kNumLayers) continue;
        auto& m = P.layerMix[(size_t) k];
        m.levelDb = juce::jlimit (-60.0f, 12.0f, (float) numberIn (*e, "level", 0.0));
        m.mute = e->getIntAttribute ("mute", 0) != 0; m.solo = e->getIntAttribute ("solo", 0) != 0;
        m.keyLo = juce::jlimit (0, 127, e->getIntAttribute ("keyLo", 0)); m.keyHi = juce::jlimit (m.keyLo, 127, e->getIntAttribute ("keyHi", 127));
        m.velLo = juce::jlimit (1, 127, e->getIntAttribute ("velLo", 1)); m.velHi = juce::jlimit (m.velLo, 127, e->getIntAttribute ("velHi", 127));
        m.channel = juce::jlimit (0, 16, e->getIntAttribute ("channel", 0));
    }
}

inline std::unique_ptr<juce::XmlElement> toXml (const nb::Project& P)
{
    auto root = std::make_unique<juce::XmlElement> ("PROJECT");
    root->setAttribute ("version", 3);
    root->setAttribute ("glue", (double) P.glue);
    writeMidi (*root->createNewChildElement ("MIDI"), P.midi);
    writeSong (*root->createNewChildElement ("SONG"), P.song);
    writePadFx (*root, P);
    writeWindows (*root, P);
    writeKeyMap (*root->createNewChildElement ("KEYMAP"), P.keymap);
    writeMatrix (*root, P);
    writeGrid (*root->createNewChildElement ("GRID"), P.grid);
    writeMod (*root->createNewChildElement ("MOD"), P.mod);
    writeChain (*root, P);
    writeLanes (*root, P);
    writeLayerMix (*root, P);
    writeDrumsLayers (*root, P);
    writeLevers (*root, P);
    writeStereo (*root, P);
    writeTabFx (*root, P);
    return root;
}

// only the sections that are in root (undo restores one section at a time)
inline void readInto (const juce::XmlElement& root, nb::Project& P)
{
    if (root.hasAttribute ("glue")) P.glue = (float) juce::jlimit (0.0, 1.0, numberIn (root, "glue", 0.4));
    if (auto* pads = root.getChildByName ("PADFX"))
        for (auto* pe : pads->getChildWithTagNameIterator ("PAD"))
        {
            const int p = pe->getIntAttribute ("index", -1);
            if (p < 0 || p >= nb::kNumPads) continue;
            int i = 0;
            for (auto* ie : pe->getChildWithTagNameIterator ("INSERT")) if (i < nb::kNumInserts) P.padFx[(size_t) p].inserts[(size_t) i++] = readFx (ie);
        }
    if (auto* win = root.getChildByName ("WINDOWS"))
    {
        for (auto* fe : win->getChildWithTagNameIterator ("FS"))
        {
            const int s = fe->getIntAttribute ("slot", -1); if (s < 0 || s >= nb::kNumSlots) continue;
            auto& f = P.fs[(size_t) s];
            f.on = fe->getIntAttribute ("on") != 0; f.src = sourceIn (fe->getIntAttribute ("srcKind"), fe->getIntAttribute ("srcIndex"));
            f.level = (float) juce::jlimit (0.0, 4.0, numberIn (*fe, "level", 1.0)); f.replace = fe->getIntAttribute ("replace", 1) != 0;
            const auto fx = readFx (fe->getChildByName ("FX")); if (fx.kind == nb::CellFx::FrictionStretchFx) f.p = fx.stretch;
        }
        for (auto* be : win->getChildWithTagNameIterator ("BD"))
        {
            const int s = be->getIntAttribute ("slot", -1); if (s < 0 || s >= nb::kNumSlots) continue;
            auto& b = P.bd[(size_t) s];
            b.on = be->getIntAttribute ("on") != 0; b.src = sourceIn (be->getIntAttribute ("srcKind"), be->getIntAttribute ("srcIndex"));
            b.level = (float) juce::jlimit (0.0, 4.0, numberIn (*be, "level", 0.7)); b.replace = be->getIntAttribute ("replace", 0) != 0;
            const auto fx = readFx (be->getChildByName ("FX")); if (fx.kind == nb::CellFx::BounceDelayFx) b.p = fx.bounce;
        }
    }
    if (auto* k = root.getChildByName ("KEYMAP")) readKeyMap (*k, P.keymap);
    if (auto* mx = root.getChildByName ("MATRIX"))
    {
        P.matrix.view = juce::jlimit (0, 2, mx->getIntAttribute ("view", 1));
        P.matrix.seqOn = mx->getIntAttribute ("seqOn", 1) != 0; P.matrix.oneShotOn = mx->getIntAttribute ("oneShotOn", 1) != 0; P.matrix.sampleOn = mx->getIntAttribute ("sampleOn", 1) != 0;
        P.matrix.seqIndex = juce::jlimit (0, 32, mx->getIntAttribute ("seqIndex")); P.matrix.oneShotIndex = juce::jlimit (0, 32, mx->getIntAttribute ("oneShotIndex")); P.matrix.sampleIndex = juce::jlimit (0, 32, mx->getIntAttribute ("sampleIndex"));
        if (auto* e = mx->getChildByName ("SEQ")) readSeq (*e, P.matrix.seq);
        if (auto* e = mx->getChildByName ("ONESHOT")) readOneShot (*e, P.matrix.oneShot);
        if (auto* e = mx->getChildByName ("SAMPLE")) readSample (*e, P.matrix.sample);
    }
    if (auto* g = root.getChildByName ("GRID")) readGrid (*g, P.grid);
    if (auto* m = root.getChildByName ("MOD")) readMod (*m, P.mod);
    if (auto* m = root.getChildByName ("MIDI")) readMidi (*m, P.midi);
    if (auto* sg = root.getChildByName ("SONG")) readSong (*sg, P.song);
    if (auto* c = root.getChildByName ("CHAIN")) readChain (*c, P.chain);
    if (auto* ls = root.getChildByName ("LANES")) readLanes (*ls, P);
    if (auto* lm = root.getChildByName ("LAYERMIX")) readLayerMix (*lm, P);
    if (auto* ds = root.getChildByName ("DRUMSLAYERS")) readDrumsLayers (*ds, P);
    if (auto* lv = root.getChildByName ("LEVERS")) readLevers (*lv, P);
    if (auto* st = root.getChildByName ("STEREO")) readStereo (*st, P);
    if (auto* tf = root.getChildByName ("TABFX")) readTabFx (*tf, P);
}
inline void fromXml (const juce::XmlElement& root, nb::Project& P)
{
    P = nb::Project();
    readInto (root, P);
}

} // namespace io

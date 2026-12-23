#include "Glass.h"
#include "GlassData.h"
#include "../neobeat/shared/Njq.h"
#include "../neobeat/shared/NumberIn.h"
#include <cmath>
#include <map>
#include <unordered_map>

namespace ui::glass
{
// ================================================================== the glass you chose
const std::vector<Colour>& colours()
{
    static const std::vector<Colour> c {
        { "Clear", { 1, 1, 1 }, { 1, 1 }, .5f }, { "Ice", { .74f, .92f, 1 }, { .911f, .943f }, .5f }, { "Smoke", { .5f, .5f, .52f }, { .55f, .725f }, .5f }, { "Black", { .17f, .17f, .19f }, { .238f, .238f }, 1 },
        { "Rose", { 1, .58f, .7f }, { .683f, .824f }, .5f }, { "Coral", { 1, .48f, .38f }, { .593f, .767f }, .5f }, { "Red", { .94f, .24f, .2f }, { .394f, .631f }, .5f }, { "Wine", { .56f, .1f, .18f }, { .233f, .233f }, 1 },
        { "Orange", { 1, .44f, .1f }, { .546f, .733f }, .5f }, { "Amber", { 1, .67f, .22f }, { .721f, .84f }, .5f }, { "Lemon", { 1, .93f, .26f }, { .91f, .944f }, .5f }, { "Olive", { .54f, .56f, .2f }, { .581f, .741f }, .5f },
        { "Lime", { .7f, 1, .22f }, { .919f, .934f }, .5f }, { "Mint", { .58f, 1, .78f }, { .935f, .945f }, .5f }, { "Green", { .18f, .8f, .34f }, { .712f, .794f }, .5f }, { "Teal", { .12f, .62f, .6f }, { .589f, .722f }, .5f },
        { "Aqua", { .28f, .95f, .97f }, { .87f, .893f }, .5f }, { "Blue", { .3f, .6f, 1 }, { .622f, .76f }, .5f }, { "Navy", { .11f, .17f, .52f }, { .248f, .248f }, 1 }, { "Lavender", { .78f, .7f, 1 }, { .759f, .862f }, .5f },
        { "Purple", { .6f, .34f, .96f }, { .469f, .679f }, .5f }, { "Magenta", { 1, .24f, .74f }, { .432f, .662f }, .5f }, { "Plum", { .41f, .115f, .39f }, { .238f, .238f }, 1 }, { "Dark brown", { .56f, .33f, .19f }, { .414f, .636f }, .5f } };
    return c;
}

namespace
{
juce::File choiceFile() { return shared::dir().getChildFile ("NeoBeat glass.txt"); }
Choice& chosen()
{
    static Choice c = []
    {
        Choice x;
        juce::StringArray lines; choiceFile().readLines (lines);
        for (const auto& l : lines)
        {
            const auto k = l.upToFirstOccurrenceOf ("=", false, false).trim(), v = l.fromFirstOccurrenceOf ("=", false, false).trim();
            if (k == "colour") { for (int i = 0; i < (int) colours().size(); ++i) if (v.equalsIgnoreCase (colours()[(size_t) i].name)) x.colour = i; }
            if (k == "day") x.day = v == "yes";
            if (k == "night clear") x.night = nsr::numberOf (v, 0.0f, 1.0f, x.night);
            if (k == "day clear") x.light = nsr::numberOf (v, 0.0f, 1.0f, x.light);
        }
        return x;
    }();
    return c;
}
int changes = 1;
On surface = On::Glass;
int accentLayer = 0;
const Colour& pane() { return colours()[(size_t) juce::jlimit (0, (int) colours().size() - 1, chosen().colour)]; }
// how light it is behind what is written: measured from the four looks and from every colour laid over them (tools/glass)
float behindGlass()
{
    const float f = 1.0f - clear(); const bool day = chosen().day;
    const float e = day ? .237f + (.720f - .237f) * f : .203f + (.323f - .203f) * f, a = day ? f : 0.0f;
    return std::pow ((e + .055f) / 1.055f, 2.4f) * (pane().behind[0] + (pane().behind[1] - pane().behind[0]) * a);
}
float behindPage()
{
    const float f = 1.0f - clear();
    if (! chosen().day) return .008f;
    return (.654f + .072f * f) * (pane().behind[0] + (pane().behind[1] - pane().behind[0]) * f);
}
// by day the display is a light page, unless the glass over it is one of the darkest
bool lightPage() { return chosen().day && behindPage() > .22f; }
}
const Choice& choice() { return chosen(); }
int version() { return changes; }
float clear() { return chosen().day ? chosen().light : chosen().night; }
void choose (const Choice& c, bool keep)
{
    chosen() = c; ++changes;
    if (! keep) return;
    juce::String t;
    t << "colour=" << colours()[(size_t) juce::jlimit (0, (int) colours().size() - 1, c.colour)].name << "\nday=" << (c.day ? "yes" : "no") << "\nnight clear=" << juce::String (c.night, 2) << "\nday clear=" << juce::String (c.light, 2) << "\n";
    shared::dir().createDirectory(); choiceFile().replaceWithText (t);
}

// ================================================================== lettering and lines
void on (On s) { surface = s; }
On now() { return surface; }
bool darkInk() { return surface == On::Page ? lightPage() : behindGlass() > .179f; }
// Lettering as light or as dark as it has to be to stand out from what is behind it: a contrast of 10 for what is
// chosen, 7 for the rest and 4.8 for what is empty.
juce::Colour ink (int k)
{
    static const float contrast[] = { 10.0f, 7.0f, 4.8f }, darkest[] = { .005f, .02f, .055f }, lightest[] = { .95f, .61f, .37f };
    k = juce::jlimit (0, 2, k);
    const bool dark = darkInk(); const float b = (surface == On::Page ? behindPage() : behindGlass()) + .05f;
    const float y = dark ? juce::jlimit (0.0f, darkest[k], b / contrast[k] - .05f) : std::min (1.0f, std::max (lightest[k], contrast[k] * b - .05f));
    const float v = y <= .0031f ? 12.92f * y : 1.055f * std::pow (y, 1.0f / 2.4f) - .055f;
    auto ch = [v] (float q) { return (juce::uint8) juce::jlimit (0, 255, juce::roundToInt (255.0f * v * q)); };
    return dark ? juce::Colour (ch (.86f), ch (1.05f), ch (.97f)) : juce::Colour (ch (.97f), ch (1.01f), ch (.99f));
}
juce::Colour veil (float a) { return darkInk() ? juce::Colour (16, 26, 22).withAlpha (std::min (1.0f, a * 1.15f)) : juce::Colour (236, 246, 241).withAlpha (std::min (1.0f, a)); }
juce::Colour line() { return veil (.32f); }
juce::Colour page() { return lightPage() ? juce::Colour (0xffe6ebe8) : juce::Colour (0xff0b0d0c); }
juce::Colour lamp (int layer)
{
    static const juce::uint32 c[] = { 0xffb2e2ff, 0xffffd6aa, 0xffbaf6d6, 0xffffc4d8, 0xffdec4ff, 0xffa8f0f6, 0xffc8d2ff, 0xfff2ccff, 0xffffe4bc, 0xffdcf4b8 };
    return juce::Colour (c[juce::jlimit (0, 9, layer)]);
}
juce::Colour tint (int layer)
{
    static const juce::uint32 c[] = { 0xff0c5486, 0xff964e0a, 0xff0a6a42, 0xff96284f, 0xff68369e, 0xff0a6470, 0xff3a4ba0, 0xff84309a, 0xff86600c, 0xff4c6a0e };
    return darkInk() ? juce::Colour (c[juce::jlimit (0, 9, layer)]) : lamp (layer);
}
juce::Colour tone (juce::Colour c)
{
    if (! darkInk()) return c.getPerceivedBrightness() < .5f ? c.interpolatedWith (juce::Colours::white, .45f) : c;
    return c.getPerceivedBrightness() > .45f ? c.withMultipliedSaturation (2.4f).withMultipliedBrightness (.52f) : c;
}
void accent (int layer) { accentLayer = layer; }
int accent() { return accentLayer; }

// ================================================================== the pictures
namespace
{
struct Raw { int w = 0, h = 0; std::vector<juce::uint8> px; int ch = 3; bool empty() const { return px.empty(); } };
Raw decode (const char* data, int size, bool grey = false)
{
    Raw r;
    const auto im = juce::ImageFileFormat::loadFrom (data, (size_t) size);
    if (! im.isValid()) return r;
    r.w = im.getWidth(); r.h = im.getHeight(); r.ch = grey ? 1 : 3; r.px.resize ((size_t) (r.w * r.h * r.ch));
    const juce::Image::BitmapData b (im, juce::Image::BitmapData::readOnly);
    for (int y = 0; y < r.h; ++y)
    {
        auto* o = &r.px[(size_t) (y * r.w * r.ch)];
        for (int x = 0; x < r.w; ++x) { const auto c = b.getPixelColour (x, y); if (grey) *o++ = c.getGreen(); else { *o++ = c.getRed(); *o++ = c.getGreen(); *o++ = c.getBlue(); } }
    }
    return r;
}
// one picture at another size: every new point is a weighted sum of the ones near it (Mitchell's filter, wider when it shrinks)
Raw resized (const Raw& s, int W, int H)
{
    if (s.empty() || (s.w == W && s.h == H)) return s;
    struct Tap { int first; std::vector<int> w; };
    auto taps = [] (int from, int to)
    {
        std::vector<Tap> t ((size_t) to); const double ratio = (double) from / to, wide = std::max (1.0, ratio);
        for (int i = 0; i < to; ++i)
        {
            const double c = (i + 0.5) * ratio - 0.5; const int a = (int) std::ceil (c - 2.0 * wide), b = (int) std::floor (c + 2.0 * wide);
            std::vector<double> w; double sum = 0.0;
            for (int k = a; k <= b; ++k) { const double x = std::fabs ((k - c) / wide); const double v = x < 1.0 ? (7.0 * x * x * x - 12.0 * x * x + 16.0 / 3.0) / 6.0 : x < 2.0 ? (-7.0 / 3.0 * x * x * x + 12.0 * x * x - 20.0 * x + 32.0 / 3.0) / 6.0 : 0.0; w.push_back (v); sum += v; }
            t[(size_t) i].first = a; int all = 0; for (double v : w) { const int q = (int) std::lround (v / sum * 4096.0); t[(size_t) i].w.push_back (q); all += q; }
            t[(size_t) i].w[w.size() / 2] += 4096 - all;
        }
        return t;
    };
    const auto tx = taps (s.w, W), ty = taps (s.h, H); const int ch = s.ch;
    std::vector<juce::int16> mid ((size_t) (W * s.h * ch));
    for (int y = 0; y < s.h; ++y)
    {
        const auto* in = &s.px[(size_t) (y * s.w * ch)]; auto* o = &mid[(size_t) (y * W * ch)];
        for (int x = 0; x < W; ++x)
        {
            const auto& t = tx[(size_t) x]; int v[3] = { 0, 0, 0 };
            for (size_t k = 0; k < t.w.size(); ++k) { const auto* p = in + juce::jlimit (0, s.w - 1, t.first + (int) k) * ch; for (int c = 0; c < ch; ++c) v[c] += t.w[k] * p[c]; }
            for (int c = 0; c < ch; ++c) *o++ = (juce::int16) (v[c] >> 6);                 // (six bits kept for the second pass)
        }
    }
    Raw r; r.w = W; r.h = H; r.ch = ch; r.px.resize ((size_t) (W * H * ch)); std::vector<int> acc ((size_t) (W * ch));
    for (int y = 0; y < H; ++y)
    {
        const auto& t = ty[(size_t) y]; std::fill (acc.begin(), acc.end(), 1 << 17);
        for (size_t k = 0; k < t.w.size(); ++k) { const auto* p = &mid[(size_t) (juce::jlimit (0, s.h - 1, t.first + (int) k) * W * ch)]; const int w = t.w[k]; for (size_t i = 0; i < acc.size(); ++i) acc[i] += w * p[i]; }
        auto* o = &r.px[(size_t) (y * W * ch)]; for (size_t i = 0; i < acc.size(); ++i) o[i] = (juce::uint8) juce::jlimit (0, 255, acc[i] >> 18);
    }
    return r;
}

struct Pics { const char* data[5]; int size[5]; };       // night clear, night frosted, day clear, day frosted, and how many panes are in the way
Pics picsOf (Box b)
{
    using namespace glassdata;
    if (b == Box::Drums) return { { drums_nc_jpg, drums_nf_jpg, drums_dc_jpg, drums_df_jpg, drums_panes_jpg }, { drums_nc_jpgSize, drums_nf_jpgSize, drums_dc_jpgSize, drums_df_jpgSize, drums_panes_jpgSize } };
    return { { room_nc_jpg, room_nf_jpg, room_dc_jpg, room_df_jpg, room_panes_jpg }, { room_nc_jpgSize, room_nf_jpgSize, room_dc_jpgSize, room_df_jpgSize, room_panes_jpgSize } };
}
// what the colour does to light that has crossed this many panes (0..255 is 0..9 of them), as it is laid over the picture
std::array<std::array<juce::uint8, 256>, 3> through()
{
    std::array<std::array<juce::uint8, 256>, 3> t; const auto& p = pane();
    const float f = 1.0f - clear(), over = 1.0f - (1.0f - p.milky) * (chosen().day ? f : 0.0f);
    for (size_t c = 0; c < 3; ++c) for (size_t i = 0; i < 256; ++i) t[c][i] = (juce::uint8) juce::roundToInt (255.0f * (1.0f - over + over * std::pow (p.pane[c], (float) i / 255.0f * 9.0f / 2.0f / 2.2f)));
    return t;
}
struct BoxCache
{
    // the two looks between which the glass stands, and the panes, at the size asked for last
    int w = 0, h = 0; bool day = false, have = false; Raw a, b, panes;
    int seen = 0; juce::Image pic;
    int softSeen = 0, softW = 0; juce::Image soft;        // what the plates on the left stand on, blurred, at half the size
    int rightSeen = 0, rightW = 0; juce::Image right;     // its right side, to be laid over the other box
    int hazeSeen = 0; juce::Image haze;                   // all of it, far out of focus: what windows stand on
    int wantW = 0; juce::uint32 since = 0;                // the size asked for since the picture was made, and when
};
bool drawAgain = false;
constexpr int kSoftX = 40, kSoftY = 60, kSoftW = 240, kSoftH = 700;        // that part of the window
Box lastBox = Box::Drums;
struct Small { juce::Image pic; int seen = 0; };
// Everything that is kept between two drawings: the pictures and the fonts. It goes when JUCE does, with the last NeoBeat that is open,
// and is made again for the next one. It must not wait for the program itself to end. On a Mac a font that goes asks JUCE's list of fonts
// to forget it; by then that list is gone, and the music program would close with "quit unexpectedly".
struct Kept final : private juce::DeletedAtShutdown
{
    BoxCache boxes[2]; Small small[3]; std::map<int, juce::Image> lamps; juce::Typeface::Ptr faces[4];
    static Kept& here() { if (one == nullptr) one = new Kept(); return *one; }
    ~Kept() override { one = nullptr; }
private:
    static inline Kept* one = nullptr;
};
BoxCache& cacheOf (Box b) { return Kept::here().boxes[b == Box::Drums ? 0 : 1]; }

// the small things: what each adds, and how much of what is behind it is left. Cut from the renders by tools/glass/develop.py
// as two pictures side by side - added on the left, let through on the right - with the panes in a third.
juce::Image smallPicture (const char* clearData, int clearSize, const char* milkyData, int milkySize)
{
    const auto a = decode (clearData, clearSize), b = decode (milkyData, milkySize);
    if (a.empty() || b.empty() || a.w != b.w) return {};
    const int w = a.w / 3, h = a.h; const float f = 1.0f - clear(); const auto t = through();
    juce::Image im (juce::Image::ARGB, w, h, true); juce::Image::BitmapData o (im, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            auto at = [&] (const Raw& r, int part, int c) { return (float) r.px[(size_t) ((y * r.w + part * w + x) * 3 + c)]; };
            auto both = [&] (int part, int c) { return at (a, part, c) * (1.0f - f) + at (b, part, c) * f; };
            const int all = juce::roundToInt (both (2, 0)), under = juce::roundToInt (both (2, 1));                 // the panes with it and without it
            float add[3], left = 0.0f;
            for (int c = 0; c < 3; ++c) { add[c] = both (0, c) * t[(size_t) c][(size_t) all] / 255.0f; left += both (1, c) * (float) t[(size_t) c][(size_t) all] / std::max (1.0f, (float) t[(size_t) c][(size_t) under]) / 3.0f; }
            reinterpret_cast<juce::PixelARGB*> (o.getPixelPointer (x, y))->setARGB ((juce::uint8) juce::jlimit (0, 255, juce::roundToInt (255.0f - left)), (juce::uint8) juce::jlimit (0.0f, 255.0f, add[0]), (juce::uint8) juce::jlimit (0.0f, 255.0f, add[1]), (juce::uint8) juce::jlimit (0.0f, 255.0f, add[2]));
        }
    return im;
}
const juce::Image& small (int which)       // 0 a knob's cap, 1 a plate, 2 the levers' eight beads
{
    auto& m = Kept::here().small[which];
    if (m.seen == changes) return m.pic;
    m.seen = changes; const bool day = chosen().day;
    using namespace glassdata;
    if (which == 0) m.pic = day ? smallPicture (knob_dc_png, knob_dc_pngSize, knob_df_png, knob_df_pngSize) : smallPicture (knob_nc_png, knob_nc_pngSize, knob_nf_png, knob_nf_pngSize);
    if (which == 1) m.pic = day ? smallPicture (slab_dc_png, slab_dc_pngSize, slab_df_png, slab_df_pngSize) : smallPicture (slab_nc_png, slab_nc_pngSize, slab_nf_png, slab_nf_pngSize);
    if (which == 2) m.pic = day ? smallPicture (beads_dc_png, beads_dc_pngSize, beads_df_png, beads_df_pngSize) : smallPicture (beads_nc_png, beads_nc_pngSize, beads_nf_png, beads_nf_pngSize);
    return m.pic;
}
// a light alone, in a layer's colour: only added to what is behind it (its pixels carry colour and no cover)
const juce::Image& lampPicture (Light l, int layer)
{
    auto& im = Kept::here().lamps[(int) l * 16 + juce::jlimit (0, 9, layer)];
    if (im.isValid()) return im;
    using namespace glassdata;
    const char* d[] = { lit_lanes_jpg, lit_rim_jpg, lit_play_jpg, lit_slab_jpg, lit_keys_jpg }; const int n[] = { lit_lanes_jpgSize, lit_rim_jpgSize, lit_play_jpgSize, lit_slab_jpgSize, lit_keys_jpgSize };
    const auto r = decode (d[(int) l], n[(int) l]); const auto c = lamp (layer);
    im = juce::Image (juce::Image::ARGB, std::max (1, r.w), std::max (1, r.h), true);
    juce::Image::BitmapData o (im, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < r.h; ++y) for (int x = 0; x < r.w; ++x)
    {
        const auto* p = &r.px[(size_t) ((y * r.w + x) * 3)];
        reinterpret_cast<juce::PixelARGB*> (o.getPixelPointer (x, y))->setARGB (0, (juce::uint8) (p[0] * c.getRed() / 255), (juce::uint8) (p[1] * c.getGreen() / 255), (juce::uint8) (p[2] * c.getBlue() / 255));
    }
    return im;
}
}

const juce::Image& box (Box which, int W, int H)
{
    auto& c = cacheOf (which);
    if (c.pic.isValid() && c.seen == changes && c.w == W && c.h == H) return c.pic;
    const bool day = chosen().day;
    if (! c.have || c.w != W || c.h != H || c.day != day)
    {
        const auto p = picsOf (which); const int k = day ? 2 : 0;
        c.a = resized (decode (p.data[k], p.size[k]), W, H); c.b = resized (decode (p.data[k + 1], p.size[k + 1]), W, H);
        if (c.panes.empty() || c.w != W || c.h != H) c.panes = resized (decode (p.data[4], p.size[4], true), W, H);
        c.w = W; c.h = H; c.day = day; c.have = true;
    }
    if (! c.pic.isValid() || c.pic.getWidth() != W || c.pic.getHeight() != H) c.pic = juce::Image (juce::Image::RGB, W, H, false);
    if (! c.a.empty() && ! c.b.empty() && ! c.panes.empty())
    {
        const int f = juce::roundToInt (256.0f * (1.0f - clear())), e = 256 - f; const auto t = through();
        juce::Image::BitmapData o (c.pic, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < H; ++y)
        {
            const auto* a = &c.a.px[(size_t) (y * W * 3)]; const auto* b = &c.b.px[(size_t) (y * W * 3)]; const auto* n = &c.panes.px[(size_t) (y * W)];
            for (int x = 0; x < W; ++x, a += 3, b += 3, ++n)
            {
                auto mix = [&] (size_t ch) { return (juce::uint8) ((((a[ch] * e + b[ch] * f) >> 8) * (t[ch][*n] + 1)) >> 8); };
                o.setPixelColour (x, y, juce::Colour (mix (0), mix (1), mix (2)));
            }
        }
    }
    c.seen = changes;
    return c.pic;
}
namespace
{
// The board as it is seen through a plate standing on the glass: out of focus. Three passes of a running mean each way are
// as good as a bell curve, and this small a piece of the picture takes a few milliseconds, once per size and glass.
const juce::Image& softBoard (BoxCache& c)
{
    if (c.soft.isValid() && c.softSeen == changes && c.softW == c.pic.getWidth()) return c.soft;
    c.softSeen = changes; c.softW = c.pic.getWidth(); c.soft = {};
    if (! c.pic.isValid()) return c.soft;
    const int cw = c.pic.getWidth(), ch = c.pic.getHeight(); const float s = (float) cw / 1440.0f; const int W = std::max (4, juce::roundToInt ((float) kSoftW * s / 2.0f)), H = std::max (4, juce::roundToInt ((float) kSoftH * s / 2.0f)), X = juce::roundToInt ((float) kSoftX * s), Y = juce::roundToInt ((float) kSoftY * s);
    std::vector<int> v ((size_t) (W * H * 3)), out (v.size());
    {
        const juce::Image::BitmapData in (c.pic, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x)
        {
            int sum[3] = { 0, 0, 0 };
            for (int q = 0; q < 4; ++q) { const auto p = in.getPixelColour (std::min (cw - 1, X + 2 * x + (q & 1)), std::min (ch - 1, Y + 2 * y + (q >> 1))); sum[0] += p.getRed(); sum[1] += p.getGreen(); sum[2] += p.getBlue(); }
            for (int k = 0; k < 3; ++k) v[(size_t) ((y * W + x) * 3 + k)] = sum[k] * 16;
        }
    }
    const int rad = std::max (1, juce::roundToInt (2.6f * s));
    auto pass = [&] (int count, int length, int step, int next)
    {
        for (int i = 0; i < count; ++i) for (int k = 0; k < 3; ++k)
        {
            const int* a = &v[(size_t) (i * next + k)]; int* o = &out[(size_t) (i * next + k)]; auto at = [&] (int j) { return a[juce::jlimit (0, length - 1, j) * step]; };
            int sum = 0; for (int j = -rad; j <= rad; ++j) sum += at (j);
            for (int j = 0; j < length; ++j) { o[j * step] = sum / (2 * rad + 1); sum += at (j + rad + 1) - at (j - rad); }
        }
        v.swap (out);
    };
    for (int n = 0; n < 3; ++n) { pass (H, W, 3, W * 3); pass (W, H, W * 3, 3); }
    c.soft = juce::Image (juce::Image::RGB, W, H, false);
    juce::Image::BitmapData o (c.soft, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) { const int* p = &v[(size_t) ((y * W + x) * 3)]; o.setPixelColour (x, y, juce::Colour ((juce::uint8) (p[0] >> 6), (juce::uint8) (p[1] >> 6), (juce::uint8) (p[2] >> 6))); }
    return c.soft;
}
}
namespace
{
// The picture for a window this big. While the window is being dragged to another size, the one there is stretched, and made
// again once the size has stood still for a moment.
const juce::Image& boxFor (Box which, int W, int H)
{
    auto& c = cacheOf (which);
    if (c.pic.isValid() && c.seen == changes && c.pic.getWidth() != W)
    {
        const auto now = juce::Time::getMillisecondCounter();
        if (c.wantW != W) { c.wantW = W; c.since = now; }
        if (now - c.since < 150) { drawAgain = true; return c.pic; }
    }
    c.wantW = 0;
    return box (which, W, H);
}
constexpr int kRightX = 1099, kRightFade = 9, kRightW = 301, kRightY = 76, kRightH = 669;      // the right side, in the window's pixels
const juce::Image& rightSide (Box which, int W, int H)
{
    auto& c = cacheOf (which); const auto& im = boxFor (which, W, H);
    if (c.right.isValid() && c.rightSeen == changes && c.rightW == im.getWidth()) return c.right;
    c.rightSeen = changes; c.rightW = im.getWidth();
    const float s = (float) im.getWidth() / 1440.0f; const int X = juce::roundToInt ((float) kRightX * s), Y = juce::roundToInt ((float) kRightY * s), w = std::min (im.getWidth() - X, juce::roundToInt ((float) kRightW * s)), h = std::min (im.getHeight() - Y, juce::roundToInt ((float) kRightH * s));
    c.right = juce::Image (juce::Image::ARGB, std::max (1, w), std::max (1, h), true);
    const juce::Image::BitmapData in (im, juce::Image::BitmapData::readOnly); juce::Image::BitmapData o (c.right, juce::Image::BitmapData::writeOnly);
    for (int x = 0; x < w; ++x)
    {
        const float u = juce::jlimit (0.0f, 1.0f, ((float) x + 0.5f) / ((float) kRightFade * s)), a = u * u * (3.0f - 2.0f * u);
        for (int y = 0; y < h; ++y) o.setPixelColour (x, y, in.getPixelColour (X + x, Y + y).withAlpha (a));
    }
    return c.right;
}
}
void paintBox (juce::Graphics& g, Box which, bool wired)
{
    // drawn point for point: the picture is made in the size the window has on the screen
    lastBox = which;
    const float s = g.getInternalContext().getPhysicalPixelScaleFactor(); const int W = std::max (8, juce::roundToInt (1440.0f * s)), H = std::max (8, juce::roundToInt (900.0f * s));
    const auto& im = boxFor (which, W, H); const float back = 1440.0f / (float) im.getWidth();
    juce::Graphics::ScopedSaveState keep (g); g.setOpacity (1.0f);
    g.addTransform (juce::AffineTransform::scale (back, 900.0f / (float) im.getHeight()));
    g.drawImageAt (im, 0, 0);
    if (wired == (which == Box::Drums)) return;
    const auto& side = rightSide (which == Box::Drums ? Box::Room : Box::Drums, W, H); const float s2 = (float) cacheOf (which == Box::Drums ? Box::Room : Box::Drums).rightW / 1440.0f;
    g.addTransform (juce::AffineTransform::scale (1.0f / back / s2));                              // (both are the same size but for a moment while the window is dragged)
    g.drawImageAt (side, juce::roundToInt ((float) kRightX * s2), juce::roundToInt ((float) kRightY * s2));
}
bool late() { const bool l = drawAgain; if (! l) return false; for (auto b : { Box::Drums, Box::Room }) { const auto& c = cacheOf (b); if (c.wantW != 0 && juce::Time::getMillisecondCounter() - c.since < 150) return false; } drawAgain = false; return true; }
void rest() { for (auto b : { Box::Drums, Box::Room }) { auto& c = cacheOf (b); if (c.have) { c.have = false; c.a = c.b = c.panes = {}; } } }
void knobCap (juce::Graphics& g, juce::Point<float> c, float r, float alpha)
{
    const auto& im = small (0); if (! im.isValid()) return;
    const float w = 72.0f * r / 18.0f;                                    // the picture is 72 across, for a cap of 18
    g.setOpacity (alpha); g.drawImage (im, juce::Rectangle<float> (w, w).withCentre (c));
}
// the plate's picture stretched in its middle only: its rim and its corners stay as thick as they are
static void nine (juce::Graphics& g, const juce::Image& im, juce::Rectangle<float> to, float scale, float corner)
{
    const int c = juce::roundToInt (corner * scale), W = im.getWidth(), H = im.getHeight();
    const float cx = std::min (corner, to.getWidth() * 0.5f), cy = std::min (corner, to.getHeight() * 0.5f);
    const int sx[] = { 0, c, W - c, W }, sy[] = { 0, c, H - c, H };
    const float dx[] = { to.getX(), to.getX() + cx, to.getRight() - cx, to.getRight() }, dy[] = { to.getY(), to.getY() + cy, to.getBottom() - cy, to.getBottom() };
    for (int j = 0; j < 3; ++j) for (int i = 0; i < 3; ++i)
    {
        const juce::Rectangle<int> s (sx[i], sy[j], sx[i + 1] - sx[i], sy[j + 1] - sy[j]); const juce::Rectangle<float> d (dx[i], dy[j], dx[i + 1] - dx[i], dy[j + 1] - dy[j]);
        if (s.isEmpty() || d.isEmpty()) continue;
        juce::Graphics::ScopedSaveState keep (g);
        g.reduceClipRegion (d.getSmallestIntegerContainer());
        g.drawImageTransformed (im.getClippedImage (s), juce::AffineTransform::scale (d.getWidth() / (float) s.getWidth(), d.getHeight() / (float) s.getHeight()).translated (d.getX(), d.getY()));
    }
}
void slab (juce::Graphics& g, juce::Rectangle<float> r, juce::Point<int> at)
{
    if (const auto& soft = softBoard (cacheOf (lastBox)); soft.isValid())
    {
        juce::FillType f (soft, juce::AffineTransform::scale ((float) kSoftW / (float) soft.getWidth(), (float) kSoftH / (float) soft.getHeight()).translated ((float) (kSoftX - at.x), (float) (kSoftY - at.y)));
        g.setFillType (f); g.fillRoundedRectangle (r, 14.0f);
    }
    const auto& im = small (1); if (! im.isValid()) return;
    g.setOpacity (1.0f); nine (g, im, r.expanded (6.0f), (float) im.getWidth() / 190.0f, 24.0f);      // the plate it was cut from is 178 by 68, and there are 6 round it
}
void leverBead (juce::Graphics& g, int lever, juce::Point<float> c)
{
    const auto& im = small (2); if (! im.isValid()) return;
    const int w = im.getWidth() / 8; g.setOpacity (1.0f);
    g.drawImage (im.getClippedImage ({ juce::jlimit (0, 7, lever) * w, 0, w, im.getHeight() }), juce::Rectangle<float> (24.0f, 24.0f).withCentre (c));
}
void bead (juce::Graphics& g, juce::Point<float> c, float r)
{
    g.setColour (juce::Colours::black.withAlpha (.30f)); g.fillEllipse (juce::Rectangle<float> (2.0f * r + 1.0f, 2.0f * r + 1.0f).withCentre (c.translated (0.0f, 1.0f)));
    juce::ColourGradient b (juce::Colours::white, c.x - r * .28f, c.y - r * .4f, juce::Colour (0xff8d9994), c.x + r * .7f, c.y + r * .95f, true); b.addColour (.45, juce::Colour (0xffdfe6e3));
    g.setGradientFill (b); g.fillEllipse (juce::Rectangle<float> (2.0f * r, 2.0f * r).withCentre (c));
}
void shine (juce::Graphics& g, Light l, juce::Rectangle<float> to, float level, int layer, int lane, juce::Rectangle<float> part)
{
    if (level < .01f) return;
    const auto& im = lampPicture (l, layer); g.setOpacity (std::min (1.0f, level));
    const float s = (float) im.getWidth();
    if (l == Light::Lane) { const int w = im.getWidth() / 2, h = im.getHeight() / 8; g.drawImage (im.getClippedImage ({ (lane % 2) * w, (lane / 2) * h, w, h }), to); return; }
    if (l == Light::Slab) { nine (g, im, to.expanded (6.0f), s / 190.0f, 24.0f); return; }
    if (l == Light::Keys) { const float q = s / 1024.0f; g.drawImage (im.getClippedImage ((part * q).getSmallestIntegerContainer().getIntersection (im.getBounds())), to); return; }
    g.drawImage (im, to);
}

// ================================================================== words
namespace
{
juce::Typeface::Ptr face (int which)
{
    auto& f = Kept::here().faces;
    if (f[which] == nullptr)
    {
        using namespace glassdata;
        const char* d[] = { FunnelSans400_ttf, FunnelSans500_ttf, FunnelDisplay300_ttf, FunnelDisplay400_ttf }; const int n[] = { FunnelSans400_ttfSize, FunnelSans500_ttfSize, FunnelDisplay300_ttfSize, FunnelDisplay400_ttfSize };
        f[which] = juce::Typeface::createSystemTypefaceFor (d[which], (size_t) n[which]);
    }
    return f[which];
}
}
juce::Font sans (float size, bool medium) { return juce::Font (juce::FontOptions (face (medium ? 1 : 0)).withPointHeight (size)); }
juce::Font display (float size, bool light) { return juce::Font (juce::FontOptions (face (light ? 2 : 3)).withPointHeight (size)); }
juce::String say (const juce::String& s)
{
    static std::unordered_map<std::string, juce::String> known;
    const auto key = s.toStdString();
    if (const auto f = known.find (key); f != known.end()) return f->second;
    static const std::map<juce::String, juce::String> as { { "BPM", "bpm" }, { "MIDI", "MIDI" }, { "FX", "FX" }, { "LFO", "LFO" }, { "EQ", "EQ" }, { "IDM", "IDM" }, { "XY", "XY" }, { "FM", "FM" }, { "FFT", "FFT" }, { "NJQ", "NJQ" }, { ".NJQ", ".NJQ" }, { "WAV", "WAV" },
        { "NJS", "NJS" }, { "BD", "BD" }, { "FS", "FS" }, { "CPU", "CPU" }, { "HZ", "Hz" }, { "KHZ", "kHz" }, { "DB", "dB" }, { "MS", "ms" }, { "ST", "st" }, { "NEOBEAT", "NeoBeat" }, { "ABLETON", "Ableton" }, { "ABLETON'S", "Ableton's" }, { "BATCHCUT", "Batchcut" },
        { "MIDIJAQ", "MidiJaQ" }, { "MATRIXXXER", "Matrixxxer" }, { "LAYERMAX", "Layermax" }, { "JACK", "Jack" }, { "RGB", "RGB" }, { "II", "II" }, { "III", "III" }, { "SP", "SP" } };
    juce::StringArray words = juce::StringArray::fromTokens (s, " ", ""); bool first = true;
    // "MAKE THIS A DEFAULT": the article, not a name - but SCENE A keeps its letter
    for (int i = 1; i + 1 < words.size(); ++i) if (words[i] == "A" && words[i - 1] != "SCENE" && words[i - 1] != "|" && words[i + 1].length() > 2 && words[i + 1] == words[i + 1].toUpperCase() && words[i - 1] == words[i - 1].toUpperCase()) words.set (i, "a");
    for (auto& w : words)
    {
        if (w == "|") { w = juce::String::charToString ((juce::juce_wchar) 0x00b7); first = true; continue; }
        if (w.isEmpty()) continue;
        const auto core = w.trimCharactersAtStart ("(\"'").trimCharactersAtEnd (",.:;)?\"'");
        const bool letters = core.containsAnyOf ("ABCDEFGHIJKLMNOPQRSTUVWXYZ"), small_ = core != core.toUpperCase(), odd = core.containsAnyOf ("0123456789_#") || core.length() < 2;
        if (letters && ! small_ && ! odd)
        {
            const auto k = as.find (core.toUpperCase());
            juce::String t = k != as.end() ? k->second : core.toLowerCase();
            if (first && k == as.end()) t = t.substring (0, 1).toUpperCase() + t.substring (1);
            w = w.replace (core, t, true);
        }
        if (core.containsAnyOf ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz")) first = false;
    }
    const auto out = words.joinIntoString (" ");
    if (known.size() > 4000) known.clear();
    return known[key] = out;
}

// ================================================================== the shared drawing code's hand
void paintThumb (juce::Graphics& g, juce::Rectangle<float> r)
{
    const float rad = r.getHeight() * .5f;
    if (darkInk())
    {
        g.setColour (juce::Colour (20, 30, 26).withAlpha (.22f)); g.fillRoundedRectangle (r.translated (0.0f, 1.2f), rad);
        g.setGradientFill (juce::ColourGradient::vertical (juce::Colours::white, r.getY(), juce::Colours::white.withAlpha (.72f), r.getBottom())); g.fillRoundedRectangle (r, rad);
        return;
    }
    g.setGradientFill (juce::ColourGradient::vertical (juce::Colours::white.withAlpha (.28f), r.getY(), juce::Colours::white.withAlpha (.08f), r.getBottom())); g.fillRoundedRectangle (r, rad);
    // light along its upper edge, a little along the lower one
    juce::ColourGradient e = juce::ColourGradient::vertical (juce::Colours::white.withAlpha (.60f), r.getY(), juce::Colours::white.withAlpha (.16f), r.getBottom()); e.addColour (.4, juce::Colours::white.withAlpha (.04f));
    g.setGradientFill (e); g.drawRoundedRectangle (r.reduced (.5f), rad, 1.0f);
}

namespace
{
// what a control stands on: the nearest part of the window above it that says so
On under (const juce::Component* c)
{
    for (; c != nullptr; c = c->getParentComponent()) if (const auto* v = c->getProperties().getVarPointer ("on")) return (int) *v == 1 ? On::Page : On::Glass;
    return surface;
}
}
void stand (const juce::Component& c) { surface = under (&c); }
namespace
{
struct Standing { explicit Standing (const juce::Component& c) : was (surface) { surface = under (&c); } ~Standing() { surface = was; } On was; };

class Hand final : public nsui::Painter
{
public:
    juce::Colour colour (Role r) override
    {
        switch (r)
        {
            case Text: return ink (0);
            case Label: return ink (1);
            case Dim: return ink (1).withMultipliedAlpha (.88f);
            case Accent: return tint (accentLayer);
            case Glow: return tint (accentLayer);
            case LcdText: { Page_ p; return ink (0); }
            case LcdDim: { Page_ p; return ink (1); }
            case Warn: return darkInk() ? juce::Colour (0xffa05a06) : juce::Colour (0xffffcf94);
            case Danger: return darkInk() ? juce::Colour (0xffb0322a) : juce::Colour (0xffff9d92);
        }
        return ink (0);
    }
    juce::Font font (float size, bool bold) override { return sans (size * 1.04f, bold); }
    juce::Font caps (float size) override { return display (size * 1.14f); }
    void chassis (juce::Graphics&, juce::Rectangle<float>) override {}                     // the box is behind everything already
    // a pane: on the glass or on the display, a shade of the same white (or black), with light along its upper edge
    static void pane (juce::Graphics& g, juce::Rectangle<float> r, float rad, float fill, float edge)
    {
        rad = std::min (rad, std::min (r.getWidth(), r.getHeight()) * .5f);
        g.setColour (veil (fill)); g.fillRoundedRectangle (r, rad);
        juce::ColourGradient e = juce::ColourGradient::vertical (veil (edge), r.getY(), veil (edge * .35f), r.getBottom());
        g.setGradientFill (e); g.drawRoundedRectangle (r.reduced (.5f), rad, 1.0f);
    }
    void plate (juce::Graphics& g, juce::Rectangle<float> r, float radius) override { pane (g, r, radius < 0 ? 14.0f : radius, .055f, .16f); }
    void pearl (juce::Graphics& g, juce::Rectangle<float> r, float radius, bool lit) override
    {
        pane (g, r, radius, lit ? .17f : .07f, lit ? .34f : .16f);
        if (lit) { g.setColour (tint (accentLayer).withAlpha (.75f)); g.drawRoundedRectangle (r.reduced (.5f), std::min (radius, std::min (r.getWidth(), r.getHeight()) * .5f), 1.2f); }
    }
    void well (juce::Graphics& g, juce::Rectangle<float> r, float radius) override
    {
        const float rad = std::min (radius < 0 ? 12.0f : radius, std::min (r.getWidth(), r.getHeight()) * .5f);
        if (surface == On::Glass) g.setColour (darkInk() ? juce::Colours::white.withAlpha (.40f) : juce::Colour (2, 8, 6).withAlpha (.50f));
        else g.setColour (darkInk() ? juce::Colours::black.withAlpha (.055f) : juce::Colours::white.withAlpha (.055f));
        g.fillRoundedRectangle (r, rad);
    }
    void lcd (juce::Graphics& g, juce::Rectangle<float> r, float radius) override
    {
        if (surface == On::Page) { g.setColour (darkInk() ? juce::Colours::black.withAlpha (.06f) : juce::Colours::white.withAlpha (.06f)); g.fillRoundedRectangle (r, radius); return; }
        const auto edge = veil (.22f); Page_ p;
        g.setColour (page().withAlpha (.92f)); g.fillRoundedRectangle (r, radius);
        g.setColour (edge); g.drawRoundedRectangle (r.reduced (.5f), radius, 1.0f);
    }
    void gem (juce::Graphics& g, juce::Rectangle<float> r, bool lit, juce::Colour c) override
    {
        if (! lit) { g.setColour (veil (.30f)); g.drawEllipse (r.reduced (1.0f), 1.1f); return; }
        const auto col = c.isTransparent() ? tint (accentLayer) : c;
        g.setColour (col.withAlpha (.22f)); g.fillEllipse (r.expanded (r.getWidth() * .28f));
        g.setColour (col); g.fillEllipse (r.reduced (r.getWidth() * .10f));
        if (! darkInk()) { g.setColour (juce::Colours::white.withAlpha (.85f)); g.fillEllipse (r.reduced (r.getWidth() * .30f)); }
    }
    void label (juce::Graphics& g, const juce::String& t, juce::Rectangle<int> r, juce::Justification j, float size, juce::Colour c) override
    {
        // small capitals become ordinary words, a little larger; a line taller than its box keeps its middle
        g.setFont (sans (juce::jlimit (10.5f, 14.0f, 8.3f + size * .42f))); g.setColour (c);
        g.drawText (say (t), r.expanded (0, 3), j, true);
    }
    void tile (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, const juce::String& text, bool selected, juce::Colour ring) override
    {
        const float rad = std::min (7.0f, r.getHeight() * .4f); const bool solid = fill.getFloatAlpha() > .6f;
        g.setColour (solid ? fill.withAlpha (selected ? .95f : .72f) : fill); g.fillRoundedRectangle (r, rad);
        if (selected) { g.setColour (ink (0)); g.drawRoundedRectangle (r.reduced (.6f), rad, 1.2f); }
        if (! ring.isTransparent()) { g.setColour (ring); g.drawRoundedRectangle (r.expanded (1.5f), 6.5f, 1.4f); }
        if (text.isNotEmpty() && r.getWidth() > 14) { g.setColour (! solid ? ink (selected ? 0 : 1) : fill.getPerceivedBrightness() > .5f ? juce::Colour (0xff101614) : juce::Colours::white); g.setFont (sans (std::min (12.5f, r.getHeight() * .62f))); g.drawText (say (text), r.reduced (4, 0).toNearestInt(), juce::Justification::centredLeft, true); }
    }
    void knob (juce::Graphics& g, juce::Component& c, juce::Rectangle<float> r, const juce::String& name, const juce::String& text, float amount, bool main, bool lit) override
    {
        Standing s (c); KnobFace f; f.label = name; f.text = text; f.amount = amount; f.main = main; f.lit = lit; f.enabled = c.isEnabled(); f.colour = tint (accentLayer);
        paintKnob (g, r, f);
    }
    void segmented (juce::Graphics& g, juce::Component& c, juce::Rectangle<float> r, float chosen, int count) override
    {
        Standing s (c); well (g, r, r.getHeight() * .5f);
        const float w = r.getWidth() / (float) std::max (1, count), x = juce::jlimit (r.getX(), r.getRight() - w, r.getX() + chosen * w); paintThumb (g, { x, r.getY(), w, r.getHeight() });
    }

private:
    struct Page_ { Page_() : was (surface) { surface = On::Page; } ~Page_() { surface = was; } On was; };
};
}

void paintKnob (juce::Graphics& g, juce::Rectangle<float> r, const KnobFace& f)
{
    const auto L = nsui::knobFace (r); const auto c = L.centre; const float k = L.scale;
    juce::Graphics::ScopedSaveState keep (g);
    const float a = f.enabled ? 1.0f : .4f;
    knobCap (g, c, 18.0f * k, a);
    if (f.core)
    {   // the light in its metal middle: on
        const auto col = lamp (accentLayer); g.setGradientFill (juce::ColourGradient (col.withAlpha (.85f * a), c.x, c.y, col.withAlpha (0.0f), c.x + 12.0f * k, c.y, true)); g.fillEllipse (juce::Rectangle<float> (24.0f * k, 24.0f * k).withCentre (c));
        g.setColour (juce::Colours::white.withAlpha (.8f * a)); g.fillEllipse (juce::Rectangle<float> (4.6f * k, 4.6f * k).withCentre (c));
    }
    auto arc = [&] (float from, float to, float w, juce::Colour col)
    {
        juce::Path p; const float lo = juce::degreesToRadians (-135.0f), sweep = juce::degreesToRadians (270.0f);
        p.addCentredArc (c.x, c.y, 24.5f * k, 24.5f * k, 0.0f, lo + sweep * std::min (from, to), lo + sweep * std::max (from, to), true);
        g.setColour (col.withMultipliedAlpha (a)); g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    arc (0.0f, 1.0f, 1.3f, line());
    const float v = juce::jlimit (0.0f, 1.0f, f.amount);
    if (std::fabs (v - f.from) > .004f) arc (f.from, v, f.main ? 3.0f : 2.1f, f.on ? f.colour : f.colour.withMultipliedAlpha (.35f));
    if (f.lit) arc (0.0f, 1.0f, 5.0f, f.colour.withAlpha (.25f));
    const float t = juce::degreesToRadians (-135.0f + 270.0f * v); const juce::Point<float> d (std::sin (t), -std::cos (t));
    const juce::Line<float> p (c + d * (9.5f * k), c + d * (16.0f * k));
    g.setColour ((darkInk() ? juce::Colours::white.withAlpha (.5f) : juce::Colour (0, 6, 4).withAlpha (.6f)).withMultipliedAlpha (a)); g.drawLine (p, 3.8f * k);
    g.setColour (ink (f.on ? 0 : 2).withMultipliedAlpha (a)); g.drawLine (p, 2.0f * k);
    if (! L.label.isEmpty()) { g.setFont (sans (12.0f)); g.setColour (ink (f.core ? 0 : f.on ? 1 : 2).withMultipliedAlpha (a)); g.drawFittedText (say (f.label), L.label.toNearestInt(), juce::Justification::centred, 1, .75f); }
    if (! L.value.isEmpty()) { g.setFont (sans (12.0f)); g.setColour ((L.label.isEmpty() ? ink (0) : ink (1)).withMultipliedAlpha (a)); g.drawFittedText (f.text, L.value.toNearestInt(), juce::Justification::centred, 1, .75f); }
}

// ================================================================== JUCE's own controls
namespace
{
class GlassLook final : public juce::LookAndFeel_V4
{
public:
    GlassLook() { read(); }
    void read()
    {
        surface = On::Page;
        const auto text = ink (0), rest = ink (1), back = page().withAlpha (.975f); surface = On::Glass;
        setColour (juce::PopupMenu::backgroundColourId, back); setColour (juce::PopupMenu::textColourId, text); setColour (juce::PopupMenu::headerTextColourId, rest);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, text.withAlpha (.12f)); setColour (juce::PopupMenu::highlightedTextColourId, text);
        setColour (juce::TooltipWindow::backgroundColourId, back); setColour (juce::TooltipWindow::textColourId, text); setColour (juce::TooltipWindow::outlineColourId, text.withAlpha (.18f));
        setColour (juce::AlertWindow::backgroundColourId, back); setColour (juce::AlertWindow::textColourId, text); setColour (juce::AlertWindow::outlineColourId, text.withAlpha (.2f));
        setColour (juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack); setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack); setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::TextEditor::highlightColourId, juce::Colour (0x5a8fc8e8)); setColour (juce::CaretComponent::caretColourId, juce::Colour (0xff8fd0f4));
        setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack); setColour (juce::Slider::trackColourId, juce::Colours::transparentBlack);
    }
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font& f) override
    {   // (anything that asks for the system's plain font gets ours)
        if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName()) return face (f.isBold() ? 1 : 0);
        return LookAndFeel_V4::getTypefaceForFont (f);
    }

    static bool inRow (const juce::Component& b) { return dynamic_cast<const nsui::Segmented*> (b.getParentComponent()) != nullptr; }
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        Standing s (b);
        if ((bool) b.getProperties().getWithDefault ("bare", false)) return;
        const auto r = b.getLocalBounds().toFloat().reduced (inRow (b) ? 0.0f : 1.0f); const float rad = std::min (r.getHeight() * .5f, 15.0f);
        const auto chosenColour = b.isColourSpecified (juce::TextButton::buttonOnColourId) ? b.findColour (juce::TextButton::buttonOnColourId) : juce::Colours::transparentBlack;
        if (b.getToggleState() && ! inRow (b))
        {
            paintThumb (g, r);
            if (chosenColour.isOpaque()) { g.setColour (chosenColour.withAlpha (.42f)); g.fillRoundedRectangle (r, rad); }
            return;
        }
        if (inRow (b)) { if (over && ! b.getToggleState()) { g.setColour (veil (.08f)); g.fillRoundedRectangle (r, r.getHeight() * .5f); } return; }
        g.setColour (veil (! b.isEnabled() ? .035f : down ? .20f : over ? .14f : .08f)); g.fillRoundedRectangle (r, rad);
    }
    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return sans (juce::jlimit (11.0f, 13.5f, (float) h * .46f)); }
    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool over, bool) override
    {
        Standing s (b);
        const bool strong = b.getToggleState() || over || (bool) b.getProperties().getWithDefault ("strong", false), keep = (bool) b.getProperties().getWithDefault ("keepCase", false);
        g.setFont (getTextButtonFont (b, b.getHeight())); g.setColour (! b.isEnabled() ? ink (2).withMultipliedAlpha (.55f) : ink (strong ? 0 : 1));
        const auto j = (bool) b.getProperties().getWithDefault ("left", false) ? juce::Justification::centredLeft : juce::Justification::centred;
        g.drawFittedText (keep ? b.getButtonText() : say (b.getButtonText()), b.getLocalBounds().reduced ((bool) b.getProperties().getWithDefault ("bare", false) ? 0 : 5, 0), j, 1, .72f);
    }
    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool) override
    {
        Standing s (b); const auto r = b.getLocalBounds().toFloat();
        nsui::paintGem (g, { r.getX() + 3.0f, r.getCentreY() - 5.0f, 10.0f, 10.0f }, b.getToggleState());
        g.setFont (sans (12.5f)); g.setColour (ink (b.getToggleState() ? 0 : 1)); g.drawFittedText (say (b.getButtonText()), b.getLocalBounds().withTrimmedLeft (20), juce::Justification::centredLeft, 1, .75f);
    }
    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& b) override
    {
        Standing s (b); const juce::Rectangle<float> r (0.0f, 0.0f, (float) w, (float) h);
        g.setColour (veil (b.isMouseOver (true) ? .13f : .08f)); g.fillRoundedRectangle (r.reduced (.5f), std::min (13.0f, (float) h * .5f));
        juce::Path p; const float x = (float) w - 15.0f, y = (float) h * .5f; p.startNewSubPath (x - 3.5f, y - 1.8f); p.lineTo (x, y + 1.8f); p.lineTo (x + 3.5f, y - 1.8f);
        g.setColour (ink (1)); g.strokePath (p, juce::PathStrokeType (1.3f));
        b.setColour (juce::ComboBox::textColourId, ink (0));
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return sans (12.8f); }
    void positionComboBoxText (juce::ComboBox& b, juce::Label& l) override { Standing s (b); l.setBounds (6, 1, b.getWidth() - 28, b.getHeight() - 2); l.setFont (getComboBoxFont (b)); l.setColour (juce::Label::textColourId, ink (0)); }
    void fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor& t) override
    {
        Standing s (t); const float rad = t.isMultiLine() ? 10.0f : std::min (15.0f, (float) h * .5f);
        if (surface == On::Glass) g.setColour (darkInk() ? juce::Colours::white.withAlpha (.42f) : juce::Colour (2, 8, 6).withAlpha (.52f)); else g.setColour (veil (t.hasKeyboardFocus (true) ? .12f : .08f));
        g.fillRoundedRectangle (0.0f, 0.0f, (float) w, (float) h, rad);
        t.setColour (juce::TextEditor::textColourId, ink (0)); t.applyColourToAllText (ink (0), true);
    }
    void drawTextEditorOutline (juce::Graphics&, int, int, juce::TextEditor&) override {}
    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle style, juce::Slider& sl) override
    {
        Standing s (sl); const bool up = style == juce::Slider::LinearVertical;
        const juce::Rectangle<float> r ((float) x, (float) y, (float) w, (float) h);
        const auto track = up ? r.withSizeKeepingCentre (2.0f, r.getHeight()) : r.withSizeKeepingCentre (r.getWidth(), 2.0f);
        g.setColour (line()); g.fillRoundedRectangle (track, 1.0f);
        const auto c = sl.isColourSpecified (juce::Slider::trackColourId) ? sl.findColour (juce::Slider::trackColourId) : tint (accentLayer);
        // from the middle where the middle means nothing, else from the low end
        const double lo = sl.getMinimum(), hi = sl.getMaximum(); const bool both = lo < 0.0 && hi > 0.0 && std::fabs (lo + hi) < 1.0e-6 * (hi - lo) + 1.0e-9;
        g.setColour (c.isTransparent() ? tint (accentLayer) : c);
        if (up) { const float from = both ? track.getCentreY() : track.getBottom(); g.fillRect (juce::Rectangle<float> (track.getX(), std::min (from, pos), 2.0f, std::fabs (from - pos))); }
        else { const float from = both ? track.getCentreX() : track.getX(); g.fillRect (juce::Rectangle<float> (std::min (from, pos), track.getY(), std::fabs (from - pos), 2.0f)); }
        bead (g, up ? juce::Point<float> (track.getCentreX(), pos) : juce::Point<float> (pos, track.getCentreY()), std::min (7.0f, (up ? r.getWidth() : r.getHeight()) * .36f));
    }
    juce::Label* createSliderTextBox (juce::Slider& sl) override { auto* l = LookAndFeel_V4::createSliderTextBox (sl); l->setFont (sans (12.5f)); l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack); l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack); return l; }
    void drawLabel (juce::Graphics& g, juce::Label& l) override
    {   // (a slider's own number, and any other label: the lettering of what it stands on)
        Standing s (l); if (l.isBeingEdited()) return;
        const auto t = dynamic_cast<juce::ComboBox*> (l.getParentComponent()) != nullptr ? say (l.getText()) : l.getText();             // (what a list stands on reads as the list does)
        g.setColour (ink (l.isEnabled() ? 0 : 2)); g.setFont (l.getFont()); g.drawFittedText (t, getLabelBorderSize (l).subtractedFrom (l.getLocalBounds()), l.getJustificationType(), 1, .94f);
    }
    int getDefaultScrollbarWidth() override { return 9; }
    void drawScrollbar (juce::Graphics& g, juce::ScrollBar& b, int x, int y, int w, int h, bool vertical, int start, int size, bool over, bool down) override
    {
        Standing s (b); juce::ignoreUnused (x, y);
        auto t = vertical ? juce::Rectangle<float> ((float) w * .5f - 2.0f, (float) start + 2.0f, 4.0f, (float) size - 4.0f) : juce::Rectangle<float> ((float) start + 2.0f, (float) h * .5f - 2.0f, (float) size - 4.0f, 4.0f);
        g.setColour (veil (over || down ? .5f : .28f)); g.fillRoundedRectangle (t, 2.0f);
    }
    // menus, tips and questions: the display's own colour, close to opaque, in the look's letters
    int getPopupMenuBorderSize() override { return 8; }
    juce::Font getPopupMenuFont() override { return sans (13.5f); }
    void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
    {
        Pg p; const juce::Rectangle<float> r (0.0f, 0.0f, (float) w, (float) h);
        g.setColour (findColour (juce::PopupMenu::backgroundColourId));
        if (juce::Desktop::canUseSemiTransparentWindows()) g.fillRoundedRectangle (r, 11.0f); else g.fillAll();
        g.setColour (veil (.24f)); g.drawRoundedRectangle (r.reduced (.5f), 11.0f, 1.0f);
    }
    void drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool separator, bool active, bool lit, bool ticked, bool sub,
                            const juce::String& text, const juce::String& keys, const juce::Drawable*, const juce::Colour*) override
    {
        Pg p; auto r = area.reduced (7, 0);
        if (separator) { g.setColour (veil (.16f)); g.fillRect (r.reduced (8, 0).withSizeKeepingCentre (r.getWidth() - 16, 1)); return; }
        if (lit && active) { g.setColour (veil (.13f)); g.fillRoundedRectangle (r.toFloat(), 7.0f); }
        const auto c = ! active ? ink (2) : lit || ticked ? ink (0) : ink (1);
        if (ticked) { g.setColour (tint (accentLayer)); g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre ({ (float) r.getX() + 10.0f, (float) r.getCentreY() })); }
        g.setColour (c); g.setFont (getPopupMenuFont()); auto t = r.withTrimmedLeft (21).withTrimmedRight (10);
        if (sub) { juce::Path a; const float x = (float) t.getRight() - 4.0f, y = (float) t.getCentreY(); a.startNewSubPath (x - 3.0f, y - 3.5f); a.lineTo (x, y); a.lineTo (x - 3.0f, y + 3.5f); g.strokePath (a, juce::PathStrokeType (1.2f)); t.removeFromRight (14); }
        if (keys.isNotEmpty()) { g.setColour (ink (2)); g.drawText (keys, t, juce::Justification::centredRight, true); g.setColour (c); }
        g.drawFittedText (say (text), t, juce::Justification::centredLeft, 1, .9f);
    }
    void getIdealPopupMenuItemSize (const juce::String& text, bool separator, int, int& w, int& h) override
    {
        if (separator) { w = 60; h = 9; return; }
        const auto f = getPopupMenuFont(); h = 25; w = (int) std::ceil (nsui::textW (f, say (text))) + 58;
    }
    void drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& r, const juce::String& t) override { Pg p; g.setFont (sans (12.0f)); g.setColour (ink (1)); g.drawFittedText (say (t), r.reduced (14, 0), juce::Justification::centredLeft, 1); }
    juce::Font getAlertWindowTitleFont() override { return display (18.0f); }
    juce::Font getAlertWindowMessageFont() override { return sans (13.5f); }
    juce::Font getAlertWindowFont() override { return sans (13.0f); }
    void drawTooltip (juce::Graphics& g, const juce::String& t, int w, int h) override
    {
        Pg p; g.fillAll (page()); g.setColour (veil (.24f)); g.drawRect (0, 0, w, h);           // (JUCE makes this one solid)
        g.setColour (ink (0)); g.setFont (sans (12.5f)); g.drawFittedText (t, juce::Rectangle<int> (w, h).reduced (10, 6), juce::Justification::centredLeft, 40, 1.0f);
    }
    juce::Rectangle<int> getTooltipBounds (const juce::String& t, juce::Point<int> at, juce::Rectangle<int> area) override
    {
        juce::AttributedString s; s.append (t, sans (12.5f)); juce::TextLayout l; l.createLayout (s, 380.0f);
        const int w = (int) l.getWidth() + 22, h = (int) l.getHeight() + 15;
        return juce::Rectangle<int> (at.x > area.getCentreX() ? at.x - (w + 12) : at.x + 24, at.y > area.getCentreY() ? at.y - (h + 6) : at.y + 6, w, h).constrainedWithin (area);
    }
private:
    struct Pg { Pg() : was (surface) { surface = On::Page; } ~Pg() { surface = was; } On was; };
};
}
House::House()
{
    static Hand hand; nsui::painter() = &hand;
    look = std::make_unique<GlassLook>(); juce::LookAndFeel::setDefaultLookAndFeel (look.get());
}
House::~House() { juce::LookAndFeel::setDefaultLookAndFeel (nullptr); nsui::painter() = nullptr; }
void House::read() { static_cast<GlassLook*> (look.get())->read(); }
void bare (juce::Button& b, bool left) { b.getProperties().set ("bare", true); if (left) b.getProperties().set ("left", true); }
// A window's own ground is glass too: the box behind it, far out of focus, under a deep tint of the display's colour. What
// the window covers does not show through, only the colour of it.
namespace
{
const juce::Image& haze (BoxCache& c)
{
    if (c.haze.isValid() && c.hazeSeen == changes) return c.haze;
    c.hazeSeen = changes; c.haze = {};
    if (! c.pic.isValid()) return c.haze;
    constexpr int W = 144, H = 90, rad = 3; std::vector<int> v ((size_t) (W * H * 3)), out (v.size());
    {
        const juce::Image::BitmapData in (c.pic, juce::Image::BitmapData::readOnly); const float sx = (float) c.pic.getWidth() / (float) W, sy = (float) c.pic.getHeight() / (float) H;
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x)
        {
            int sum[3] = { 0, 0, 0 };
            for (int q = 0; q < 16; ++q) { const auto p = in.getPixelColour (std::min (c.pic.getWidth() - 1, (int) (((float) x + (0.5f + (float) (q % 4)) / 4.0f) * sx)), std::min (c.pic.getHeight() - 1, (int) (((float) y + (0.5f + (float) (q / 4)) / 4.0f) * sy))); sum[0] += p.getRed(); sum[1] += p.getGreen(); sum[2] += p.getBlue(); }
            for (int k = 0; k < 3; ++k) v[(size_t) ((y * W + x) * 3 + k)] = sum[k] * 4;
        }
    }
    auto pass = [&] (int count, int length, int step, int next)
    {
        for (int i = 0; i < count; ++i) for (int k = 0; k < 3; ++k)
            for (int j = 0; j < length; ++j) { int s = 0; for (int q = -rad; q <= rad; ++q) s += v[(size_t) (i * next + k + juce::jlimit (0, length - 1, j + q) * step)]; out[(size_t) (i * next + k + j * step)] = s / (2 * rad + 1); }
        v.swap (out);
    };
    for (int n = 0; n < 3; ++n) { pass (H, W, 3, W * 3); pass (W, H, W * 3, 3); }
    // the page's tint over it, put in here once instead of over the whole window at every paint
    const float a = lightPage() ? .86f : .78f, tint[3] = { page().getFloatRed() * 255.0f, page().getFloatGreen() * 255.0f, page().getFloatBlue() * 255.0f };
    c.haze = juce::Image (juce::Image::RGB, W, H, false); juce::Image::BitmapData o (c.haze, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x)
    {
        const int* p = &v[(size_t) ((y * W + x) * 3)];
        auto mix = [&] (int k) { return (juce::uint8) juce::jlimit (0, 255, juce::roundToInt ((float) p[k] / 64.0f * (1.0f - a) + tint[k] * a)); };
        o.setPixelColour (x, y, juce::Colour (mix (0), mix (1), mix (2)));
    }
    return c.haze;
}
}
void sheet (juce::Graphics& g, const juce::Component& window, juce::Rectangle<float> r, float rad)
{
    const auto was = surface; surface = On::Page;
    // (a picture that moves in the window repaints the middle of it: the shadow round it and its edge have no part in that)
    const auto all = r.expanded (12.0f).getSmallestIntegerContainer(), mid = r.reduced (rad).getLargestIntegerWithin();
    bool rim = false; juce::RectangleList<int> edge (all); edge.subtract (mid); for (const auto& e : edge) rim = rim || g.clipRegionIntersects (e);
    if (rim) for (int i = 6; i > 0; --i) { g.setColour (juce::Colours::black.withAlpha (.028f)); g.fillRoundedRectangle (r.expanded ((float) i * 1.5f).translated (0.0f, 3.0f), rad + (float) i * 1.5f); }
    if (const auto& im = haze (cacheOf (lastBox)); im.isValid())
    {
        juce::Point<int> at; for (auto* p = &window; p != nullptr && (p->getWidth() != 1440 || p->getHeight() != 900); p = p->getParentComponent()) at += p->getPosition();
        g.setFillType (juce::FillType (im, juce::AffineTransform::scale (1440.0f / (float) im.getWidth(), 900.0f / (float) im.getHeight()).translated ((float) -at.x, (float) -at.y)));
    }
    else g.setColour (page().withAlpha (.965f));
    if (rim) g.fillRoundedRectangle (r, rad); else g.fillRect (g.getClipBounds());
    if (rim) { juce::ColourGradient e = juce::ColourGradient::vertical (veil (.34f), r.getY(), veil (.12f), r.getBottom()); g.setGradientFill (e); g.drawRoundedRectangle (r.reduced (.5f), rad, 1.0f); }
    surface = was;
}
} // namespace ui::glass

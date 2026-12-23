// NeoBeat — the kit engine: 16 pads, a pool of voices, chokes and the per-pad
// macro controls. No framework code: the plugin and the command-line renderer
// drive exactly the same engine.
//
// Pad macros (each makes a clearly audible change):
//   Tune    -24..+24 semitones (pitch of every layer, and the hollow tuning)
//   Decay   x0.25..x4 (every time constant of the sound)
//   Tone    dark..bright (mallet hardness / filter, plus a +-9 dB tilt)
//   Drive   soft saturation after the voice
//   Hollow  dry -> TurboSynth-style hollow chain (equal-power crossfade)
//   Evolve  how far the chain moves: stretch, wobble, inversion, modulation
//   Pan, Level, Choke group
//   Body    resonant body network + Wave-style tone under the hit (depth)
//   Fat     Wave-style drive into a sharp-knee clipper (fatness)
//   Space   a short room of early reflections (and a voice patch's own room, if it has one)
//
// Every effect a lane carries is one the user can see, with its switch and its amount (18 Dec 2026): Hollow,
// Body, Fat, Space, the lane's transient and its Place arrive here already resolved, 0 (or -1 for Place)
// when switched off, and nothing is added that no control shows. Then everything passes the sound chain
// (Source/dsp/MasterChain.h).
#pragma once

#include "Library.h"
#include "../dsp/Character.h"
#include "../neobeat/dsp/MaterialSpace.h"
#include "ModSystem.h"
#include "Stage.h"
#include "Rt.h"
#include "../neobeat/shared/Ceiling.h"
#include "../dsp/MasterChain.h"
#include "../dsp/SincReader.h"
#include <atomic>

namespace nb
{
struct PadSettings
{
    int sound = 0;
    float tune = 0.0f, decay = 1.0f, tone = 0.0f, drive = 0.0f, hollow = 0.0f, evolve = 0.5f, pan = 0.0f, levelDb = 0.0f;
    int choke = 0;
    float body = 0.0f, fat = 0.0f, space = 0.0f;      // the character stage: 0 off (the default), < 0 the sound's own amount
    bool character = true;                             // false: build-1 voicing (for A/B)
    bool useSample = false;
    std::shared_ptr<const SampleData> sample;
    float sampleRms = 0.05f;
    // MaterialLab space and gestures (the Matrixxxer effects and modulation-matrix destinations)
    int place = -1;                // -1: none (the default); 0..7: a MaterialLab place and its room (the old -2, the sound's own, plays dry)
    int variation = -1;            // learned bodies: -1 the sound's own, else a learner variation (0 = as learned)
    int gesture = 0;               // 0 none, 1..5 the MaterialLab strokes (gesturePreset)
    float gestureSeconds = 3.0f;   // how long one stroke takes
    int bounces = 0;               // > 1: one hit becomes a bouncing object (bounce physics)
    float bounceFlight = 0.35f;    // first flight (s)
    float restitution = 0.79f;     // each flight and impact speed times this (measured: 0.79; > 1 gains energy)
    float width = 1.0f;            // stereo: 0 mono, 1 as the sound is, 2 wide (the widening cancels in mono)
    float bands = 0.0f;            // BANDS send, 0..1: how much of this lane goes through the spectral delay
    bool patchRoom = false;        // a voice patch's own room (on with the lane's Space switch)
    float spaceOffset = 0.0f;      // a lever's (or route's) push on Space for this hit: up adds room even where Space is off
    bool transientOn = false;      // the lane's transient designer (Airwindows Point on the lane's own sum)
    float transient = 0.0f;        // -1 softens attacks, 0 leaves them, +1 lifts them
    bool fromHit = false;          // begin at the hit itself, without what the sound has before it (a snare's breath, a shutter's first click)
};

// What Body, Fat and Space do on a sample when its lane switches them on with no amount of its own (a built-in
// sound brings its own CharacterSpec from the library).
inline CharacterSpec sampleCharacter() noexcept
{
    CharacterSpec cs;
    cs.body = 0.35f; cs.fat = 0.35f; cs.space = 0.2f; cs.waveLayer = false; cs.bodyT60 = 0.25f;
    return cs;
}

// A lane's own effects laid over what its knobs set (the lane-effect rule, 18 Dec 2026): a switch that is
// off sends 0 (Place: -1), so the voice starts without that effect; an amount below 0 is the sound's own.
// The engine lays it over each voice as it starts (Engine::fire) and the render worker over each hit it
// prepares (RenderService::laneOf), so both sound the same. Applying it twice changes nothing.
inline void applyLaneTone (PadSettings& ps, const LaneTone& t) noexcept
{
    if (! t.hollowOn) ps.hollow = 0.0f;
    ps.body = t.bodyOn ? t.body : 0.0f;
    ps.fat = t.fatOn ? t.fat : 0.0f;
    ps.space = t.spaceOn ? t.space : 0.0f;
    ps.patchRoom = t.spaceOn;
    ps.place = t.place;
    ps.transientOn = t.transientOn;
    ps.transient = t.transient;
}

// A sound's stereo width. Narrowing scales the side; widening adds a decorrelated copy of the middle
// (above the bass) to the side only, so the mono sum is untouched.
struct Widener
{
    void start (float width, float sr) noexcept
    {
        w = std::max (0.0f, std::min (2.0f, width));
        on = std::fabs (w - 1.0f) > 1.0e-3f;
        if (w > 1.0f)
        {
            a.fill (0.0f); b.fill (0.0f); pos = 0; lp = 0.0f;
            lenA = std::max (8, std::min (1023, (int) (0.0031f * sr))); lenB = std::max (8, std::min (1023, (int) (0.0053f * sr)));
            lpCoef = 1.0f - std::exp (-6.2831853f * 250.0f / sr);
        }
    }
    void process (float& l, float& r) noexcept
    {
        if (! on) return;
        const float mid = 0.5f * (l + r);
        float side = 0.5f * (l - r);
        if (w <= 1.0f) side *= w;
        else
        {
            lp += lpCoef * (mid - lp);
            const float x = mid - lp;
            const float ya = a[(size_t) ((pos - lenA) & 1023)];
            const float oa = -0.6f * x + ya; a[(size_t) pos] = x + 0.6f * oa;
            const float yb = b[(size_t) ((pos - lenB) & 1023)];
            const float ob = -0.6f * oa + yb; b[(size_t) pos] = oa + 0.6f * ob;
            pos = (pos + 1) & 1023;
            side = side * w + (w - 1.0f) * 0.7f * ob;
        }
        l = mid + side; r = mid - side;
    }
    bool on = false;
    float w = 1.0f, lp = 0.0f, lpCoef = 0.03f;
    int pos = 0, lenA = 149, lenB = 254;
    std::array<float, 1024> a {}, b {};
};

// Where a voice is heard, and the stroke that moves it (set by the engine at the trigger).
struct VoicePlacement
{
    int place = -1;                // MaterialLab place, or -1 for none
    const Gesture* gesture = nullptr;
    float u0 = 0.0f, du = 0.0f;    // stroke position at the start, and per sample
};

class PadVoice
{
public:
    void prepare (float sampleRate, const std::shared_ptr<const RateTables>& tables, ForgePool& forges)
    {
        sr = sampleRate;
        dry.prepare (sr, tables, &forges);
        feed.prepare (sr, tables, &forges);
        chain.prepare (sr);
        body.prepare (sr);
        layer.prepare (sr);
        room.prepare (sr);
        placer.prepare (sr);
        active = false;
    }

    bool isActive() const noexcept { return active; }

    VoiceMod mod;                 // continuous modulation (set before start)
    const PadAlgo* algoSpec = nullptr; float algoOffset = 0.0f;

    void start (const Library& lib, int padIndex, const PadSettings& ps, float velocity, uint32_t seed, uint64_t startOrder,
                const VoicePlacement& vp = {}) noexcept
    {
        pad = padIndex; order = startOrder; chokeGroup = ps.choke;
        // the lane's Place, for every kind of sound. (Before 18 Dec only the built-in sounds set it, so a sample
        // kept the place of whatever the voice had played last: a room nobody chose, on a sample.)
        placeIndex = vp.place;
        const float v = clampf (velocity, 0.0f, 1.0f);
        const float h = clampf (ps.hollow, 0.0f, 1.0f);
        dryGain = std::cos (h * 0.5f * kPi);
        wetGain = std::sin (h * 0.5f * kPi);
        const float ts = clampf (ps.decay, 0.1f, 8.0f);
        const float tuneRatio = std::exp2 (ps.tune / 12.0f);
        dry.stop(); feed.stop();
        trim = 1.0f; hollowTrim = 1.0f;

        if (ps.useSample && ps.sample)
        {
            if (dryGain > 1.0e-3f) dry.startSample (ps.sample, v, ps.tune, ts);
            if (wetGain > 1.0e-3f)
            {
                feed.startSample (ps.sample, v, ps.tune, ts);
                HollowSpec hs;
                hs.f0 = 130.8f;
                hs.length = clampf ((float) ps.sample->left.size() / ps.sample->sampleRate / tuneRatio, 0.2f, 4.0f);
                hs.stretch = 0.35f; hs.resFb = 0.82f; hs.resMix = 0.6f;
                hs.inv = Breakpoints::make ({ { 0.0f, 0.0f }, { 0.4f, 0.3f }, { 1.0f, 0.15f } });
                hs.cut = Breakpoints::make ({ { 0.0f, 10000.0f }, { 1.0f, 3000.0f } });
                chain.start (hs, &feed, tuneRatio, ts, ps.evolve, ps.sampleRms * std::pow (v, 1.2f));
            }
        }
        CharacterSpec cs = sampleCharacter();
        float pitch = 130.8f, peakRef = ps.sampleRms * 4.0f; bool ownRoom = false;
        levelComp = 1.0f;
        if (! (ps.useSample && ps.sample))
        {
            if (ps.sound < 0 || ps.sound >= (int) lib.sounds.size() || ! lib.sounds[(size_t) ps.sound].here) { active = false; return; }
            const auto& sd = lib.sounds[(size_t) ps.sound];
            trim = ls::dbToGain (sd.trimDb);
            hollowTrim = ls::dbToGain (sd.hollowTrimDb);
            cs = sd.character;
            pitch = sd.pitchHz;
            peakRef = sd.peakRef;
            // Timbre velocity: every step sounds like the strong strikes the
            // sounds were designed around; the level keeps the step's dynamics.
            const float curve = sd.kind == HitSource::Kind::Recipe ? 1.3f
                              : (sd.patchIndex >= 0 ? lib.patches[(size_t) sd.patchIndex].velCurve : 1.0f);
            const bool material = sd.kind == HitSource::Kind::Body || sd.kind == HitSource::Kind::Stretch || sd.kind == HitSource::Kind::Forge;
            const float vt = ps.character && ! material ? 0.55f + 0.45f * v : v;
            levelComp = material ? 1.0f : std::pow (std::max (v, 0.02f) / std::max (vt, 0.02f), curve);
            // MaterialLab: the place decides how wide the two listening points are
            const PlaceSpec spc = placeIndex >= 0 ? placePreset (placeIndex) : placePreset (0);
            // Space is the room the sound was made in: half way as it was made, up to twice that. A sound made without one takes
            // the short room that the older sounds have
            ownRoom = sd.hasRoom;
            auto begin = [&] (HitSource& s)
            {
                if (sd.kind == HitSource::Kind::Forge)
                {
                    const auto& f = lib.forges[(size_t) sd.forge];
                    s.startForge (f, v, ps.tune, ts, seed, 2.0f * clampf ((ps.space >= 0.0f ? ps.space : cs.space) + ps.spaceOffset, 0.0f, 1.0f), ps.fromHit);
                    if (sd.strike >= 0)
                    {
                        const auto& old = lib.sounds[(size_t) sd.strike]; const float semis = ps.tune + f.ownSemis;
                        s.strikeWith (0.3f / std::max (0.02f, old.peakRef), [&]
                        {
                            if (old.kind == HitSource::Kind::Recipe) s.startRecipe (old.recipe, lib.tables, v, semis, ts, 0.0f, seed);
                            else if (old.kind == HitSource::Kind::Body) { BodyPlay bp = old.bodyPlay; bp.speed = v / 0.8f; bp.pitch = std::exp2 (semis / 12.0f); bp.decay = ts; bp.seed = seed; s.startBody (lib.tables, old.material, bp); }
                            else if (old.kind == HitSource::Kind::Patch) s.startPatch (lib.patches[(size_t) old.patchIndex], v, semis, ts, 0.0f, seed, true);
                        });
                    }
                }
                else if (sd.kind == HitSource::Kind::Recipe) s.startRecipe (sd.recipe, lib.tables, vt, ps.tune, ts, ps.tone, seed);
                else if (sd.kind == HitSource::Kind::Body)
                {
                    BodyPlay bp = sd.bodyPlay;
                    if (ps.variation >= 0) bp.variation = (Variation) std::min (ps.variation, (int) Variation::Count - 1);
                    bp.speed = std::max (v, 0.02f) / 0.8f;      // the strike law: faster impacts are louder and brighter
                    bp.pitch = tuneRatio;
                    bp.decay = ts;
                    bp.width = placeIndex >= 0 ? spc.width : 1.0f; bp.fd = spc.f_d; bp.q = spc.q;
                    bp.seed = seed;
                    s.startBody (lib.tables, sd.material, bp);
                }
                else if (sd.kind == HitSource::Kind::Stretch)
                {
                    StretchPlay sp = sd.stretchPlay;
                    sp.pitch = tuneRatio;
                    sp.speed = sd.stretchPlay.speed / ts;        // Decay: a slower (longer) or quicker pull
                    sp.level = std::max (v, 0.02f) / 0.8f;
                    sp.width = placeIndex >= 0 ? spc.width : 1.0f; sp.fd = spc.f_d; sp.q = spc.q;
                    sp.seed = seed;
                    s.startStretch (lib.tables, sd.material, sp);
                }
                else s.startPatch (lib.patches[(size_t) sd.patchIndex], vt, ps.tune, ts, ps.tone, seed, ps.patchRoom);
            };
            if (dryGain > 1.0e-3f) begin (dry);
            if (wetGain > 1.0e-3f)
            {
                begin (feed);
                const float velLevel = std::pow (std::max (vt, 0.02f) / 0.8f, curve);
                chain.start (sd.hollow, &feed, tuneRatio, ts, ps.evolve, sd.levelRms * velLevel);
            }
        }
        // ---- character: body network, Wave-style tone, Wave drive, room
        const float toneRatio = std::exp2 (1.2f * ps.tone);
        bodyAmt = ps.character ? clampf (ps.body >= 0.0f ? ps.body : cs.body, 0.0f, 1.0f) : 0.0f;
        fatAmt = ps.character ? clampf (ps.fat >= 0.0f ? ps.fat : cs.fat, 0.0f, 1.0f) : 0.0f;
        spaceAmt = ps.character ? clampf ((ps.space >= 0.0f ? ps.space : cs.space) + ps.spaceOffset, 0.0f, 1.0f) : 0.0f;
        if (placeIndex >= 0 || ownRoom) spaceAmt = 0.0f;     // the MaterialLab place replaces the short room, and a sound of the forge has its own
        if (placeIndex >= 0)
        {
            const PlaceSpec spc = placePreset (placeIndex);
            gesture = vp.gesture; gu = vp.u0; gdu = vp.du;
            // Doppler is measured from the nearest point of the stroke, so the delay never runs negative
            placer.begin (spc, gesture != nullptr ? std::min (gesture->distLo, gesture->distHi) : spc.distance);
            placeGain = gesture != nullptr ? 1.0f : placeMakeup (spc);
            if (gesture != nullptr) applyGesture();
            placeTail = (int64_t) ((spc.rt60 * 0.2f + 0.1f) * sr);   // the room itself rings on the shared bus
        }
        float bp = cs.bodyHz > 0.0f ? cs.bodyHz : pitch;
        while (bp > cs.bodyMaxHz) bp *= 0.5f;
        while (bp < 40.0f) bp *= 2.0f;
        bp *= tuneRatio;
        if (bodyAmt > 0.0f)
        {
            body.reset();
            body.configure (bp, cs.bodyT60 * ts, cs.bodyDampHz * toneRatio);
        }
        bodyGain = bodyAmt * 0.9f;
        waveOn = bodyAmt > 0.0f && cs.waveLayer;
        if (waveOn)
        {
            WaveVoiceSpec w;
            w.pos = cs.wavePos; w.scan = 0.12f;
            w.wenv.times = { cs.waveDecay * ts, 0, 0, 0, 0, 0, 0, 0 }; w.wenv.levels = { 0, 0, 0, 0, 0, 0, 0, 0 };
            w.wenv.keyoff = 0; w.wenv.loop = false;
            w.detuneCents = 9.0f; w.level1 = 0.55f; w.level2 = 0.45f;
            w.cutoff = cs.waveCutoff * toneRatio; w.res = 0.25f; w.fenvAmount = 2.5f; w.drive = 1.6f;
            w.fa = 0.001f; w.fd = cs.waveDecay * 0.5f * ts; w.fs = 0.1f; w.fr = 0.1f;
            w.aa = 0.001f; w.ad = cs.waveDecay * ts; w.as = 0.0f; w.ar = 0.05f;
            const float f = bp * std::exp2 (cs.waveSemis / 12.0f);
            layer.start (&lib.tables.hollow, w, f, f, 0.0f, cs.waveDecay * ts * 3.0f + 0.05f, cs.waveDecay * ts, seed * 5u + 1u);
            waveGain = bodyAmt * peakRef * 1.1f * std::pow (std::max (v, 0.02f) / 0.8f, 1.2f);
        }
        preGain = ls::dbToGain (14.0f * fatAmt) / std::max (peakRef, 1.0e-4f);
        postGain = std::max (peakRef, 1.0e-4f) / ls::dbToGain (7.0f * fatAmt);
        if (spaceAmt > 0.0f)
        {
            room.reset(); room.configure (0.7f, 5200.0f * toneRatio, 260.0f);
            roomHp1.setHighpass (240.0f, 0.7071f, sr); roomHp1.reset();
            roomHp2 = roomHp1;
        }
        widener.start (ps.width, sr);
        tailSamples = (int64_t) ((cs.bodyT60 * ts * 1.3f + (spaceAmt > 0.0f ? 0.12f : 0.0f) + (ps.width > 1.0f ? 0.03f : 0.0f) + 0.02f) * sr);
        sideHpCoef = 1.0f - std::exp (-kTwoPi * 220.0f / sr);
        sideHp1.setHighpass (260.0f, 0.7071f, sr); sideHp1.reset();
        sideHp2 = sideHp1;
        sampleCount = 0;
        clean0 = (int64_t) (0.002f * sr);
        cleanRamp = 1.0f / std::max (1.0f, 0.012f * sr);
        if (dryGain <= 1.0e-3f) dry.stop();
        // Tone tilt: +-9 dB around 900 Hz.
        tiltCoef = 1.0f - std::exp (-kTwoPi * 900.0f / sr);
        tiltLow = ls::dbToGain (-9.0f * ps.tone);
        tiltHigh = ls::dbToGain (9.0f * ps.tone);
        lowL = lowR = 0.0f;
        driveAmount = 1.0f + 15.0f * ps.drive * ps.drive;
        driveOn = ps.drive > 1.0e-3f;
        driveMakeup = 1.0f / std::pow (driveAmount, 0.6f);
        const float pan = clampf (ps.pan, -1.0f, 1.0f);
        panL = pan > 0.0f ? 1.0f - pan : 1.0f;
        panR = pan < 0.0f ? 1.0f + pan : 1.0f;
        level = ls::dbToGain (ps.levelDb) * levelComp;
        tailLeft = -1;
        chokeGain = 1.0f; choking = false;
        chokeStep = 1.0f / std::max (1.0f, 0.005f * sr);
        baseTone = ps.tone; baseDrive = ps.drive; basePan = pan;
        algoOn = false;
        if (algoSpec != nullptr && algoSpec->type > 0) { algo.start (*algoSpec, sr, pitch * tuneRatio, algoOffset); algoOn = algo.on(); }
        modTick = 0;
        // no glide left over from the voice's last sound, and full level unless this hit's modulation says
        // otherwise (before step 5 a voice kept the level its last modulated hit ended on)
        modLevel = 1.0f; rampLeft = 0;
        if (mod.active()) { mod.t = 0.0; mod.update (0, sr); applyMod (true); }
        active = true;
    }

    // The modulated tone, drive, pan and level. Every 32 samples the voice works out where they should be and
    // glides there over the next 32 (step 5); before, it jumped, which a fast LFO or a moving lever made audible as
    // a fine zipper. jump: the voice's first values, taken as they are.
    void applyMod (bool jump = false) noexcept
    {
        const float tone = clampf (baseTone + mod.tone, -1.0f, 1.0f);
        const float tL = ls::dbToGain (-9.0f * tone), tH = ls::dbToGain (9.0f * tone);
        const float dr = clampf (baseDrive + mod.drive, 0.0f, 1.0f);
        const float dA = 1.0f + 15.0f * dr * dr, dM = 1.0f / std::pow (dA, 0.6f);
        const float pan = clampf (basePan + mod.pan, -1.0f, 1.0f);
        const float pL = pan > 0.0f ? 1.0f - pan : 1.0f, pR = pan < 0.0f ? 1.0f + pan : 1.0f;
        driveWanted = dr > 1.0e-3f;
        if (jump)
        {
            tiltLow = tL; tiltHigh = tH; driveAmount = dA; driveMakeup = dM; panL = pL; panR = pR; modLevel = mod.levelMul;
            driveOn = driveWanted; rampLeft = 0;
            return;
        }
        constexpr float k = 1.0f / 32.0f;
        dTiltLow = (tL - tiltLow) * k; dTiltHigh = (tH - tiltHigh) * k;
        dDriveAmount = (dA - driveAmount) * k; dDriveMakeup = (dM - driveMakeup) * k;
        dPanL = (pL - panL) * k; dPanR = (pR - panR) * k; dModLevel = (mod.levelMul - modLevel) * k;
        driveOn = driveOn || driveWanted;          // a drive going away stays on until it has glided to nothing
        rampLeft = 32;
    }
    void stepMod() noexcept
    {
        tiltLow += dTiltLow; tiltHigh += dTiltHigh; driveAmount += dDriveAmount; driveMakeup += dDriveMakeup;
        panL += dPanL; panR += dPanR; modLevel += dModLevel;
        if (--rampLeft == 0 && ! driveWanted) driveOn = false;
    }

    void choke() noexcept { choking = true; }
    void kill() noexcept { if (active) end(); }
    void letGo() noexcept { active = false; dry.letGo(); feed.letGo(); }          // before the forge's voices are made anew

    void render (float& left, float& right) noexcept
    {
        left = right = 0.0f;
        if (! active) return;
        float l = 0.0f, r = 0.0f;
        bool any = false;
        if (dry.isActive())
        {
            float dl, dr;
            dry.renderFrame (dl, dr);
            l += dl * dryGain; r += dr * dryGain;
            any = true;
        }
        if (chain.isActive())
        {
            float wl, wr;
            chain.render (wl, wr);
            l += wl * wetGain * hollowTrim; r += wr * wetGain * hollowTrim;
            any = true;
        }
        // character
        if (bodyAmt > 0.0f)
        {
            float bl, br;
            body.process (0.5f * (l + r), bl, br);
            // keep the body's low end in the middle: only its upper part spreads
            const float mid = 0.5f * (bl + br), side = 0.5f * (bl - br);
            const float sideHigh = sideHp2.process (sideHp1.process (side));
            l += (mid + sideHigh) * bodyGain; r += (mid - sideHigh) * bodyGain;
        }
        if (waveOn)
        {
            const float w = layer.process() * waveGain;
            l += w; r += w;
        }
        if (fatAmt > 0.0f)
        {
            // the first milliseconds pass clean, so the strike keeps its snap;
            // the drive takes over as the body speaks
            const float k = sampleCount < clean0 ? 0.0f : std::min (1.0f, (float) (sampleCount - clean0) * cleanRamp);
            const float k2 = k * k * (3.0f - 2.0f * k);
            // drive the mid only: the side passes clean, so the low end stays mono
            const float mid = 0.5f * (l + r), side = 0.5f * (l - r);
            const float m2 = mid + k2 * (waveClip (mid * preGain) * postGain - mid);
            l = m2 + side; r = m2 - side;
        }
        ++sampleCount;
        if (spaceAmt > 0.0f)
        {
            float rl, rr;
            room.process (roomHp2.process (roomHp1.process (0.5f * (l + r))), rl, rr);
            l += rl * spaceAmt * 0.8f; r += rr * spaceAmt * 0.8f;
        }
        // let the body and room ring out after the sources end
        if (! any)
        {
            if (tailLeft < 0) tailLeft = tailSamples;
            any = tailLeft-- > 0;
        }
        l *= trim; r *= trim;
        if (rampLeft > 0) stepMod();
        lowL += tiltCoef * (l - lowL);
        lowR += tiltCoef * (r - lowR);
        l = lowL * tiltLow + (l - lowL) * tiltHigh;
        r = lowR * tiltLow + (r - lowR) * tiltHigh;
        if (driveOn)
        {
            constexpr float ref = 0.3f;
            l = ref * std::tanh (driveAmount * l / ref) * driveMakeup;
            r = ref * std::tanh (driveAmount * r / ref) * driveMakeup;
        }
        if (algoOn) algo.process (l, r);
        if (mod.active() && --modTick <= 0) { modTick = 32; mod.update (32, sr); applyMod(); }
        if (choking)
        {
            chokeGain -= chokeStep;
            if (chokeGain <= 0.0f) { chokeGain = 0.0f; any = false; }
        }
        const float g = level * chokeGain * modLevel;
        left = l * panL * g;
        right = r * panR * g;
        roomSend = 0.0f;
        if (placeIndex >= 0)
        {
            if (gesture != nullptr && ++gestureTick >= 32) { gestureTick = 0; gu += gdu * 32.0f; applyGesture(); }
            float ol, orr, snd;
            placer.process (left * placeGain, right * placeGain, ol, orr, snd);
            left = ol; right = orr; roomSend = snd;
            // the delay line (distance) must empty before the voice ends
            if (! any && placeTail-- > 0) any = true;
        }
        widener.process (left, right);      // last, so the mono sum is exactly what it was
        if (! any) end();
    }

    // the room bus this voice sends to (-1: none) and what it sends this sample
    int bus() const noexcept { return placeIndex; }
    float roomSend = 0.0f;

    int pad = -1, chokeGroup = 0;
    int fxRoute = -1;             // >= 0: this voice feeds a live effect instead of the mix
    int mixLayer = kLayerDrums;   // the layer of the preset it belongs to (Rt.h)
    uint64_t order = 0;

private:
    void end() noexcept { active = false; dry.stop(); feed.stop(); }     // gives back the forge's voice, if it had one
    Widener widener;
    void applyGesture() noexcept
    {
        const float u = std::min (gu, 1.0f);
        placer.setDistance (gesture->distance (u));
        placer.setWidth (gesture->width (u));
        placer.setSend (gesture->send (u));
        placer.setPan (gesture->pan (u));
    }
    ObjectPlacer placer;
    const Gesture* gesture = nullptr;
    float gu = 0.0f, gdu = 0.0f, placeGain = 1.0f;
    int gestureTick = 0, placeIndex = -1;
    int64_t placeTail = 0;

    AlgoState algo;
    bool algoOn = false;
    int modTick = 0;
    float baseTone = 0.0f, baseDrive = 0.0f, basePan = 0.0f, modLevel = 1.0f;
    // the glide to the modulation's latest values (applyMod)
    float dTiltLow = 0.0f, dTiltHigh = 0.0f, dDriveAmount = 0.0f, dDriveMakeup = 0.0f, dPanL = 0.0f, dPanR = 0.0f, dModLevel = 0.0f;
    int rampLeft = 0;
    bool driveWanted = false;
    HitSource dry, feed;
    HollowChain chain;
    float sr = 48000.0f, dryGain = 1.0f, wetGain = 0.0f, trim = 1.0f, hollowTrim = 1.0f;
    float tiltCoef = 0.1f, tiltLow = 1.0f, tiltHigh = 1.0f, lowL = 0.0f, lowR = 0.0f;
    float driveAmount = 1.0f, driveMakeup = 1.0f, panL = 1.0f, panR = 1.0f, level = 1.0f;
    float chokeGain = 1.0f, chokeStep = 0.01f;
    bool active = false, choking = false, driveOn = false;
    // character
    BodyNetwork body;
    WaveVoice layer;
    ls::EarlyReflections room;
    Biquad roomHp1, roomHp2, sideHp1, sideHp2;
    float bodyAmt = 0.0f, fatAmt = 0.0f, spaceAmt = 0.0f, bodyGain = 0.0f, waveGain = 0.0f, preGain = 1.0f, postGain = 1.0f, levelComp = 1.0f;
    bool waveOn = false;
    int64_t tailSamples = 0, tailLeft = -1, sampleCount = 0, clean0 = 96;
    float sideHpCoef = 0.03f, cleanRamp = 0.002f;
};

class Engine
{
public:
    static constexpr int kPads = 16;
    static constexpr int kVoices = 48;
    static constexpr int kVoicesPerPad = 4;
    static constexpr int kRoutes = 24, kMixBlock = 2048;

    // howMany: voices at once. The one that plays has 48; the one that prepares single hits needs no more than a lane may
    // use (a voice takes about 1.5 MB).
    explicit Engine (int howMany = kVoices) : voices ((size_t) howMany), libraryOwner (Library::shared()), library (*libraryOwner) {}
    static constexpr int kForges = 32;      // sounds of the forge at once (Hollow takes a second one for its hit)

    void prepare (float sampleRate)
    {
        SincReader::get();          // the resampler's tables, built here rather than at the first hit
        sr = sampleRate;
        mixL.assign ((size_t) kMixBlock, 0.0f); mixR.assign ((size_t) kMixBlock, 0.0f);
        laneMix.assign ((size_t) (2 * kPads * kMixBlock), 0.0f);
        laneUsed.fill (false);
        for (auto& p : lanePoint) { p.prepare (sr); p.reset (0x9E3779B9u, 0x7F4A7C15u); p.noise = false; p.ceiling = 2.0; }
        chain.prepare (sr);
        chain.reset();
        routeL.fill (nullptr); routeR.fill (nullptr);
        limiter.prepare (sr, 120.0f);
        const auto tables = RateTables::of (library.tables.rubbers, sr);
        for (auto& v : voices) v.letGo();
        forges.prepare (sr, std::min (kForges, 2 * (int) voices.size()));
        for (auto& v : voices) v.prepare (sr, tables, forges);
        // one shared room per MaterialLab place (spatial.room_ir), convolved on a bus
        for (int i = 0; i < kNumPlaces; ++i)
        {
            const PlaceSpec sp = placePreset (i);
            roomOn[(size_t) i] = sp.wet > 0.0f || sp.early > 0.0f;
            if (roomOn[(size_t) i]) rooms[(size_t) i].configure (sr, sp, i * 64);   // staggered block boundaries
            roomTail[(size_t) i] = (int64_t) ((sp.rt60 * 1.6f + 0.6f) * sr);
        }
        roomIn.assign ((size_t) ((kNumPlaces + 1) * kMixBlock), 0.0f);
        roomIdle.fill ((int64_t) 1 << 40);          // empty, so it costs nothing until a voice sends to it (it ran five seconds of silence through all seven at every start)
        roomUsed.fill (false);
        for (int i = 0; i <= kNumPlaces; ++i) gestures[(size_t) i] = gesturePreset (i);
        for (auto& g : gestureStart) g = -1;
        sampleClock = 0; pendingCount = 0; silentFor = 0;
    }

    // seconds from a pad's note-on to its snap (Stretch & Snap sounds): the sequencer starts those pads early
    float prerollSeconds (int pad) const noexcept
    {
        if (pad < 0 || pad >= kPads) return 0.0f;
        const auto& ps = pads[(size_t) pad];
        if (ps.useSample || ps.sound < 0 || ps.sound >= (int) library.sounds.size()) return 0.0f;
        const auto& sd = library.sounds[(size_t) ps.sound];
        return sd.kind == HitSource::Kind::Stretch ? sd.preroll * clampf (ps.decay, 0.1f, 8.0f) : sd.preroll;      // (what comes before a hit of the forge keeps its length)
    }
    // the same for the sounds the plug-in starts early on a step. The older Stretch & Snap sounds are not among them: they have
    // always begun on the step there, and the sets made with them count on it.
    float leadSeconds (int pad) const noexcept
    {
        const int k = pad >= 0 && pad < kPads && ! pads[(size_t) pad].useSample ? pads[(size_t) pad].sound : -1;
        return k >= 0 && k < (int) library.sounds.size() && library.sounds[(size_t) k].kind == HitSource::Kind::Forge ? library.sounds[(size_t) k].preroll : 0.0f;
    }

    const Library& lib() const noexcept { return library; }

    // extraSemis: the key-transpose mode shifts every pad together.
    void trigger (int pad, float velocity, float extraSemis = 0.0f) noexcept
    {
        if (pad < 0 || pad >= kPads || velocity <= 0.0f) return;
        nextSettings = nullptr; nextMod = nullptr; nextAlgo = nullptr;
        triggerImpl (pad, velocity, extraSemis);
    }

    // A hit with its own settings (modulated macros, another kit's pad), modulation lanes and algorithm.
    void triggerWith (int pad, const PadSettings& settings, float velocity, float extraSemis, const VoiceMod* vmod,
                      const PadAlgo* algo, float algoOffset) noexcept
    {
        if (pad < 0 || pad >= kPads || velocity <= 0.0f) return;
        nextSettings = &settings; nextMod = vmod; nextAlgo = algo; nextAlgoOffset = algoOffset;
        triggerImpl (pad, velocity, extraSemis);
        nextSettings = nullptr; nextMod = nullptr; nextAlgo = nullptr;
    }

    // The same, but the hit feeds a live effect: its sound goes to route buffer `route` (setRoute), not the mix.
    void triggerRouted (int route, int pad, const PadSettings& settings, float velocity, float extraSemis, const VoiceMod* vmod) noexcept
    {
        if (route < 0 || route >= kRoutes) return;
        nextRoute = route;
        triggerWith (pad, settings, velocity, extraSemis, vmod, nullptr, 0.0f);
        nextRoute = -1;
    }
    // where a route's sound is written during the next renderVoices (null: nowhere)
    void setRoute (int route, float* l, float* r) noexcept { if (route >= 0 && route < kRoutes) { routeL[(size_t) route] = l; routeR[(size_t) route] = r; } }
    bool routeBusy (int route) const noexcept
    {
        for (const auto& v : voices) if (v.isActive() && v.fxRoute == route) return true;
        for (int k = 0; k < pendingCount; ++k) if (pending[(size_t) k].route == route) return true;
        return false;
    }
    void killRoute (int route) noexcept
    {
        for (auto& v : voices) if (v.isActive() && v.fxRoute == route) v.kill();
        for (int k = 0; k < pendingCount; ) { if (pending[(size_t) k].route == route) pending[(size_t) k] = pending[(size_t) --pendingCount]; else ++k; }
    }

    // ---- offline: one hit of a pad, dry (no master, no kit bus), until it has died away
    void renderHit (const PadSettings& settings, float velocity, float maxSeconds, Rendered& out)
    {
        for (auto& v : voices) { v.kill(); v.fxRoute = -1; }
        for (int b = 0; b < kNumPlaces; ++b)
        {
            if (roomUsed[(size_t) b]) { rooms[(size_t) b].clear(); roomUsed[(size_t) b] = false; }
            roomIdle[(size_t) b] = (int64_t) 1 << 40;   // idle until a voice sends to it
        }
        pendingCount = 0; sampleClock = 0;
        for (auto& g : gestureStart) g = -1;
        const auto saved = pads[0];
        pads[0] = settings;
        nextSettings = nullptr; nextMod = nullptr; nextAlgo = nullptr;
        triggerImpl (0, velocity, 0.0f);
        const int maxN = (int) (std::max (0.05f, maxSeconds) * sr);
        out.sampleRate = sr; out.l.assign ((size_t) maxN, 0.0f); out.r.assign ((size_t) maxN, 0.0f);
        int quiet = 0, n = 0;
        constexpr int B = 256;
        while (n < maxN)
        {
            const int m = std::min (B, maxN - n);
            renderCore (out.l.data() + n, out.r.data() + n, m, nullptr, -1, nullptr, nullptr, false);
            float pk = 0.0f;
            for (int i = 0; i < m; ++i) pk = std::max (pk, std::max (std::fabs (out.l[(size_t) (n + i)]), std::fabs (out.r[(size_t) (n + i)])));
            n += m;
            const bool anyVoice = activeVoices() > 0 || pendingCount > 0;
            quiet = (! anyVoice && pk < 1.0e-4f) ? quiet + m : 0;
            if (quiet > (int) (0.05f * sr)) break;
        }
        pads[0] = saved;
        // trim the silent tail
        int end = n;
        while (end > 1 && std::fabs (out.l[(size_t) end - 1]) < 2.0e-5f && std::fabs (out.r[(size_t) end - 1]) < 2.0e-5f) --end;
        end = std::max (end, std::min (n, 64));
        out.l.resize ((size_t) end); out.r.resize ((size_t) end);
        out.l.shrink_to_fit(); out.r.shrink_to_fit();        // it was made for eight seconds (3 MB), and is kept
        for (auto& v : voices) v.kill();
    }

private:
    void triggerImpl (int pad, float velocity, float extraSemis) noexcept
    {
        const auto& p0 = nextSettings != nullptr ? *nextSettings : pads[(size_t) pad];
        if (p0.bounces > 1)
        {   // a bouncing object: each flight lasts e times the last, each impact is e times slower
            const Bounces b = bounceTimes (p0.bounceFlight, p0.restitution, std::min (p0.bounces, 32), 0.0f);
            for (size_t i = 1; i < b.times.size() && pendingCount < kPending; ++i)
                pending[(size_t) pendingCount++] = { sampleClock + (int64_t) (b.times[i] * sr), pad, velocity * std::min (b.speeds[i], 1.6f), extraSemis, nextRoute };
        }
        fire (pad, velocity, extraSemis, nextRoute);
    }

    void fire (int pad, float velocity, float extraSemis, int route = -1) noexcept
    {
        PadSettings ps = nextSettings != nullptr ? *nextSettings : pads[(size_t) pad];
        if (useLanes) applyLaneTone (ps, lanes[(size_t) pad]);
        ps.tune += extraSemis;
        // where it is heard and the stroke that moves it
        VoicePlacement vp;
        // a MaterialLab room comes only from the lane's Place: a sound no longer brings its own (the user, 18 Dec:
        // too much CPU for a room nobody chose), so the old "the sound's own place" (-2) plays dry
        vp.place = ps.place >= 0 && ps.place < kNumPlaces ? ps.place : -1;
        if (ps.gesture > 0 && ps.gesture <= kNumPlaces)
        {
            if (vp.place < 0) vp.place = 1;
            const int64_t len = (int64_t) (std::max (ps.gestureSeconds, 0.05f) * sr);
            auto& g0 = gestureStart[(size_t) pad];
            if (g0 < 0 || sampleClock - g0 >= len) g0 = sampleClock;           // a new stroke
            vp.gesture = &gestures[(size_t) ps.gesture];
            vp.u0 = (float) (sampleClock - g0) / (float) len;
            vp.du = 1.0f / (float) len;
            ps.tune += vp.gesture->pitch (std::min (vp.u0, 1.0f));               // pitch applies to each strike
        }
        // choke: a hit in a group fades every voice in that group (open/closed hats)
        if (ps.choke > 0 && route < 0)
            for (auto& v : voices)
                if (v.isActive() && v.chokeGroup == ps.choke && v.fxRoute < 0) v.choke();
        // per-pad polyphony
        int count = 0; PadVoice* oldestOfPad = nullptr;
        for (auto& v : voices)
            if (v.isActive() && v.pad == pad && v.fxRoute < 0)
            {
                ++count;
                if (oldestOfPad == nullptr || v.order < oldestOfPad->order) oldestOfPad = &v;
            }
        if (route < 0 && count >= kVoicesPerPad && oldestOfPad != nullptr) oldestOfPad->choke();
        PadVoice* target = nullptr;
        for (auto& v : voices) if (! v.isActive()) { target = &v; break; }
        if (target == nullptr)
        {
            for (auto& v : voices) if (target == nullptr || v.order < target->order) target = &v;
        }
        target->mod = nextMod != nullptr ? *nextMod : VoiceMod();
        target->algoSpec = nextAlgo; target->algoOffset = nextAlgoOffset;
        target->fxRoute = route;
        target->mixLayer = nextLayer;
        target->start (library, pad, ps, velocity, seedCounter = ls::hash32 (seedCounter + 0x9e3779b9u), ++orderCounter, vp);
        hitCounter[(size_t) pad].fetch_add (1, std::memory_order_relaxed);
    }

public:

    // A Drums layer after the first (step 4): its voices and lane buses into left/right, at its layer's gain,
    // ahead of the first layer's sound chain. n <= kMixBlock.
    void renderAdd (float* left, float* right, int n, const LayerGains& g, int layer) noexcept
    {
        renderVoices (n, nullptr, -1);
        mixLanes (n, &g, layer);
        const bool unity = g.unity (layer);
        for (int i = 0; i < n; ++i)
        {
            const float k = unity ? 1.0f : g.at (layer, i);
            left[i] += mixL[(size_t) i] * k; right[i] += mixR[(size_t) i] * k;
        }
    }

    // Adds into left/right. tap (optional) receives the mono sum of `tapPad`. addL/addR (optional): other
    // sources (players, marks, grid) mixed in before the master and the kit bus.
    void render (float* left, float* right, int numSamples, float* tap = nullptr, int tapPad = -1,
                 const float* addL = nullptr, const float* addR = nullptr) noexcept
    {
        renderCore (left, right, numSamples, tap, tapPad, addL, addR, true);
    }

    void renderCore (float* left, float* right, int numSamples, float* tap, int tapPad,
                     const float* addL, const float* addR, bool withMaster) noexcept
    {
        for (int done = 0; done < numSamples; )
        {
            const int n = std::min (kMixBlock, numSamples - done);
            renderVoices (n, tap != nullptr ? tap + done : nullptr, tapPad, withMaster);
            if (withMaster) finishMix (left + done, right + done, n, addL != nullptr ? addL + done : nullptr, addR != nullptr ? addR + done : nullptr);
            else
            {
                mixLanes (n);
                for (int i = 0; i < n; ++i) { left[done + i] += mixL[(size_t) i]; right[done + i] += mixR[(size_t) i]; }
            }
            done += n;
        }
    }

    // The two halves of a block (n <= kMixBlock), so live effects can sit between them: the voices and
    // rooms into the engine's own mix (routed voices into their route buffers) ...
    void renderVoices (int numSamples, float* tap, int tapPad, bool tapAdds = true) noexcept
    {
        routeLanes();
        std::array<float*, kNumPlaces> send {};              // what the voices send to each room, from the first one on that does
        // the voices that sound: gathered once, and again when a bounce starts another (asking all 48 at every sample cost
        // as much as playing one)
        std::array<PadVoice*, kVoices> sounding; int howMany = 0;
        auto gather = [&] { howMany = 0; for (auto& v : voices) if (v.isActive()) sounding[(size_t) howMany++] = &v; };
        gather();
        if (howMany == 0 && pendingCount == 0)
        {
            std::fill (mixL.begin(), mixL.begin() + numSamples, 0.0f); std::fill (mixR.begin(), mixR.begin() + numSamples, 0.0f);
            if (tap != nullptr && ! tapAdds) std::fill (tap, tap + numSamples, 0.0f);
            sampleClock += numSamples;
        }
        else for (int i = 0; i < numSamples; ++i)
        {
            // scheduled bounces
            for (int k = 0; k < pendingCount; )
            {
                if (pending[(size_t) k].at <= sampleClock)
                {
                    const auto e = pending[(size_t) k];
                    pending[(size_t) k] = pending[(size_t) --pendingCount];
                    fire (e.pad, e.velocity, e.semis, e.route);
                    gather();
                    continue;
                }
                ++k;
            }
            float L = 0.0f, R = 0.0f, T = 0.0f;
            for (int q = 0; q < howMany; ++q)
            {
                auto& v = *sounding[(size_t) q];
                if (! v.isActive()) continue;
                float l, r;
                v.render (l, r);
                float lg = 1.0f;
                if (! layerGains.unity (v.mixLayer)) { lg = layerGains.at (v.mixLayer, i); l *= lg; r *= lg; }
                if (v.fxRoute >= 0)
                {
                    if (float* rl = routeL[(size_t) v.fxRoute]) { rl[i] += l; routeR[(size_t) v.fxRoute][i] += r; }
                    continue;
                }
                if (band.to (v.pad))       // through its effects first, if it has any: then the unit sends
                {
                    const float s = band.send[v.pad], d = band.duck[v.pad];
                    band.L[i] += l * s; band.R[i] += r * s;
                    if (v.pad == tapPad) T += 0.5f * (l + r) * (1.0f - d);   // the tap hears the whole lane
                    l *= d; r *= d;
                }
                float* yl = nullptr; float* yr = nullptr;
                const bool ownLane = v.mixLayer == kLayerDrums && laneL[(size_t) v.pad] != nullptr;       // before the tab's bus (Rt.h, LaneOut)
                if (! ownLane && stage.pickLayer (v.mixLayer, yl, yr)) { yl[i] += l; yr[i] += r; }     // a layer on the stage as one node, or a tab with effects
                else if (float* bl = laneL[(size_t) v.pad])      // the lane's own bus: transient designer, Stereoroom
                {
                    bl[i] += l; laneR[(size_t) v.pad][i] += r;
                    laneUsed[(size_t) v.pad] = true;
                }
                else { L += l; R += r; }
                if (const int b = v.bus(); b >= 0)
                {
                    float*& to = send[(size_t) b];
                    if (to == nullptr) { to = roomIn.data() + (size_t) b * kMixBlock; std::fill (to, to + numSamples, 0.0f); }
                    to[i] += v.roomSend * lg;
                }
                if (v.pad == tapPad) T += 0.5f * (l + r);
            }
            ++sampleClock;
            mixL[(size_t) i] = L; mixR[(size_t) i] = R;
            if (tap != nullptr) { if (tapAdds) tap[i] += T; else tap[i] = T; }
        }
        // the MaterialLab rooms
        for (size_t b = 0; b < (size_t) kNumPlaces; ++b)
        {
            if (! roomOn[b]) continue;
            if (send[b] != nullptr) { roomIdle[b] = 0; roomUsed[b] = true; }
            else if (roomIdle[b] > roomTail[b]) continue;                      // nothing in it any more
            else { roomIdle[b] += numSamples; send[b] = roomIn.data() + (size_t) kNumPlaces * kMixBlock; }      // silence
            float* yl = mixL.data(); float* yr = mixR.data();
            stage.pickLayer (kLayerDrums, yl, yr);                             // part of what the Drums tab plays, so its effects hear them too
            rooms[b].process (send[b], yl, yr, numSamples);
        }
    }

    // Where each lane's sound goes this segment (see LaneOut): the players and effect units take this before
    // they add their sound, the voices use the same table.
    LaneOut laneOut() noexcept
    {
        routeLanes();
        return { laneL.data(), laneR.data(), laneUsed.data(), kPads, stage.layerL, stage.layerR, stage.layerUsed };
    }

    // The lanes with a bus: each through its transient designer when that is on, then onto the Stereoroom's
    // stage when the lane is placed there, else into the mix. A lane bus that nothing reached this segment is
    // skipped, so a quiet lane costs nothing. g/layer: a Drums layer after the first, whose gain is applied
    // after its mix (renderAdd), so a placed lane takes it here.
    void mixLanes (int numSamples, const LayerGains* g = nullptr, int layer = -1) noexcept
    {
        for (int p = 0; p < kPads; ++p)
        {
            if (! laneUsed[(size_t) p]) continue;
            float* l = laneMix.data() + (size_t) (2 * p) * kMixBlock;
            float* r = laneMix.data() + (size_t) (2 * p + 1) * kMixBlock;
            if (lanes[(size_t) p].transientOn)
            {
                auto& pt = lanePoint[(size_t) p];
                pt.B = pointAmount (lanes[(size_t) p].transient);
                float* io[2] = { l, r };
                pt.processReplacing (io, io, numSamples);
            }
            if (StageStrip* s = stage.on() ? stage.strip (p) : nullptr)
            {
                if (g != nullptr && ! g->unity (layer))
                    for (int i = 0; i < numSamples; ++i) { const float k = g->at (layer, i); l[i] *= k; r[i] *= k; }
                s->process (l, r, stage.L, stage.R, stage.sendL, stage.sendR, numSamples);
            }
            else
            {
                float* yl = mixL.data(); float* yr = mixR.data();
                stage.pickLayer (kLayerDrums, yl, yr);                   // the Drums tab's bus, when it has effects
                for (int i = 0; i < numSamples; ++i) { yl[i] += l[i]; yr[i] += r[i]; }
            }
            std::fill (l, l + numSamples, 0.0f);
            std::fill (r, r + numSamples, 0.0f);
            laneUsed[(size_t) p] = false;
        }
    }
    // Everything the voices have put in the mix so far, handed over: the whole mix's own effects come before the
    // sound chain (TabFx.h), so what is here has to join the rest first.
    void takeMix (float* left, float* right, int numSamples) noexcept
    {
        mixLanes (numSamples);
        for (int i = 0; i < numSamples; ++i) { left[i] += mixL[(size_t) i]; right[i] += mixR[(size_t) i]; }
        std::fill (mixL.begin(), mixL.begin() + numSamples, 0.0f); std::fill (mixR.begin(), mixR.begin() + numSamples, 0.0f);
    }
    // ... then everything else (players, marks, live effects: addL/addR) into the sound chain: Colour, the
    // compressor, the transient designer, the disperser and the EQ at the reference level, then the master
    // volume, IDM Jack's limiter while it works, the peak control and the dither (Source/dsp/MasterChain.h).
    // n <= kMixBlock; the voices' own mix is worked on in place.
    void finishMix (float* left, float* right, int numSamples, const float* addL, const float* addR) noexcept
    {
        mixLanes (numSamples);
        float* L = mixL.data();
        float* R = mixR.data();
        const float ref = chainOn ? MasterChain::kReference : 1.0f;
        float most = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            float l = L[i], r = R[i];
            if (addL != nullptr) { l += addL[i]; r += addR[i]; }
            L[i] = l * ref; R[i] = r * ref;
            most = std::max (most, std::max (std::fabs (l), std::fabs (r)));
        }
        if (! chainOn)          // the bare path some tools measure with: the master and the old safety knee only
        {
            for (int i = 0; i < numSamples; ++i) { left[i] += safety (L[i] * master); right[i] += safety (R[i] * master); }
            return;
        }
        // After three seconds of silence nothing comes out of the chain any more but its dither, and everything in it has
        // come to rest: it stands still until there is sound again, so a NeoBeat that waits its turn costs next to nothing.
        if (most > 0.0f) silentFor = 0;
        else if (silentFor > (int64_t) (3.0f * sr)) return;
        else silentFor += numSamples;
        chain.processTone (L, R, numSamples);
        for (int i = 0; i < numSamples; ++i)
        {
            float l = L[i] * master, r = R[i] * master;
            // IDM Jack can push the kit well over: seizures stack. While it is working, a limiter takes the
            // level down ahead of the peak control, so a seizure keeps its shape. Off, this does nothing.
            if (limiting) { const float g = limiter.gain (std::max (std::fabs (l), std::fabs (r))); l *= g; r *= g; }
            L[i] = l; R[i] = r;
        }
        chain.processOutput (L, R, numSamples);
        for (int i = 0; i < numSamples; ++i) { left[i] += L[i]; right[i] += R[i]; }
    }

    void allNotesOff() noexcept { pendingCount = 0; for (auto& v : voices) if (v.isActive()) v.choke(); }
    void chokeGroup (int g) noexcept { if (g > 0) for (auto& v : voices) if (v.isActive() && v.chokeGroup == g) v.choke(); }
    float sampleRate() const noexcept { return sr; }

    int activeVoices() const noexcept { int c = 0; for (auto& v : voices) c += v.isActive() ? 1 : 0; return c; }

    // Soft safety knee above -1 dBFS: normal levels pass untouched.
    //
    // The curve lives in shared/Ceiling.h as nsr::safetyKnee, so every program in the family bends
    // the same way rather than each carrying its own copy. The arithmetic is unchanged, so a mix
    // that passed through the version that used to be written out here passes identically.
    //
    // Note that Metal.h has a function of the same name doing a different job - it bends toward
    // 1.8, not 1.0 - and is deliberately left alone.
    static float safety (float x) noexcept { return nsr::safetyKnee (x); }

    std::array<PadSettings, kPads> pads {};
    std::array<std::atomic<uint32_t>, kPads> hitCounter {};
    std::array<Gesture, kNumPlaces + 1> gestures {};   // the strokes the pads can follow (editable: the Matrixxxer draws them)
    // The master volume with its modulation, applied after the chain's EQ. The mix meets the chain at a fixed
    // reference (MasterChain::kReference, -9 dB). With chainOn false (tools measuring bare sounds) the chain
    // is skipped and `master` alone sets the level, as it did before the chain.
    float master = 1.0f;
    bool chainOn = true;
    // Each layer's level, mute and solo (Rt.h, LayerGains): the workstation sets the targets each block and
    // begins each segment, which ramps the gains from where the last one ended. A voice takes nextLayer as it
    // starts (Drums unless the caller says otherwise, as a Kit zone of the key map does).
    std::array<float, kNumLayers> layerTarget = LayerGains::ones();
    LayerGains layerGains;
    StageBus stage;          // the Stereoroom this segment (Workstation::renderSegment): off unless something is placed
    int nextLayer = kLayerDrums;
    void beginLayers (int n) noexcept
    {
        if (! layersPrimed)
        {   // the first targets a project brings start where they are set: no glide from full level at a load
            layerGains.from = layerTarget; layerGains.step.fill (0.0f);
            lastSegment = std::max (1, n); layersPrimed = true;
            return;
        }
        for (int k = 0; k < kNumLayers; ++k)
        {
            const float now = layerGains.from[(size_t) k] + layerGains.step[(size_t) k] * (float) lastSegment;
            layerGains.from[(size_t) k] = now;
            layerGains.step[(size_t) k] = (layerTarget[(size_t) k] - now) / (float) std::max (1, n);
            if (std::abs (layerGains.step[(size_t) k]) < 1.0e-9f) { layerGains.from[(size_t) k] = layerTarget[(size_t) k]; layerGains.step[(size_t) k] = 0.0f; }
        }
        lastSegment = std::max (1, n);
    }
    int lastSegment = 1;
    bool layersPrimed = false;
    int latency() const noexcept { return chainOn ? chain.latency() : 0; }   // samples the chain delays the sound by
    // Each lane's own effects, laid over the stored kit as a voice starts (set every block by the workstation).
    // Off (useLanes false), the settings a voice is given are taken as complete: the offline renders, which
    // are handed settings the processor has already laid the lanes over, and the tools.
    std::array<LaneTone, kPads> lanes {};
    bool useLanes = false;
    MasterChain chain;             // its settings come from the project (the live state), set by the workstation
    bool limiting = false;         // set by the workstation while IDM Jack is working
    BandSend band;                 // set by the workstation, per segment
    nsr::PeakLimiter limiter;
    float glue = 0.4f;     // the old kit-bus glue's amount: kept for old projects, no longer heard (the chain replaced it)

private:
    struct Pending { int64_t at = 0; int pad = 0; float velocity = 0, semis = 0; int route = -1; };
    std::vector<float> mixL, mixR;
    std::array<float*, kRoutes> routeL {}, routeR {};
    int nextRoute = -1;
    static constexpr int kPending = 128;
    std::array<Pending, kPending> pending {};
    int pendingCount = 0;
    int64_t sampleClock = 0;
    std::array<int64_t, kPads> gestureStart {};
    std::array<RoomBus, kNumPlaces> rooms;
    std::array<bool, kNumPlaces> roomOn {};
    std::array<bool, kNumPlaces> roomUsed {};
    const PadSettings* nextSettings = nullptr;
    const VoiceMod* nextMod = nullptr;
    const PadAlgo* nextAlgo = nullptr;
    float nextAlgoOffset = 0.0f;
    std::array<int64_t, kNumPlaces> roomIdle {}, roomTail {};      // how long nothing has come in, and how long the room answers
    std::vector<float> roomIn;                                     // what goes into each, and a row of silence
    std::shared_ptr<const Library> libraryOwner;
    const Library& library;
    ForgePool forges;                 // the forge's voices, shared by all pads
    std::vector<PadVoice> voices;
    int64_t silentFor = 0;                                         // how long nothing has gone into the sound chain
    std::vector<float> laneMix;                          // [2 * pad + channel][kMixBlock]: lanes with a transient on
    std::array<float*, kPads> laneL {}, laneR {};         // each lane's bus in laneMix, or null (routeLanes)
    std::array<bool, kPads> laneUsed {};
    std::array<aw::Point, kPads> lanePoint;               // each lane's transient designer
    float sr = 48000.0f;
    uint32_t seedCounter = 12345u;
    uint64_t orderCounter = 0;

    void routeLanes() noexcept
    {
        for (int p = 0; p < kPads; ++p)
        {
            const bool on = useLanes && (lanes[(size_t) p].transientOn || (stage.on() && stage.strip (p) != nullptr)) && ! laneMix.empty();
            laneL[(size_t) p] = on ? laneMix.data() + (size_t) (2 * p) * kMixBlock : nullptr;
            laneR[(size_t) p] = on ? laneMix.data() + (size_t) (2 * p + 1) * kMixBlock : nullptr;
        }
    }
};
} // namespace nb

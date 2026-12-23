// forge <outdir> <spec files...>: each spec names an old sound and says how it is made anew; writes <outdir>/<name>.f32 (stereo, 48 kHz)
#include "Source/engine/Library.h"
#include "ForgeVoice.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
using namespace nb;
int main (int argc, char** argv)
{
    auto lib = Library::shared(); const float sr = 48000.0f; auto rates = RateTables::of (lib->tables.rubbers, sr);
    const float vel = std::getenv ("VEL") ? (float) atof (std::getenv ("VEL")) : 0.9f, semis = std::getenv ("SEMI") ? (float) atof (std::getenv ("SEMI")) : 0.0f, dec = std::getenv ("DEC") ? (float) atof (std::getenv ("DEC")) : 1.0f;
    for (int a = 2; a < argc; ++a)
    {
        std::ifstream in (argv[a]); std::string line, from, name = argv[a]; name = name.substr (name.find_last_of ('/') + 1); name = name.substr (0, name.find_last_of ('.'));
        ForgeSpec sp; std::string only;
        while (std::getline (in, line))
        {
            const auto h = line.find ('#'); if (h != std::string::npos) line.resize (h);
            std::istringstream ss (line); std::string tok;
            while (ss >> tok)
            {
                const auto e = tok.find ('='); if (e == std::string::npos) { std::fprintf (stderr, "%s: '%s'?\n", argv[a], tok.c_str()); return 1; }
                const std::string k = tok.substr (0, e), v = tok.substr (e + 1); if (k == "from") { from = v; continue; }
                bool ok = false;
               #define X(n) if (k == #n) { sp.n = (float) atof (v.c_str()); ok = true; }
                NB_FORGE_KEYS (X)
               #undef X
                if (! ok) { std::fprintf (stderr, "%s: no such key '%s'\n", argv[a], k.c_str()); return 1; }
            }
        }
        if (const char* o = std::getenv ("ONLY")) { only = o; if (only.find ('o') == std::string::npos) sp.own = 0; if (only.find ('b') == std::string::npos) sp.body = 0; if (only.find ('s') == std::string::npos) sp.s1 = sp.s2 = 0; if (only.find ('x') == std::string::npos) sp.box = 0; if (only.find ('w') == std::string::npos) sp.wires = 0; if (only.find ('m') == std::string::npos) sp.metal = 0; }
        const int si = lib->find (from == "none" ? std::string ("round5/R5_08_rubber_snare") : from); if (from == "none") sp.own = sp.strike = 0.0f; if (si < 0) { std::fprintf (stderr, "%s: no old sound '%s'\n", argv[a], from.c_str()); return 1; }
        const auto& sd = lib->sounds[(size_t) si];
        HitSource src; src.prepare (sr, rates); const uint32_t seed = 12345; const float tune = sp.ownSemis + semis;
        if (sd.kind == HitSource::Kind::Recipe) src.startRecipe (sd.recipe, lib->tables, vel, tune, dec, 0.0f, seed);
        else if (sd.kind == HitSource::Kind::Body) { BodyPlay bp = sd.bodyPlay; bp.speed = vel / 0.8f; bp.pitch = std::exp2 (tune / 12.0f); bp.decay = dec; bp.seed = seed; src.startBody (lib->tables, sd.material, bp); }
        else if (sd.kind == HitSource::Kind::Stretch) { StretchPlay p = sd.stretchPlay; p.pitch = std::exp2 (tune / 12.0f); p.level = vel / 0.8f; p.seed = seed; src.startStretch (lib->tables, sd.material, p); }
        else src.startPatch (lib->patches[(size_t) sd.patchIndex], vel, tune, dec, 0.0f, seed, true);
        ForgeVoice f; f.prepare (sr); f.start (sp, vel, semis, dec, seed); const float g = 0.3f / std::max (0.02f, sd.peakRef);
        std::vector<float> out; int64_t quiet = 0;
        while (f.isActive() && out.size() < (size_t) (2 * 6 * sr))
        {
            float l = 0, r = 0, L, R; if (f.atHit() && src.isActive()) src.renderFrame (l, r); f.process (l * g, r * g, L, R); out.push_back (L); out.push_back (R);
            quiet = std::fabs (L) + std::fabs (R) < 1.0e-5f ? quiet + 1 : 0; if (quiet > sr / 5) break;
        }
        FILE* o = std::fopen ((std::string (argv[1]) + "/" + name + ".f32").c_str(), "wb"); std::fwrite (out.data(), 4, out.size(), o); std::fclose (o);
    }
    return 0;
}

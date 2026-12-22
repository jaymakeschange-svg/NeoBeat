// Renders the NeoBeat editor to PNGs, one per room and window, while a preset plays (Linux UI
// check under Xvfb). Usage: NeoBeatSnapshot outdir
#include <juce_audio_utils/juce_audio_utils.h>
#include "../Source/plugin/PluginProcessor.h"
#include "../Source/plugin/PluginEditor.h"

static void pump (NeoBeatProcessor& proc, int ms)
{
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
    while (juce::Time::getMillisecondCounter() < end)
    {
        for (int b = 0; b < 3; ++b) { proc.processBlock (buf, midi); midi.clear(); }
        juce::MessageManager::getInstance()->runDispatchLoopUntil (30);
    }
}

int main (int argc, char** argv)
{
    NeoBeatProcessor::startEmpty = false;     // the tools build their own states from the old defaults
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "shots"));
    outDir.createDirectory();
    auto proc = std::make_unique<NeoBeatProcessor>();
    proc->setPlayConfigDetails (0, 2, 48000.0, 512);
    proc->prepareToPlay (48000.0, 512);
    proc->loadPreset (0);
    if (auto* run = proc->apvts.getParameter ("run")) run->setValueNotifyingHost (1.0f);

    // some content in every room
    auto& P = proc->project;
    nb::Pattern pat; proc->snapshotPattern (pat);
    P.matrix.oneShot = nb::makeOneShot (32, pat); P.matrix.oneShotIndex = 32;
    P.matrix.seq = nb::makeSeq (1); P.matrix.seqIndex = 1;
    P.matrix.sample = nb::makeSample (31); P.matrix.sampleIndex = 31;
    P.fs[0].on = true; P.fs[0].src = { nb::SourceKind::Pad, 2 }; P.fs[0].p.lines = { nb::StretchLine { true, 200, 800, 0.3f, 0.0f, 0.0f, 0, 1, 0 }, nb::StretchLine { true, 3000, 9000, 0.3f, 0.12f, 0.05f, 0.2f, 1, 0 } };
    P.bd[0].on = true; P.bd[0].src = { nb::SourceKind::Pad, 0 };
    P.keymap = nb::makeKeyMap (1);
    P.padFx[2].inserts[0] = nb::CellFx::library (nb::MatrixFx::CombFilterbank);
    P.mod.routes.push_back ({ nb::ModSrc::Lfo1, "pad/2/tone", 0.4f });
    P.mod.routes.push_back ({ nb::ModSrc::Velocity, "pad/2/level", -0.2f });
    P.mod.routes.push_back ({ nb::ModSrc::Lfo2, "fs/0/stretch", 0.3f });
    auto& g = P.grid.patterns[0];
    for (int col = 0; col < 32; col += 2) g.cells[(size_t) (4 * 64 + col)] = nb::GridPattern::pack (150 + col * 3, 60 + col * 4, 128, nb::GridPattern::kOn);
    for (int col : { 0, 6, 10, 16, 22, 26 }) g.cells[(size_t) col] = nb::GridPattern::pack (230, 128, 128, nb::GridPattern::kOn);
    for (int col : { 4, 12, 20, 28 }) g.cells[(size_t) (2 * 64 + col)] = nb::GridPattern::pack (220, 128, 90, nb::GridPattern::kOn | nb::GridPattern::kBd);
    g.length = 32;
    // scene B: eight bars; a chain; a Layermax row that follows the kick
    {
        auto b = std::make_unique<nb::Pattern> (nb::patternPreset (7).pattern);
        const int base = b->length;
        b->length = 128;
        for (int t = 0; t < 16; ++t) for (int st = base; st < 128; ++st) b->steps[(size_t) t][(size_t) st] = b->steps[(size_t) t][(size_t) (st % base)];
        proc->pattern.loadScene (1, *b);
        P.song.chainOn = false; P.song.numLinks = 3; P.song.chain[0] = { 0, 2 }; P.song.chain[1] = { 1, 1 }; P.song.chain[2] = { 0, 1 };
        P.grid.follow[4].on = true; P.grid.follow[4].lane = 0;
        nb::OneShotCell c; c.scene = 1; c.pad = 2; c.step = 20; c.fx = nb::CellFx::library (nb::MatrixFx::Shimmer); P.matrix.oneShot.cells.push_back (c);
    }
    proc->projectChanged();

    proc->showStart.store (false);           // the shots start in the rooms; the start screen has its own shot
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditor());
    ed->setSize (1440, 900);
    auto* shell = dynamic_cast<ui::Shell*> (ed->getChildComponent (0));
    if (shell == nullptr) { std::printf ("no shell\n"); return 1; }
    auto& ctx = shell->ctx;
    pump (*proc, 6000);   // let the renders land

    // the browsers in the editor: the shown one, or the small pattern window (hidden until opened)
    std::function<juce::Component* (juce::Component*, bool, bool)> walkB = [&] (juce::Component* c, bool showing, bool small) -> juce::Component*
    {
        for (auto* ch : c->getChildren())
        {
            if (ui::test::rows (ch) >= 0)
            {
                const bool isSmall = ch->getWidth() <= 520;
                bool shown = true;        // isShowing() needs a window on the desktop, which the snapshots never open
                for (auto* q = ch; q != nullptr && q != ed.get(); q = q->getParentComponent()) shown = shown && q->isVisible();
                if ((! showing || shown) && (! small || isSmall) && (small || ! isSmall || showing)) return ch;
            }
            if (auto* f = walkB (ch, showing, small)) return f;
        }
        return nullptr;
    };
    auto findBrowser = [&] (bool showing, bool small) { return walkB (ed.get(), showing, small); };
    const auto presetDir = outDir.getChildFile ("presets");
    juce::String oldPresetFolder;
    struct Shot { const char* name; std::function<void()> set; };
    std::vector<Shot> shots {
        { "00_start_screen", [&] { ctx.home = true; ctx.refreshNow(); } },
        { "01_kit", [&] { ctx.home = false; ctx.room = 0; ctx.layer = 0; ctx.select ({ ui::Sel::Pad, 2 }, 0); } },
        { "02_kit_fx", [&] { ctx.room = 0; ctx.select ({ ui::Sel::Pad, 2 }, 1); } },
        { "03_kit_mod", [&] { ctx.room = 0; ctx.dockSrc = nb::ModSrc::Lfo2; ctx.select ({ ui::Sel::Pad, 2 }, 2); } },
        { "04_matrix_seq", [&] { ctx.room = 1; P.matrix.view = 0; ctx.select ({ ui::Sel::None, 0 }, 0); } },
        { "05_matrix_oneshot", [&] { ctx.room = 1; P.matrix.view = 1; ctx.select ({ ui::Sel::Cell, 1 }, 1); } },
        { "06_matrix_sample", [&] { ctx.room = 1; P.matrix.view = 2; ctx.select ({ ui::Sel::SampleOp, 1 }, 1); } },
        { "07_grid", [&] { ctx.room = 2; ctx.select ({ ui::Sel::Grid, 0 }, 0); } },
        { "08_keymap", [&] { ctx.room = 3; ctx.select ({ ui::Sel::Zone, 16 }, 0); } },
        { "09_friction", [&] { ctx.room = 0; ctx.select ({ ui::Sel::Pad, 2 }, 0); ctx.openWindow (true, 0); } },
        { "10_bounce", [&] { ctx.fsOpen = false; ctx.openWindow (false, 0); } },
        { "11_routes", [&] { ctx.bdOpen = false; ctx.listOpen = true; ctx.refreshNow(); } },
        { "12_scene_b_8bars", [&] { ctx.listOpen = false; ctx.room = 0; proc->setScene (1); ctx.viewBars = 4; ctx.viewBar = 0; ctx.select ({ ui::Sel::Node, 4 * nb::Pattern::kMaxSteps + 6 }, 0); } },
        { "13_layermax_follow", [&] { proc->setScene (0); ctx.viewBars = 2; ctx.room = 2; ctx.gridRow = 4; ctx.select ({ ui::Sel::Grid, 0 }, 1); } },
        { "14_export", [&] { ctx.room = 0; ctx.select ({ ui::Sel::Pad, 2 }, 0); ctx.overlay = 1; } },
        { "15_midi_out", [&] { ctx.overlay = 2; } },
        { "16_import_folder", [&] { ctx.overlay = 3; ctx.overlayFile = "D:\\Samples\\Field recordings\\Kitchen"; } },
        { "17_default_sequence", [&] { ctx.overlay = 4; ctx.overlayFile = "C:\\Users\\you\\Documents\\Marbelite\\NJQ\\Kitchen kit.NJQ"; } },
        { "18_notice", [&] { ctx.overlay = 0; ui::sendNode (ctx, 2, 4, 24); } },
        { "19_jack", [&] { ctx.noticeText = {}; ctx.bandsOpen = false; ctx.room = 4; ctx.select ({ ui::Sel::Pad, 0 }, 0); } },
        { "20_jack_held", [&] { auto& t = proc->chaos.allTargets(); for (int q : { 3, 7, 11 }) t[(size_t) q].on = false;
                                proc->jack.selfRandomise = 0.5f; proc->jackApply(); proc->jackSetHeld (true); } },
        { "21_jack_roll", [&] { proc->jackSetHeld (false); proc->roll(); ctx.room = 0; ctx.select ({ ui::Sel::Pad, 2 }, 0); } },
        { "22_bands_lane", [&] { proc->setParam (proc->paramId (2, "bands"), 0.7f); proc->setParam (proc->paramId (0, "bands"), 1.0f); ctx.select ({ ui::Sel::Pad, 2 }, 0); } },
        { "23_bands_window", [&] { ctx.bandsOpen = true; } },
        { "24_bands_all", [&] { proc->setParam ("bands_all", 0.5f); } },
        { "25_preset_bar", [&] { ctx.bandsOpen = false; proc->setParam ("bands_all", 0.0f); ctx.room = 0; ctx.select ({ ui::Sel::Pad, 2 }, 0); } },
        { "26_tone_window", [&] { ctx.toneOpen = true; } },
        { "27_tone_changed", [&] { P.chain.colourMode = 5; P.chain.disperserOn = true; P.chain.stone = 0.8f; proc->projectChanged(); } },
        { "28_lane_effects", [&] { ctx.toneOpen = false; P.chain = nb::ChainSettings(); P.lanes[2].hollowOn = true; P.lanes[2].transientOn = true;
                                   P.lanes[2].transient = 0.6f; P.lanes[2].place = 4; proc->projectChanged(); ctx.select ({ ui::Sel::Pad, 2 }, 0); } },
        { "29_layer_matrix", [&] { ctx.layer = 1; ctx.room = 1; P.matrix.view = 0; P.layerMix[2].mute = true; P.layerMix[0].levelDb = -4.5f; proc->projectChanged(); ctx.select ({ ui::Sel::None, 0 }, 0); } },
        { "30_room_fx", [&] { ctx.layer = -1; ctx.room = 5; ctx.select ({ ui::Sel::Pad, 2 }, 0); } },
        { "31_room_mod", [&] { ctx.layer = -1; ctx.room = 6; ctx.dockSrc = nb::ModSrc::Lfo1; ctx.select ({ ui::Sel::Pad, 2 }, 2); } },
        { "32_room_mix", [&] { ctx.layer = -1; ctx.room = 7; ctx.select ({ ui::Sel::Pad, 2 }, 0); } },
        { "33_layer_tab", [&] { ctx.layer = 0; ctx.room = 0; P.layerMix[2].mute = false; P.layerMix[0].levelDb = 0.0f; proc->projectChanged(); ctx.select ({ ui::Sel::Pad, 2 }, 3); } },
        { "34_folded", [&] { ctx.inspectorFolded = true; ctx.stripFolded = true; ctx.select ({ ui::Sel::Pad, 2 }, 0); ctx.refreshNow(); } },
        { "35_unfolded", [&] { ctx.inspectorFolded = false; ctx.stripFolded = false; ctx.layer = 2; ctx.room = 2; ctx.select ({ ui::Sel::Grid, 0 }, 0); ctx.refreshNow(); } },
        // step 4: a second Drums layer with another kit and a pattern of its own, open in the Drums room
        { "36_drums_2", [&] {
            const int d = proc->addDrumsLayer();
            proc->loadKitInto (d, 2);
            proc->loadPresetInto (d, 20);
            P.layerMix[(size_t) nb::drumsLayer (d)].levelDb = -3.0f;
            ctx.drums = d; ctx.layer = nb::drumsLayer (d); ctx.room = 0; ctx.select ({ ui::Sel::Pad, 4 }, 0); } },
        // four Drums layers and two Samplers: the panel's shorter cards, and the Mix room
        { "37_many_layers", [&] {
            proc->addDrumsLayer(); proc->addDrumsLayer(); proc->addSamplerLayer();
            P.layerMix[(size_t) nb::kLayerDrums3].mute = true; P.layerMix[(size_t) nb::kLayerSampler2].levelDb = -9.0f;
            proc->projectChanged();
            ctx.drums = 1; ctx.layer = nb::kLayerDrums2; ctx.room = 0; ctx.select ({ ui::Sel::Pad, 4 }, 0); } },
        { "38_mix_many", [&] { ctx.layer = -1; ctx.room = 7; ctx.select ({ ui::Sel::Pad, 4 }, 0); } },
        // the Layer tab's ranges on Drums 2: the upper half of the keyboard, channel 2
        { "39_layer_ranges", [&] {
            auto& m = P.layerMix[(size_t) nb::kLayerDrums2]; m.keyLo = 60; m.keyHi = 96; m.channel = 2; proc->projectChanged();
            ctx.drums = 1; ctx.layer = nb::kLayerDrums2; ctx.room = 0; ctx.select ({ ui::Sel::Pad, 4 }, 3); } },
        // step 5: the levers. Tone pushed up and touched: the knobs it moves light in its colour, the status says what
        { "40_lever_tone", [&] {
            proc->setParam ("lever1", 0.8f); proc->setParam ("lever6", 0.3f);
            ctx.drums = 0; ctx.layer = 0; ctx.room = 0; ctx.litLever = 0; ctx.select ({ ui::Sel::Pad, 2 }, 0); } },
        { "41_lever_space", [&] { ctx.litLever = 5; ctx.select ({ ui::Sel::Pad, 2 }, 0); } },
        // the Mod room: LFO 1's targets with their depths under its settings, and the levers listed beside them
        { "42_room_mod_routes", [&] {
            ctx.litLever = -1;
            P.mod.routes.push_back ({ nb::ModSrc::Lfo1, "pad/5/decay", -0.35f });
            P.mod.routes.push_back ({ nb::ModSrc::Lfo1, "pad/*/drive", 0.2f });
            proc->projectChanged();
            ctx.layer = -1; ctx.room = 6; ctx.dockSrc = nb::ModSrc::Lfo1; ctx.select ({ ui::Sel::Pad, 2 }, 2); } },
        // Tone picked in the Mod room's lever list: what it moves, with how far, Drums 2's kick lane put on it too
        { "43_room_mod_lever", [&] {
            P.levers[0].targets.push_back ({ "drums2/pad/0/tone", -0.4f });
            proc->projectChanged();
            ctx.modLever = 0; ctx.select ({ ui::Sel::Pad, 2 }, 2); } },
        // Drums 2's lane 1 with Tone touched: the knob a lever was put on lights, and so does every lane's Tone
        { "44_lever_drums2", [&] {
            ctx.modLever = -1; ctx.litLever = 0;
            ctx.drums = 1; ctx.layer = nb::kLayerDrums2; ctx.room = 0; ctx.select ({ ui::Sel::Pad, 0 }, 0); } },
        // step 6: the Stereoroom. The first Drums layer's lanes spread, the snare on a drawn path, a hat swaying, the
        // Sampler at the back left; lane 3 (the snare) chosen
        { "45_stereoroom", [&] {
            ctx.litLever = -1;
            auto& pl = P.stereo.places;
            for (int lane = 0; lane < 16; ++lane)
            {
                auto& q = pl[(size_t) nb::stageNodeOfLane (0, lane)];
                q.on = true;
                if (q.locked) continue;
                q.x = -0.8f + 1.6f * ((lane * 7) % 16) / 15.0f; q.y = 0.1f + 0.3f * lane / 15.0f;
            }
            auto& snare = pl[(size_t) nb::stageNodeOfLane (0, 2)];
            snare.bars = 2.0f; snare.path.clear();
            for (int i = 0; i < nb::kPathPoints; ++i)
            {
                const float t = 6.2831853f * i / nb::kPathPoints;
                snare.path.push_back (0.6f * std::sin (t)); snare.path.push_back (0.35f + 0.25f * std::sin (2.0f * t));
            }
            auto& hat = pl[(size_t) nb::stageNodeOfLane (0, 6)];
            hat.travel = nsr::Travel::Sway; hat.depth = 0.6f; hat.bars = 1.0f;
            auto& smp = pl[(size_t) nb::kStageSampler];
            smp.on = true; smp.x = -0.6f; smp.y = 0.8f; smp.width = 0.9f;
            proc->projectChanged();
            ctx.stereoSel = nb::stageNodeOfLane (0, 2);
            ctx.layer = -1; ctx.room = 8; ctx.select ({ ui::Sel::Pad, 2 }, 0);
        } },
        // step 7: presets. Three of yours saved with tags, one rated and starred, a stock pattern rated; the
        // console's window with the first chosen and its details on the right
        { "46_browser", [&] {
            { auto st = shared::Settings::load(); oldPresetFolder = st.presetFolder; st.presetFolder = presetDir.getFullPathName(); st.save(); }
            presetDir.deleteRecursively(); presetDir.createDirectory();
            const char* names[] = { "Night Bus", "Rubber Stairs", "Steel Rain" };
            const juce::StringArray tags[] = { { "dark", "swing", "broken" }, { "rubber", "bounce", "warm" }, { "metal", "fast", "dark" } };
            for (int i = 0; i < 3; ++i)
            {
                NeoBeatProcessor::PresetInfo info; info.name = names[i]; info.tags = tags[i]; info.genre = i == 1 ? "Go-Go Bounce" : "Swingbeat";
                info.notes = i == 0 ? "Late at night, the kick pushed back." : "";
                info.layers = { "drums", "drums2", "sampler1" };
                juce::String err; proc->savePreset (proc->freePresetFile (names[i]), info, err);
            }
            NeoBeatProcessor::Ratings r; r["Night Bus.NJQ"] = { 4, true }; r["stock:7"] = { 5, false }; NeoBeatProcessor::saveRatings (r);
            ctx.stereoSel = 0; ctx.layer = 0; ctx.drums = 0; ctx.room = 0; ctx.home = false; ctx.browsing = true;
            ctx.refreshNow();
            if (auto* b = findBrowser (true, false)) ui::test::select (b, 0);
        } },
        // the start screen: the same browser on the right, searching by a tag
        { "47_start_browser", [&] {
            ctx.browsing = false; ctx.home = true;
            ctx.refreshNow();
            if (auto* b = findBrowser (true, false)) ui::test::find (b, "#dark");
        } },
        // the Drums room's pattern window, a row being heard (the dot)
        { "48_pattern_window", [&] {
            ctx.home = false; ctx.room = 0; ctx.layer = 0;
            ctx.refreshNow();
            if (auto* b = findBrowser (false, true)) { b->setVisible (true); b->toFront (false); ui::browserOpen (b); ui::test::select (b, 7); ui::test::tryRow (b, 7); }
        } },
        // one click on SAVE: saved at once, the name and tags in place of the status line
        { "49_saved", [&] {
            if (auto* b = findBrowser (true, true)) ui::browserClose (b);
            std::function<juce::Button* (juce::Component*)> findSave = [&] (juce::Component* c) -> juce::Button*
            {
                for (auto* ch : c->getChildren())
                {
                    if (auto* bt = dynamic_cast<juce::Button*> (ch); bt != nullptr && bt->getButtonText() == "SAVE" && ed->getLocalPoint (bt, juce::Point<int>()).y < 40) return bt;
                    if (auto* f = findSave (ch)) return f;
                }
                return nullptr;
            };
            ctx.refreshNow();
            if (auto* bt = findSave (ed.get())) bt->triggerClick();
        } },
    };
    for (auto& s : shots)
    {
        s.set();
        ctx.refreshNow();
        pump (*proc, 1500);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto f = outDir.getChildFile (juce::String (s.name) + ".png");
        f.deleteFile();
        juce::FileOutputStream os (f);
        juce::PNGImageFormat().writeImageToStream (img, os);
        std::printf ("wrote %s\n", f.getFullPathName().toRawUTF8());
    }
    ed.reset();
    { auto st = shared::Settings::load(); st.presetFolder = oldPresetFolder; st.save(); }
    return 0;
}

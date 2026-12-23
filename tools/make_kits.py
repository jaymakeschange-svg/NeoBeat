#!/usr/bin/env python3
"""The stock kits of December 2026, written into Source/engine/Kits.h between its two marks. Each pad's level is worked out here from
how hard its sound lands (tools/forge/hit-loudness.txt: its loudest 100 ms) and how hard its place in a kit should land, so that any
pattern is in balance on any of them. Run after tools/stock_loudness has measured the sounds.

The balance is the one measured in his three records (docs/STOCK-SOUNDS.md): the kick lands 2 to 5 dB harder than the snare, a pipe or
a clank 6 to 8 dB under the kick, a hat about 11."""
import os, re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LOUD = {a: float(b) for a, b in (line.split() for line in open(os.path.join(ROOT, 'tools/forge/hit-loudness.txt')))}
# the sixteen places: how hard each lands (dB, K-weighted, at full velocity), where from left to right, which choke group
PLACES = [('kick', -8.0, 0, 0), ('kick 2', -9.0, 0, 0), ('snare', -10.5, 0, 0), ('snare 2', -12.0, 0.1, 0), ('hat', -18.5, 0.15, 1), ('open hat', -18.0, 0.15, 1), ('hat 3', -19.0, -0.25, 0), ('bonk', -15.0, -0.2, 0),
          ('thud', -11.5, 0, 0), ('clank', -14.5, 0.2, 0), ('junk', -15.5, -0.3, 0), ('drop', -15.5, 0.3, 0), ('horn', -16.0, -0.1, 0), ('stab', -16.5, 0.1, 0), ('bell', -16.0, 0.25, 0), ('fx', -16.0, -0.25, 0)]
# a pad: the sound, or (sound, tune, decay, tone)
KITS = [
    ('Karatejaq', ['kick_deep', 'kick_short', 'snare_karatejaq', 'snare_karatejaq_low', 'hat_tick', 'hat_open', 'hat_ring', 'knock', 'deep_drum', 'pipe', 'pipe_low', 'drop_high', 'horn', 'spring_stab', 'ding', 'train_door']),
    ('Shutter', ['kick_zap', 'kick_tight', 'snare_shutter', 'snare_shutter_kachick', 'hat_closed', ('hat_open', 0, 0.7), 'snare_shutter_small', 'rim', 'thud', 'clank', 'clank_junk', 'liquid_drop', 'horn', 'brake_stab', 'bell_glass', 'jet_riser']),
    ('PVCBlock', ['kick_pipe', 'kick_short', 'snare_pvcblock', 'snare_pvcblock_breath', 'hat_dark', 'hat_breath', 'hat_tick', 'block', 'bonk', 'pipe', 'pipe_short', 'latex_chirp', 'block_high', 'spring_stab', 'bell_dark', 'train_door']),
    ('Iron Yard', ['kick_iron', 'kick_deep', 'snare_iron', 'snare_shutter_ring', 'hat_iron', 'hat_ring', 'hat_closed', 'clank_tight', 'deep_drum', 'clank', 'anvil', 'clank_fall', 'clank_ring', 'brake_stab', 'gong', 'metal_tail']),
    ('Latex Room', ['kick_latex', 'kick_soft', 'snare_latex', 'clap', 'hat_dark', 'hat_breath', 'hat_shaker', 'bonk', 'thud', 'latex', 'latex_deep', 'latex_bounce', 'latex_chirp', 'bubble', 'bell_glass', 'drop_rise']),
    ('New Jack', [('kick_deep', 0, 0.8), 'kick_tight', 'clap_big', 'snare_tight', 'hat_closed', 'hat_open', 'hat_shaker', 'rim', 'deep_drum', 'clank_high', 'pipe_short', 'drop_high', 'horn', 'brake_stab', 'ding', 'jet_riser']),
    ('Night Drive', ['kick_long', 'kick_sub', 'snare_round', 'clap', ('hat_closed', 3, 0.8), ('hat_open', 3), 'hat_shaker', 'rim', 'thud', 'clank_high', 'ding', 'bubble', 'liquid_drop', 'spring_stab', 'bell_dark', 'tail_shimmer']),
    ('Big Hall', ['kick_room', 'kick_driven', 'snare_huge', 'clap_big', 'hat_ring', 'hat_open', 'hat_breath', 'knock', 'deep_drum', 'clank_bell', 'anvil', 'liquid_drop', 'horn', 'brake_stab', 'gong', 'train_door']),
    ('Old Camera', ['kick_soft', 'kick_short', 'snare_shutter_old', 'snare_shutter_dark', 'hat_tick', 'hat_breath', 'hat_dark', 'knock', 'thud', 'pipe_low', 'clank_low', 'drop_rise', 'spring_stab', 'brake_stab', 'bell_dark', 'metal_tail']),
    ('Rust', ['kick_dirty', 'kick_driven', 'snare_deep', 'snare_wire', 'hat_iron', 'hat_open', 'hat_tick', 'block_high', 'deep_drum', 'clank_junk', 'anvil', 'clank_fall', 'horn', 'brake_stab', 'clank_ring', 'train_door']),
    ('Glass and Rubber', ['kick_round', 'kick_latex', 'snare_whip', 'snare_shutter_bright', 'hat_closed', 'hat_ring', 'hat_shaker', 'bonk', 'block', 'clank_rise', 'clank_bell', 'bubble', 'latex', 'spring_stab', 'bell_glass', 'tail_shimmer']),
    ('Small Room', ['kick_short', 'kick_round', 'snare_tight', 'snare_breath', 'hat_tick', ('hat_closed', 0, 1.6), 'hat_dark', 'rim', 'bonk', 'clank_tight', 'pipe_short', 'block', 'block_high', 'latex_chirp', 'ding', 'bubble']),
    # the one kit of the tester's edition (Source/engine/Edition.h): for every place the sound with the least hiss, room and tail,
    # and none with something before its hit
    ('Clean Kit', ['kick_round', 'kick_tight', 'snare_wire', 'clap', 'hat_closed', ('hat_open', 0, 0.7), 'hat_tick', 'rim', 'thud', 'clank_tight', 'pipe_short', 'drop_high', 'block_high', 'spring_stab', 'ding', 'metal_tail']),
]

if __name__ == '__main__':
    from embed_forge import SOUNDS
    every = {f for _, group in SOUNDS for f, _ in group}; used = set(); out = []
    num = lambda x: ('%.2f' % x).rstrip('0').rstrip('.') + ('.0f' if x == int(x) else 'f')
    for name, pads in KITS:
        assert len(pads) == 16, name
        rows = []
        for (place, loud, pan, choke), p in zip(PLACES, pads):
            f, tune, decay, tone = (list(p) + [0, 1, 0][len(p) - 1:]) if isinstance(p, tuple) else (p, 0, 1, 0)
            assert f in every, f; used.add(f)
            level = max(-18.0, min(12.0, round(2 * (loud - LOUD['forge/' + f])) / 2))
            rows.append(f'            {{ "forge/{f}", {num(tune)}, {num(decay)}, {num(tone)}, 0.0f, -1, 0.5f, {num(pan)}, {num(level)}' + (f', {choke}' if choke else '') + ' }')
        out.append(f'        {{ "{name}", {{ {{\n' + ',\n'.join(rows) + ' } } },')
    print('in no kit:', sorted(every - used) or 'none')
    p = os.path.join(ROOT, 'Source/engine/Kits.h'); s = open(p).read(); a, b = '        // the kits of December 2026 (tools/make_kits.py)\n', '        // (to here)\n'
    i, j = s.index(a) + len(a), s.index(b); open(p, 'w').write(s[:i] + '\n'.join(out) + '\n' + s[j:]); print(len(KITS), 'kits written')

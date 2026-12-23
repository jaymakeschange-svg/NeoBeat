"""The words of the manual. make_manual.py lays them out; steps.txt does what they say in the real window and takes the pictures.

`word` is a word on the screen, **strong**, [[id|text]] a jump. A step is one action: a string, or (the action, a small line under it).
Marks are (number, x, y, w, h) in a window of 1440 x 900, with 'over' or 'under' after them where the number would cover a word."""

VERSION = '3.1.2'
S, L, T, K = 'Start here', 'Whatever you like', 'Testing', 'To keep'
PLAY = (1304, 25, 68, 68)                                    # the round button

def row(n): return 389 + 22 * (n - 1)                        # the middle of lane n

FIRST = ['install', 'beat', 'mine', 'keep']
MORE = ['where', 'daw', 'change', 'shape', 'folder', 'space', 'friction', 'bounce', 'keys', 'hold', 'grid', 'onehit', 'levers', 'jack', 'stereo', 'export', 'skins']
TEST = ['test', 'report']
KEEP = ['sheet', 'remove']

PAGES = [
dict(id='cover', kind='cover', title='NeoBeat', go='Start', text=['A drum machine that plays your own sounds.', 'Every page here is one thing to do. Most take a minute or two. Stop after any of them.'], picture=dict(file='where', crop=(0, 0, 1440, 900))),

dict(id='pages', kind='list', part='The list of pages', title='What do you want to do?'),

# ------------------------------------------------------------------ start here
dict(id='install', part=S, of=(1, 4), time='3 minutes', title='Put it on your Mac', steps=[
    ('Double-click `2 Install NeoBeat`.', 'Your Mac says it was not opened. That is normal here. Click `Done`.'),
    ('Open `System Settings`, then `Privacy & Security`.', 'Scroll down until you see NeoBeat’s name.'),
    ('Click `Open Anyway`, and once more.', 'Type the password you log in to your Mac with.'),
    ('Click `Continue`, then `Install`.', 'It may ask for the password again.'),
    'Click `Close`.'],
    picture=dict(file='install', crop=(0, 0, 1440, 900)),
    under='Why the warning? Your Mac shows it for every program that is not registered with Apple. This test version is not registered yet.',
    hear='There is a `NeoBeat 3.1` in your Applications.', help='No `Open Anyway`? Double-click the installer again, then look again. The button is only there for an hour.'),

dict(id='beat', part=S, of=(2, 4), time='1 minute', title='Hear a beat', steps=[
    ('Open `NeoBeat 3.1`.', 'It is in your Applications.'),
    ('Rest the pointer on a name.', 'You hear that beat for a moment. Nothing opens yet.'),
    'Double-click the one you like.',
    ('Press the round button.', 'It starts the beat. Press it again and it stops.')],
    picture=dict(file='beat', crop=(192, 14, 1228, 566), marks=[(2, 262, 378, 402, 22), (3, 262, 466, 402, 22), (4, *PLAY)]),
    hear='The beat goes round and round.', help='No sound? At the top left of the window click `Options`, then `Audio/MIDI Settings`, and choose your speakers or headphones.'),

dict(id='mine', part=S, of=(3, 4), time='2 minutes', title='Put your own sound in', steps=[
    ('Let the beat play.', 'As on [[beat|the page before]].'),
    ('Find a short sound on your Mac.', 'WAV, AIFF, MP3 or M4A.'),
    ('Drag it onto a bright name, such as `Wire Snare`, and let go.', 'The dim names have nothing to play yet.'),
    ('Do it again with another sound.', 'There are sixteen lanes, with one sound on each.')],
    picture=dict(file='mine_before', crop=(60, 344, 800, 400), marks=[(3, 256, row(3) - 13, 160, 26)], file_at=(430, 560, 'My snare.wav', 338, row(3) + 6)),
    hear='The name is now your sound’s name, and the beat plays it.', help='You liked it better before? Click `Undo`, or right-click the name and choose `Back to the library sound`.'),

dict(id='keep', part=S, of=(4, 4), time='1 minute', title='Keep it', steps=[
    ('Click `Save`.', 'At the top, in the middle. It is kept already.'),
    ('Type a name and press Return.', 'Only if you like.'),
    ('Click `Home`.', 'Your beat is on the right, under `Recent`. Click it there to open it again.')],
    picture=[dict(file='mine', crop=(212, 16, 640, 92), marks=[(1, 714, 44, 40, 30, 'under'), (3, 470, 44, 46, 30, 'under')]), dict(file='keep', crop=(212, 16, 640, 72), marks=[(2, 266, 42, 236, 31)]), dict(file='recent', crop=(1072, 90, 320, 66), marks=[(3, 1108, 124, 262, 23)], share=0.55)],
    hear='Your beat’s name is under `Recent`.', help_title='That is all you need', help='Stop here if you like. Another day, pick anything from [[pages|the list]].'),

# ------------------------------------------------------------------ whatever you like
dict(id='where', part=L, time='1 minute', title='What is where', kind='look', steps=[
    '`Home`: all the beats',
    'Start and stop',
    'Sixteen sounds',
    'Their hits, from left to right',
    'Knobs, for one sound',
    'Levers, for all the sounds',
    'Keys to play on'],
    picture=dict(file='where', crop=(18, 14, 1404, 866), dim=0.24, marks=[(1, 470, 44, 46, 30, 'under'), (2, *PLAY), (3, 260, 378, 96, 352), (4, 420, 378, 682, 352), (5, 1112, 262, 260, 362), (6, 62, 756, 296, 92), (7, 370, 754, 1010, 94)]),
    hear_title='You don’t have to learn this', hear='Rest the pointer on anything. After a moment a line says what it does.', help_title='Lost?', help='Esc closes what is open. `Home` brings you to the list. `Undo` takes back the last thing you did.'),

dict(id='daw', part=L, time='3 minutes', title='Use it in your music program', kind='columns', lead='Find your program, and do only its three steps.', columns=[
    ('Ableton Live', ['In the browser: `Plug-Ins`, `VST3`, `Marbelite`.', 'Drag `NeoBeat 3.1` onto a MIDI track.', 'Open a beat in NeoBeat. Press play in Live.'], 'Not there? `Settings`, `Plug-Ins`: switch on `Use VST3 Plug-In System Folders`.'),
    ('Logic Pro', ['Make a new track: `Software Instrument`.', 'Click its `Instrument` slot: `AU Instruments`, `Marbelite`, `NeoBeat 3.1`.', 'Open a beat in NeoBeat. Press play in Logic.'], 'Not there? Quit Logic and open it again.'),
    ('GarageBand', ['Make a new track: `Software Instrument`. Press B.', 'Click `i`, open `Plug-ins`, click the instrument’s slot: `AU Instruments`, `Marbelite`, `NeoBeat 3.1`.', 'Open a beat in NeoBeat. Press play in GarageBand.'], 'Not there? `Settings`, `Audio/MIDI`: tick `Enable Audio Units`.')],
    hear='NeoBeat starts and stops with the song, at the song’s speed.', help_title='Saving', help='Save the song as always. Your beat is saved with it.'),

dict(id='change', part=L, time='2 minutes', title='Change the beat', steps=[
    ('Click an empty place beside a name.', 'A hit comes there. Click a hit and it goes.'),
    ('Drag a hit up or down.', 'Up is louder, down is quieter.'),
    ('Right-click a hit and choose `Ratchet x3`.', 'Three quick ones in place of one. On a trackpad, click with two fingers.'),
    'Click `Undo` for each thing you don’t like.'],
    picture=dict(file='change', crop=(246, 344, 860, 300), marks=[(1, 505, row(4) - 11, 40, 22), (2, 676, row(3) - 11, 72, 22), (3, 842, row(4) - 11, 62, 22)]),
    hear='You hear your hit whenever the white line passes it.', help='The white line stands still? Press the round button at the top right.'),

dict(id='shape', part=L, time='2 minutes', title='Shape a sound', steps=[
    ('Click a name, such as `Wire Snare`.', 'Its knobs are on the right.'),
    ('Drag `Tune` up or down.', 'Higher or lower.'),
    ('Drag `Decay` down.', 'Shorter.'),
    ('Drag `Fat` up.', 'These five are effects. Click the name of one to switch it off or on.'),
    'Double-click a knob: it goes back.'],
    picture=dict(file='shape', crop=(880, 90, 510, 550), marks=[(2, 1118, 290, 52, 90), (3, 1182, 290, 52, 90), (4, 1216, 548, 50, 74)], share=0.58),
    hear='Only that one sound changes.', help='It jumps too far? Hold Shift while you drag: the knob goes slowly.'),

dict(id='folder', part=L, time='2 minutes', title='Fill it with a folder of sounds', steps=[
    ('Click `Home`, then drag a folder of sounds onto `Drums`.', 'Any folder with short sounds in it.'),
    ('Click `Pick the most musical`.', 'NeoBeat listens to all of them and picks sixteen.'),
    'Click `Done`.',
    ('Press the round button.', 'No hits on the lanes yet? Click `Pick a pattern`, and choose one.')],
    picture=[dict(file='beat', crop=(250, 84, 860, 262), marks=[(1, 268, 96, 204, 240)], share=0.8), dict(file='folder', crop=(392, 150, 658, 206), marks=[(2, 730, 300, 300, 46)], share=0.8), dict(file='folder_report', crop=(392, 150, 658, 104), marks=[(3, 950, 162, 84, 30)], share=0.8)],
    hear='The names are your files’ names, and the beat plays them.', help='You want all of them, not sixteen? Click `Import all`: the rest go to [[grid|the grid of sixty-four]].'),

dict(id='space', part=L, time='1 minute', title='Put it in a huge room', steps=[
    'Let a beat play.',
    ('Right-click `Drums`, at the top left.', 'On a trackpad: click with two fingers.'),
    'Choose `Send to a reverb`, then `Galactic`.',
    'Too much? Right-click again, `Effect chains...`, and drag the lower bar to the left.',
    'Enough? Right-click again, `Take the effects off`.'],
    picture=[dict(file='where', crop=(48, 76, 250, 100), marks=[(2, 66, 95, 175, 64)], share=0.36), dict(file='space', crop=(112, 100, 754, 300), marks=[(3, 136, 259, 410, 24), (3, 560, 372, 296, 24)], share=0.86), dict(file='space_level', crop=(780, 210, 480, 130), marks=[(4, 1010, 298, 176, 24)], share=0.5)],
    hear='The beat sounds as if it stood far away in a huge space.', help='You want echoes instead? `Send to a delay` is in the same menu.'),

dict(id='friction', part=L, time='2 minutes', title='Stretch a sound', steps=[
    ('Right-click a bright name, such as `Wire Snare`.', 'On a trackpad: click with two fingers.'),
    'Choose `Send lane to a Friction Stretch window`.',
    ('Drag `Stretch` up.', 'The hit is pulled out like tape off a roll.'),
    'Try `Jump rate`, then `Screech`.',
    'Press Esc to close the window.'],
    picture=dict(file='friction', crop=(134, 84, 1174, 734), marks=[(3, 526, 518, 64, 98), (4, 238, 518, 64, 98), (4, 334, 615, 64, 98)], dim=0.35),
    hear='Each snare is now a long, jerky pull.', help='To hear the plain sound again click `On`, at the top of the window. It then says `Off`.'),

dict(id='bounce', part=L, time='2 minutes', title='Bounce a sound', steps=[
    ('Right-click a bright name, such as `Wire Snare`.', 'On a trackpad: click with two fingers.'),
    'Choose `Send lane to a Bounce Delay window`.',
    ('Drag a ball.', 'Left and right is where you hear it. Up is further away.'),
    ('Drag `Bounciness` up or down.', 'A lively ball, or a tired one.'),
    'Press Esc to close the window.'],
    picture=dict(file='bounce', crop=(134, 84, 1174, 734), marks=[(3, 572, 300, 60, 60), (4, 588, 514, 72, 98)], dim=0.35),
    hear='After each hit you hear it bounce away.', help='Too many bounces? Drag `Bounces` down.'),

dict(id='keys', part=L, time='1 minute', title='Play one sound on the keys', steps=[
    ('Click `Home`, then drag one sound onto `Sampler`.', 'One with a tone in it works best: a bell, a bottle, a voice.'),
    ('Click the keys at the bottom.', 'Or play your MIDI keyboard.')],
    picture=[dict(file='beat', crop=(250, 84, 860, 262), marks=[(1, 892, 96, 204, 240)]), dict(file='keys', crop=(366, 744, 1020, 110), marks=[(2, 374, 756, 1002, 88)])],
    hear='Every key plays your sound, higher or lower. The key marked C3 plays it as it is.', help='Your MIDI keyboard does nothing? Click `Options`, then `Audio/MIDI Settings`, and tick your keyboard.'),

dict(id='hold', part=L, time='1 minute', title='Play the beat with one key', steps=[
    'Open a beat.',
    'Click `Key`.',
    ('Hold a key down.', 'At the bottom of the window, or on your MIDI keyboard.'),
    'Let it go.',
    'Click `Host` when you are done.'],
    picture=dict(file='hold', crop=(366, 304, 1020, 552), marks=[(2, 982, 344, 58, 28, 'over'), (5, 924, 344, 58, 28, 'over'), (3, 374, 756, 1002, 88)]),
    hear='The beat plays for as long as you hold the key. A higher key plays it higher.', help='It goes on after you let go? `Latch` is on. Click `Held`.'),

dict(id='grid', part=L, time='2 minutes', title='Draw with sixty-four sounds', steps=[
    'Click `Home`, then drag a folder of sounds onto `Layermax`.',
    ('Click `Starter`.', 'It draws a first beat.'),
    'Press the round button.',
    ('Draw in the grid with the mouse.', 'Every row is one of your sounds. Time runs from left to right.'),
    'Click `Erase` to rub boxes out.'],
    picture=dict(file='grid', crop=(268, 90, 1110, 646), marks=[(2, 972, 640, 110, 30), (4, 420, 186, 270, 536), (5, 972, 290, 110, 30)], dim=0.35),
    hear='You hear a box when the frame passes over it.', help='Too much of it? `Clear` empties the grid. `Undo` brings it back.'),

dict(id='onehit', part=L, time='2 minutes', title='Change one single hit', steps=[
    'Let a beat play.',
    'Click `+ Layer`, then `Matrixxxer`.',
    'Pick an effect at the bottom, such as `Freezing`.',
    ('Click one of the dots.', 'That one hit goes through the effect.'),
    'Enough? Click `Back to init`, on the right.'],
    picture=dict(file='onehit', crop=(40, 40, 1346, 700), marks=[(2, 182, 74, 48, 18), (3, 344, 692, 70, 26), (4, 478, 246, 70, 34), (5, 1238, 614, 120, 26)]),
    hear='One snare hangs in the air. The others are as they were.', help='Can’t tell which one it is? Click `Play the hit`, on the right: you hear that one alone.'),

dict(id='levers', part=L, time='1 minute', title='Change all the sounds at once', steps=[
    'Let a beat play.',
    ('Drag a lever up or down.', 'At the bottom left. What it changes is written under it.'),
    'Drag another one.',
    ('Right-click a lever, then `Back to the middle`.', 'On a trackpad: click with two fingers.')],
    picture=dict(file='levers', crop=(50, 744, 420, 112), marks=[(2, 208, 754, 36, 94)], dim=0.3),
    hear='The whole beat changes, not one sound.', help='You can’t find your way back? Right-click each lever: `Back to the middle` takes its change away.'),

dict(id='jack', part=L, time='1 minute', title='Make it stutter', steps=[
    'Let a beat play.',
    'Click `Jack`.',
    'Click `Off`. It now says `On`.',
    ('Drag `Density` up or down.', 'More stutters, or fewer.'),
    'Click `On` to stop it.'],
    picture=dict(file='jack', crop=(262, 84, 840, 326), marks=[(2, 526, 100, 44, 26, 'under'), (3, 288, 178, 96, 30), (4, 304, 220, 58, 86)]),
    hear='The beat trips over itself, and finds its way back.', help='Nothing happens? The beat has to play: press the round button.'),

dict(id='stereo', part=L, time='1 minute', title='Give each sound a place', steps=[
    'Let a beat play. Put headphones on.',
    'Click `Stereo`.',
    'Click `Spread this layer`.',
    ('Drag a ball.', 'Left, right, near or far. The numbers are the lanes.'),
    'Enough? Click `All off`.'],
    picture=dict(file='stereo', crop=(268, 90, 830, 440), marks=[(2, 634, 100, 48, 26, 'under'), (3, 474, 492, 170, 28), (4, 474, 158, 342, 326), (5, 716, 492, 100, 28)]),
    hear='Every sound comes from somewhere else.', help='Which ball is which? The list on the left has the same numbers.'),

dict(id='export', part=L, time='1 minute', title='Make an audio file of it', steps=[
    ('Right-click `Save`.', 'On a trackpad: click with two fingers.'),
    'Choose `Export the pattern as WAV and MIDI...`.',
    'Click `Export`.',
    ('Drag `Drag the WAV` out of the window.', 'Onto your desktop, or into a song.')],
    picture=dict(file='export', crop=(372, 150, 690, 474), marks=[(3, 410, 496, 170, 40), (4, 410, 572, 200, 40)], share=0.8),
    hear='The files are also in your Music folder, in `Marbelite`, then `Exports`.', help='You want each sound in a file of its own? Click `WAV · Each lane` before you click `Export`.'),

dict(id='skins', part=L, time='1 minute', title='Change its colour', steps=[
    'Click `Skins`.',
    'Click a colour.',
    ('Click `Day`.', '`Night` brings the dark back.'),
    'Click anywhere else. The list closes.'],
    picture=dict(file='skins', crop=(18, 14, 1100, 560), marks=[(1, 666, 44, 42, 30, 'under'), (2, 486, 200, 240, 320), (3, 610, 104, 116, 30)], dim=0.2),
    hear='Every NeoBeat opens in that colour from now on.', help='Hard to read? Drag the slider under `Transparency` to `Frosted`.'),

# ------------------------------------------------------------------ testing
dict(id='test', part=T, time='10 minutes each', title='What to test', kind='rounds', lead='Three rounds. Do one and stop, or do them all. Tick what works. **Stuck for two minutes? Then you have found something:** write it on [[report|the next page]] and go on.', rounds=[
    ('1. The basics', ['It opens, by itself and in your music program.', 'The beats play without clicks or gaps.', 'Your own sounds go in, and still sound like your sounds.', 'A beat you kept opens again exactly as it was.', 'The words in the window say what happens.']),
    ('2. In a song', ['It starts, stops and keeps time with the song.', 'Change the song’s speed: the beat follows.', 'Save the song, quit, open it again: all is as you left it.', 'Put in three NeoBeats at once.', 'Export the song: it sounds like what you heard.']),
    ('3. Try to break it', ['Click fast. Change beats while it plays.', 'Drag in odd files: long, tiny, or not a sound at all.', 'Turn every knob in one place all the way up, then down.', 'Let it play for half an hour.', 'Do the thing you think it can’t take.'])]),

dict(id='report', part=T, time='2 minutes', title='Something went wrong', kind='report', lead='Type into the boxes, save this file, and send it to whoever gave you NeoBeat. Half a sentence is enough. One thing at a time.'),

# ------------------------------------------------------------------ to keep
dict(id='sheet', part=K, title='Everything on one page', kind='sheet', mouse=[
    ('Click an empty place', 'A hit comes there'), ('Click a hit', 'It goes'), ('Drag a hit up or down', 'Louder, quieter'), ('Right-click almost anything', 'More to choose from (trackpad: two fingers)'),
    ('Drag a knob up or down', 'More, less. With Shift: slowly'), ('Double-click a knob', 'Back to its start'), ('Rest on anything', 'A line says what it does')],
    keys=[('Esc', 'Closes what is open'), ('Command Z', 'Takes back the last thing'), ('Shift Command Z', 'Does it again')],
    words=[('Lane', 'One sound, and its row of hits'), ('Scene', 'A whole beat. A, B, C and D are four of them'), ('Layer', 'A group of sounds: Drums, Sampler, Layermax, Matrixxxer'), ('Room', 'One of the pages: Drums, Key map, FX, Mod, Jack, Mix, Stereo'), ('Host', 'NeoBeat follows your music program')],
    hear_title='Undo is dim?', hear='Every room has an Undo of its own. Go back to the room where you did it.', help_title='No sound?', help='Is the round button on? Is a beat open? Is `Options`, `Audio/MIDI Settings` set to your speakers?'),

dict(id='remove', part=K, time='1 minute', title='Take it off your Mac', steps=[
    ('In the Finder press Shift Command G. Type `/Library/Audio/Plug-Ins` and press Return.', ''),
    'Open `Components`. Drag `NeoBeat 3.1` to the Trash.',
    'Open `VST3`. Drag `NeoBeat 3.1` to the Trash.',
    'Open your Applications. Drag `NeoBeat 3.1` to the Trash.'],
    draw='remove', hear='NeoBeat is gone from your music program the next time you open it.', help_title='Your beats', help='They stay in your Music folder, in `Marbelite`. Throw that away too if you want nothing left.'),
]

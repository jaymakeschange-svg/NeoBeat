// NeoBeat 3.1 — the glass box, the look of 22 December ("a physical glass transparent box with circuitry underneath").
//
// The box itself is a picture: a 3D scene of a clear plastic case with a green and gold circuit board in it (tools/glass),
// rendered four ways - by night and by day, clear and frosted - and mixed here by how clear you want it. A colour is laid
// over it the way coloured plastic colours it: by how many faces of plastic the light has crossed at each point.
//
// There are two boxes: the Drums room's, with the display over the sixteen lanes, and the one every other room uses,
// where the display fills the middle. What the rooms draw lies on one of two things: the glass over the board, or the
// display; the lettering takes its colour from how bright that is, so it can be read through every colour of glass.
//
// Painter hands all of this to the shared drawing code (Ui.h), so a room says "a well here, a knob there" as before.
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "../neobeat/shared/Ui.h"

namespace ui::glass
{
// ------------------------------------------------------------------ the glass you chose
struct Colour
{
    const char* name;
    float pane[3];                 // what one pane of it lets through: red, green, blue
    float behind[2];               // how much of the light behind the lettering is left, over clear or dark glass and over milky glass
    float milky;                   // how strongly it lies over milky glass by day (the four darkest keep all of it)
};
const std::vector<Colour>& colours();       // twenty-four

// One choice for every NeoBeat on this computer, kept beside its settings. Night and day each have a clearness of their own.
struct Choice { int colour = 0; bool day = false; float night = 1.0f, light = 0.0f; };
const Choice& choice();
void choose (const Choice&, bool keep = true);
int version();                              // goes up with every change, so a window knows to draw itself again
float clear();                              // 0 frosted .. 1 clear, of the one that is on

// ------------------------------------------------------------------ what is being drawn on
enum class On { Glass, Page };              // the glass over the board; the display
void on (On);                               // set by a part of the window before it paints itself and what is in it
void stand (const juce::Component&);        // the same, by where a part of the window is: every paint begins with one of the two
On now();
bool darkInk();                             // is the lettering dark there?
juce::Colour ink (int k = 0);               // lettering: 0 what is chosen, 1 the rest, 2 what is empty or off
juce::Colour veil (float alpha);            // white on dark, black on light: panes, lines and wells are made of it
juce::Colour line();
juce::Colour page();                        // the display's own colour
juce::Colour lamp (int layer);              // a layer's colour, as light
juce::Colour tint (int layer);              // the same, as ink on what is being drawn on
juce::Colour tone (juce::Colour);           // a pale colour that means something (an effect, a mark), deep enough to be read on a light ground
void accent (int layer);                    // the layer whose colour the knobs, sliders and marks take
int accent();

// ------------------------------------------------------------------ the pictures
enum class Box { Drums, Room };
// the box as it is now, exactly w x h pixels
const juce::Image& box (Box, int w, int h);
// over the window's 1440 x 900. wired: the right side as the Sound tab needs it, a gold wire from under every knob to the
// chip; otherwise that side is plain board, so that nothing runs behind the words and knobs the other tabs put there
void paintBox (juce::Graphics&, Box, bool wired);
bool late();                                // while the window is being dragged to another size the picture is only stretched: true once it should be drawn again
void rest();                                // lets go of what the pictures are mixed from; they are read again when the glass or the size changes
// small things of glass, over whatever is behind them
void knobCap (juce::Graphics&, juce::Point<float> centre, float radius, float alpha = 1.0f);
void slab (juce::Graphics&, juce::Rectangle<float>, juce::Point<int> at);     // a plate standing on the glass: it blurs what is behind it. at: where the part of the window it is drawn in begins
void bead (juce::Graphics&, juce::Point<float> centre, float radius);
void leverBead (juce::Graphics&, int lever, juce::Point<float> centre);      // one of the eight glass beads on the steel rods
// lights, laid over the box as bright as the sound makes them, in a layer's colour
enum class Light { Lane, Rim, Play, Slab, Keys };
void shine (juce::Graphics&, Light, juce::Rectangle<float> to, float level, int layer, int lane = 0, juce::Rectangle<float> part = {});

// ------------------------------------------------------------------ words
juce::Font sans (float size, bool medium = false);
juce::Font display (float size, bool light = false);
juce::String say (const juce::String&);     // "SHOW BARS" as it is written: "Show bars". Names keep their own capitals

// a control's name as text alone, for what a click on it does ("Undo", "Save"): set on a button before it is shown
void bare (juce::Button&, bool left = false);

// What every NeoBeat window on this computer shares: the hand the shared drawing code draws with, and JUCE's own look
// for buttons, menus and tips. Held by each window through a juce::SharedResourcePointer, so it goes with the last one.
class House
{
public:
    House(); ~House();
    void read();                            // the colours a LookAndFeel holds, after a change of glass
private:
    std::unique_ptr<juce::LookAndFeel> look;
};
// a sheet of the display's own colour, close to solid, for what opens over the box; what is behind it is dimmed a little
void sheet (juce::Graphics&, const juce::Component& window, juce::Rectangle<float>, float radius = 18.0f);

// a knob's ring and pointer over its cap, its name and its value
struct KnobFace
{
    juce::String label, text; float amount = 0.0f, from = 0.0f; juce::Colour colour;
    bool main = false, lit = false, enabled = true;
    bool on = true, core = false;           // an effect that is off is drawn faint; one that is on has a light in its middle
};
void paintKnob (juce::Graphics&, juce::Rectangle<float>, const KnobFace&);
// a row of buttons where one is chosen: the chosen one's thumb
void paintThumb (juce::Graphics&, juce::Rectangle<float>);
} // namespace ui::glass

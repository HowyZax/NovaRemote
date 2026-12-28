#pragma once

#include "geom.h"

// The look of every page. Change a color here, not in the page that uses it.
// Gold is a value the user can change, red is record or a fault, green is play or
// an output, blue is the page or bus that is selected. NamedColor in geom.h holds
// the text and meter colors.
namespace theme {

inline Color mix(Color a, Color b, float t) {
    auto f = [t](unsigned char x, unsigned char y) { return (unsigned char)(x + (y - x) * t + 0.5f); };
    return Color{ f(a.r, b.r), f(a.g, b.g), f(a.b, b.b), 255 };
}

const Color kWindow = Color::rgb(0x0C0E11);   // behind everything
const Color kBar = Color::rgb(0x1A1D22);      // behind the top tabs, status lines
const Color kPanel = Color::rgb(0x1A1D22);    // groups of controls
const Color kButton = Color::rgb(0x3A424E);
const Color kTab = Color::rgb(0x2C323B);      // a tab that is not showing
const Color kTabOn = Color::rgb(0x2B67A8);    // the tab being shown, and the line under the tabs
const Color kTabText = Color::rgb(0xC6CDD6);
const Color kWell = Color::rgb(0x060709);     // meters, timecode
const Color kLine = Color::rgb(0x4A535F);     // thin outlines
const Color kText = Color::rgb(0xECEFF3);
const Color kDim = Color::rgb(0xB3BCC8);      // captions
const Color kInk = Color::rgb(0x0E1114);      // text on a bright cell
const Color kAccent = Color::rgb(0x4DA3FF);
const Color kRecBack = Color::rgb(0x5A1B17);
const Color kPlay = Color::rgb(0x4ADE80);
const Color kPlayBack = Color::rgb(0x12321F);
const Color kAlert = Color::rgb(0xB3261E);

} // namespace theme

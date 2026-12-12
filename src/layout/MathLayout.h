// Sets a formula as TeX does: mlist_to_hlist (tex.web part 36, and The TeXbook's
// Appendix G, rules 1 to 22), with the font's MATH table in place of the \fontdimen
// parameters of TeX's math fonts, as LuaTeX and XeTeX do for OpenType fonts.
//
// The result is a box (MathBox): its width, height and depth, which the line builder
// sets like any other box, and the glyphs and rules in it. For the editor it also
// says where the insertion point goes at each place in the formula, and where the
// empty slots (the radicand of a new root, the limits of a sum) are drawn.
//
// All lengths are in sp; y goes up from the baseline, as in TeX.

#pragma once

#include "engine/Units.h"
#include "layout/MathFont.h"
#include "model/Math.h"

#include <QList>

#include <memory>

struct MathBox
{
    Scaled width = 0, height = 0, depth = 0;

    struct Glyph {
        quint32 glyph = 0;
        Scaled x = 0, y = 0;     // its origin, from the box's
        Scaled size = 0;         // the font size it is drawn at (smaller in scripts)
    };
    struct Rule {                // a fraction's bar, a root's top
        Scaled x = 0, y = 0;     // its bottom left corner
        Scaled width = 0, height = 0;
    };
    // An empty list in the formula, shown as a box on the screen so the user can see
    // where something goes (never printed). Optional ones (a root's degree) take no room.
    struct Slot {
        MathPlace place;
        Scaled x = 0, y = 0, width = 0, height = 0, depth = 0;
        bool optional = false;
    };
    // Where the insertion point is drawn for a place in the formula: x, the baseline of
    // its list, and how far up and down it reaches.
    struct Caret {
        MathPlace place;
        Scaled x = 0, y = 0, height = 0, depth = 0;
    };

    QList<Glyph> glyphs;
    QList<Rule> rules;
    QList<Slot> placeholders;
    QList<Caret> carets;
    std::shared_ptr<const MathFont> font;
    // A box for an optional empty slot: it carries the slot and the insertion point,
    // but adds nothing to the width, height or depth of the box it goes in.
    bool ghost = false;

    // Puts another box in this one with its origin at (dx, dy), growing this one's
    // height and depth to hold it (its width is the caller's business).
    void add(const MathBox &box, Scaled dx, Scaled dy);

    const Caret *caret(const MathPlace &place) const;
    // The place nearest to a point in the box (for a click).
    MathPlace nearest(Scaled x, Scaled y) const;
};

using MathBoxPtr = std::shared_ptr<const MathBox>;

namespace MathLayout {

// A formula set with `font` at `size` (the text's size: 10pt is 655360 sp), in
// display style for a display, text style in a line.
MathBox layOut(const MathFormula &formula, std::shared_ptr<const MathFont> font, Scaled size);

// The character a symbol is drawn with: Latin letters and lowercase Greek in the
// font's mathematical italic (U+1D44E and on), as TeX sets them; others as they are.
char32_t mathCharacter(char32_t c);

}  // namespace MathLayout

// The length of a line in characters, and the left and right margins that give a
// line of the best length for the body font (Document Settings and Page Settings).
//
// Typographers agree that a line of about 66 characters, spaces counted, is the
// easiest to read in a single column, and 45 or so in each of several columns
// (Bringhurst, The Elements of Typographic Style, 2.1.2). How many characters fit
// depends on the font: TX measures an average character of the font's regular face
// by setting a passage of ordinary English prose, in design units as every
// measurement in TX is, so the answer is the same on every system.

#pragma once

#include "engine/Units.h"
#include "model/DocumentSettings.h"

#include <QString>

namespace LineLength {

constexpr int kBestOneColumn = 66;     // characters a line in a single column
constexpr int kBestPerColumn = 45;     // ... in each of two or more columns

// The best number of characters a line for this many columns.
int bestCharacters(int columns);

// The average width of a character, spaces included, in the regular face of the
// family of `postScriptName` (bold and italic ignored), at `size`.
Scaled averageCharacter(const QString &postScriptName, Scaled size);

// About how many characters fit on a line of one column, for text `textWidth` wide
// (the page between its margins) set in columns.
double charactersPerLine(Scaled textWidth, const Columns &columns, Scaled averageCharacter);

// The text width (between the margins) that gives lines of the best length.
Scaled bestTextWidth(const Columns &columns, Scaled averageCharacter);

// The left and right margins for lines of the best length on a page `pageWidth`
// wide. The two keep the proportion of `left` to `right` (equal if both are 0), each
// is rounded to a tidy value in `unit` (half a millimetre, a fiftieth of an inch) and
// none is less than a quarter inch: on a page too narrow for the best length, the
// lines are as long as those margins allow.
struct Sides {
    Scaled left = 0, right = 0;
};
Sides bestMargins(Scaled pageWidth, Scaled left, Scaled right, const Columns &columns,
                  Scaled averageCharacter, Unit unit);

}  // namespace LineLength

// Font names. The Swift TX keeps a font as its PostScript name ("Times-Roman",
// "Palatino-Bold"), which is what Core Text uses; Qt finds fonts by family and style.
// FontCatalog turns one into the other, the same way on every system.
//
// A document may name a font this computer doesn't have (Times on Linux). Then TX
// uses the built-in look-alike (TeX Gyre Termes for Times, Pagella for Palatino,
// Heros for Helvetica and Arial, Cursor for Courier) and says so, so the user knows
// why the lines may break differently from the Mac.

#pragma once

#include <QString>

struct FontFace
{
    QString family;              // as Qt names it: "TeX Gyre Termes", "Times"
    bool bold = false;
    bool italic = false;
    bool substituted = false;    // the named font isn't here: a look-alike stands in
};

namespace FontCatalog {

// The face a PostScript name stands for.
FontFace resolve(const QString &postScriptName);

// The PostScript name of a family's face, read from the font file itself (its "name"
// table); empty if the family isn't installed.
QString postScriptName(const QString &family, bool bold, bool italic);

}  // namespace FontCatalog

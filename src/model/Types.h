// Small types the document's settings are made of, shared by the model and the layout.

#pragma once

#include <QList>
#include <QString>

// How the lines of a paragraph sit between the margins (Alignment in LineBuilder.swift).
// In .tx files they are saved by the names in alignmentName().
enum class Alignment {
    Justified,        // TeX's default: every line but the last fills the measure
    RaggedRight,      // flush left, plain TeX's \raggedright
    RaggedLeft,       // flush right
    Centered,
    CenteredEqual,    // centered, with the lines made as nearly equal as can be (a headline)
};

// Small capitals (Caps in CharacterSettings.swift): none, lowercase letters as small
// capitals (LaTeX's \textsc), or every letter (for acronyms such as NASA).
enum class Caps { Normal, SmallCaps, AllSmallCaps };

// C++ idiom: `inline` functions in a header, so every file that includes it can use
// them; for short ones such as these that is simpler than a .cpp file.
inline QString alignmentName(Alignment a)
{
    switch (a) {
    case Alignment::Justified:     return "justified";
    case Alignment::RaggedRight:   return "raggedRight";
    case Alignment::RaggedLeft:    return "raggedLeft";
    case Alignment::Centered:      return "centered";
    case Alignment::CenteredEqual: return "centeredEqual";
    }
    return "justified";
}

inline QString alignmentTitle(Alignment a)
{
    switch (a) {
    case Alignment::Justified:     return "Justified";
    case Alignment::RaggedRight:   return "Ragged right (flush left)";
    case Alignment::RaggedLeft:    return "Ragged left (flush right)";
    case Alignment::Centered:      return "Centered";
    case Alignment::CenteredEqual: return "Centered, equal lines";
    }
    return {};
}

inline QList<Alignment> allAlignments()
{
    return {Alignment::Justified, Alignment::RaggedRight, Alignment::RaggedLeft,
            Alignment::Centered, Alignment::CenteredEqual};
}

// TeX and LaTeX commands typed in the text, for those who know them: \newpage,
// \bfseries, \large, \centering, \% and so on, each doing what one of TX's own
// commands does. This is the table of them: which names TX knows and what each one
// means. The page canvas reads the name as it is typed (PageCanvasTeX.cpp).
//
// A name ends as TeX ends it: at the first character that is not a letter. A space
// that ends it is used up; anything else ends it and is then typed as itself. A
// backslash and one character that is not a letter (\%, \\, "\ ") is a name too.

#pragma once

#include "engine/Units.h"
#include "model/Styles.h"

#include <QList>
#include <QString>

#include <optional>

namespace TeXCommands {

enum class Kind {
    Text,             // `text` typed in: \% gives %, \ldots gives …
    PageBreak,        // `pageBreak` before the paragraph at the insertion point
    VerticalFill,     // \vfill before it
    VerticalSpace,    // `length` before it: \smallskip, \medskip, \bigskip
    HorizontalSpace,  // a space `length` ems wide (65536 = 1em): \quad, \qquad
    Paragraph,        // \par: a new paragraph, as Return
    Contents,         // \tableofcontents
    Index,            // \printindex
    MainMatter,       // \mainmatter
    Logo,             // `text`: "TeX", "LaTeX" or "TX"
    Today,            // today's date, as LaTeX's \today writes it
    Alignment,        // `alignment` for the paragraph: \centering, \raggedright
    Font,             // `bold`, `italic`, `smallCaps` (those set) for what follows
    Emphasis,         // \em: italic, or upright in italic text
    Size,             // `sizeStep`: 0 \tiny to 9 \Huge (4 is \normalsize)
};

struct Command
{
    QString name;                        // without the backslash
    Kind kind = Kind::Text;
    QString text;
    Scaled length = 0;
    PageBreak pageBreak = PageBreak::LeaveSpace;
    ::Alignment alignment = ::Alignment::Justified;   // (:: the type, not Kind::Alignment)
    std::optional<bool> bold;
    std::optional<bool> italic;
    std::optional<bool> smallCaps;
    int sizeStep = 4;
};

// Every command TX knows, in the order the TX Shortcuts window lists them.
const QList<Command> &all();
// The command with this name (without the backslash), or nullptr.
const Command *named(const QString &name);
// True if some command's name starts with `start` (so more letters may make one).
bool isPrefix(const QString &start);

// LaTeX's size for \tiny (0) to \Huge (9) in a document set in `documentSize`: the
// standard classes' own tables at 10, 11 and 12pt, and the 10pt one in proportion
// at other sizes. \normalsize (4) is the document's size.
Scaled size(int step, Scaled documentSize);

}  // namespace TeXCommands

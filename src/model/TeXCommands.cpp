#include "model/TeXCommands.h"

#include <algorithm>
#include <cmath>

namespace TeXCommands {

namespace {

// TX's special characters (see LineBuilder.h; repeated here, since the model can't
// include the layout).
constexpr char16_t fill = 0xE000, newline = 0xE001, lineBreak = 0xE002, controlSpace = 0x2004;

Scaled points(double pt)
{
    return Scaled(std::lround(pt * kSpPerPoint));
}

// Small helpers that fill in a Command, so the table below reads one line a command.
// (In C one would write designated initializers; these do the same, plainly.)
Command text(const QString &name, const QString &text)
{
    Command c;
    c.name = name;
    c.kind = Kind::Text;
    c.text = text;
    return c;
}

Command of(const QString &name, Kind kind)
{
    Command c;
    c.name = name;
    c.kind = kind;
    return c;
}

Command pageBreak(const QString &name, PageBreak kind)
{
    Command c = of(name, Kind::PageBreak);
    c.pageBreak = kind;
    return c;
}

Command space(const QString &name, Kind kind, Scaled length)
{
    Command c = of(name, kind);
    c.length = length;
    return c;
}

Command logo(const QString &name)
{
    Command c = of(name, Kind::Logo);
    c.text = name;
    return c;
}

Command aligned(const QString &name, Alignment alignment)
{
    Command c = of(name, Kind::Alignment);
    c.alignment = alignment;
    return c;
}

Command font(const QString &name, std::optional<bool> bold, std::optional<bool> italic, std::optional<bool> smallCaps)
{
    Command c = of(name, Kind::Font);
    c.bold = bold;
    c.italic = italic;
    c.smallCaps = smallCaps;
    return c;
}

Command sized(const QString &name, int step)
{
    Command c = of(name, Kind::Size);
    c.sizeStep = step;
    return c;
}

QList<Command> makeTable()
{
    const std::optional<bool> any;            // left as it is
    return {
        // Breaks and fills.
        pageBreak("newpage", PageBreak::LeaveSpace),
        pageBreak("clearpage", PageBreak::LeaveSpace),
        pageBreak("pagebreak", PageBreak::FillPage),
        pageBreak("columnbreak", PageBreak::Column),
        text("\\", QString(QChar(newline))),
        text("newline", QString(QChar(newline))),
        text("linebreak", QString(QChar(lineBreak))),
        text("hfill", QString(QChar(fill))),
        of("vfill", Kind::VerticalFill),
        of("par", Kind::Paragraph),
        // Spaces: plain TeX's skips, and quads.
        space("smallskip", Kind::VerticalSpace, points(3)),
        space("medskip", Kind::VerticalSpace, points(6)),
        space("bigskip", Kind::VerticalSpace, points(12)),
        space("quad", Kind::HorizontalSpace, 65536),
        space("qquad", Kind::HorizontalSpace, 2 * 65536),
        text(" ", QString(QChar(controlSpace))),
        // Fonts: LaTeX's declarations, and plain TeX's older ones.
        font("bfseries", true, any, any),
        font("mdseries", false, any, any),
        font("itshape", any, true, any),
        font("upshape", any, false, false),
        font("scshape", any, any, true),
        font("normalfont", false, false, false),
        font("bf", true, false, false),
        font("it", false, true, false),
        font("sc", false, false, true),
        font("rm", false, false, false),
        of("em", Kind::Emphasis),
        sized("tiny", 0),
        sized("scriptsize", 1),
        sized("footnotesize", 2),
        sized("small", 3),
        sized("normalsize", 4),
        sized("large", 5),
        sized("Large", 6),
        sized("LARGE", 7),
        sized("huge", 8),
        sized("Huge", 9),
        // The paragraph's alignment.
        aligned("centering", Alignment::Centered),
        aligned("raggedright", Alignment::RaggedRight),
        aligned("raggedleft", Alignment::RaggedLeft),
        aligned("justifying", Alignment::Justified),
        // The book's parts.
        of("tableofcontents", Kind::Contents),
        of("printindex", Kind::Index),
        of("mainmatter", Kind::MainMatter),
        // Logos and the date.
        logo("TeX"),
        logo("LaTeX"),
        logo("TX"),
        of("today", Kind::Today),
        // Characters TeX keeps for itself, and a few others by name.
        text("%", "%"),
        text("$", "$"),
        text("&", "&"),
        text("#", "#"),
        text("_", "_"),
        text("{", "{"),
        text("}", "}"),
        text("textbackslash", "\\"),
        text("ldots", QString(QChar(0x2026))),
        text("dots", QString(QChar(0x2026))),
        text("textendash", QString(QChar(0x2013))),
        text("textemdash", QString(QChar(0x2014))),
        text("S", QString(QChar(0x00A7))),
        text("P", QString(QChar(0x00B6))),
        text("dag", QString(QChar(0x2020))),
        text("ddag", QString(QChar(0x2021))),
        text("copyright", QString(QChar(0x00A9))),
        text("pounds", QString(QChar(0x00A3))),
    };
}

}  // namespace

const QList<Command> &all()
{
    // C++ idiom: a static local is made once, the first time this runs (as a
    // dispatch_once in Objective-C), and lives until TX quits.
    static const QList<Command> table = makeTable();
    return table;
}

const Command *named(const QString &name)
{
    for (const Command &c : all())
        if (c.name == name)
            return &c;
    return nullptr;
}

bool isPrefix(const QString &start)
{
    for (const Command &c : all())
        if (c.name.startsWith(start))
            return true;
    return false;
}

Scaled size(int step, Scaled documentSize)
{
    // size10.clo, size11.clo and size12.clo: \tiny ... \Huge, in points.
    static const double ten[10] = {5, 7, 8, 9, 10, 12, 14.4, 17.28, 20.74, 24.88};
    static const double eleven[10] = {6, 8, 9, 10, 10.95, 12, 14.4, 17.28, 20.74, 24.88};
    static const double twelve[10] = {6, 8, 10, 10.95, 12, 14.4, 17.28, 20.74, 24.88, 24.88};
    step = std::clamp(step, 0, 9);
    if (documentSize == points(10))
        return points(ten[step]);
    if (documentSize == points(11) || documentSize == points(10.95))
        return points(eleven[step]);
    if (documentSize == points(12))
        return points(twelve[step]);
    return Scaled(std::lround(double(documentSize) * ten[step] / 10.0));
}

}  // namespace TeXCommands

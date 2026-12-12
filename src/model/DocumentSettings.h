// The document-wide settings, chosen in the Document Settings dialog
// (DocumentSettings.swift). Lengths in sp.

#pragma once

#include "engine/Units.h"
#include "model/HeadersFooters.h"
#include "model/Styles.h"
#include "model/Types.h"

#include <QJsonObject>
#include <QList>
#include <QString>

#include <optional>

// A page's four margins.
struct Margins
{
    Scaled top = 0, bottom = 0, left = 0, right = 0;
    Margins mirrored() const { return {top, bottom, right, left}; }   // a left page of a book
    bool operator==(const Margins &) const = default;
};

struct PageMargins            // the margins of one page that has its own (page 1 = first)
{
    int page = 1;
    Margins margins;
    bool operator==(const PageMargins &) const = default;
};

struct Columns
{
    int count = 1;
    Scaled gap = 18 * kSpPerPoint;   // 18pt, a quarter inch
    bool operator==(const Columns &) const = default;
};

struct PageColumns
{
    int page = 1;
    Columns columns;
    bool operator==(const PageColumns &) const = default;
};

struct DocumentSettings
{
    QString paperName;              // a PaperSize name, or "Custom"
    Scaled pageWidth = 0;           // the page as it is oriented (landscape swaps these)
    Scaled pageHeight = 0;
    Scaled marginTop = 0, marginBottom = 0, marginLeft = 0, marginRight = 0;
    QString fontName;               // the body font's PostScript name
    Scaled fontSize = defaultFontSize;
    Scaled lineSpacing = 0;         // \baselineskip
    bool frenchSpacing = false;
    Scaled paragraphSpacing = 0;    // \parskip
    Scaled leftIndent = 0, rightIndent = 0, firstLineIndent = 0, hangingIndent = 0;
    Alignment alignment = Alignment::Justified;
    Scaled hfuzz = 6554;            // plain TeX's \hfuzz, 0.1pt
    bool hangingPunctuation = false;
    QList<PageMargins> pageMargins;
    Columns columns;
    QList<PageColumns> pageColumns;
    QList<int> plainPages;          // pages with no header or footer
    int widowPenalty = preventPenalty;
    int clubPenalty = preventPenalty;
    int brokenPenalty = texBrokenPenalty;
    HeadersFooters headers;
    bool mirrorMargins = false;
    bool openAnyPage = false;
    QList<HeadingStyle> headings = HeadingStyle::complete({});

    bool operator==(const DocumentSettings &) const = default;   // every field the same

    static constexpr int preventPenalty = 10000;
    static constexpr int texWidowPenalty = 150;
    static constexpr int texClubPenalty = 150;
    static constexpr int texBrokenPenalty = 100;

    // New documents: TeX Gyre Termes at TeX's 10pt. (The Swift TX used Times-Roman,
    // and files from before fonts were chosen still read as Times.)
    static inline const QString defaultFontName = "TeXGyreTermes-Regular";
    static inline const QString oldDefaultFontName = "Times-Roman";
    static constexpr Scaled defaultFontSize = 10 * kSpPerPoint;
    static Scaled defaultLineSpacing(Scaled fontSize);           // 1.2 times the size, as LaTeX
    static Scaled defaultParagraphSpacing(Scaled lineSpacing);   // half the line spacing

    // First-run defaults: A4 with 25 mm margins where the metric system is used,
    // Letter with 1 inch margins elsewhere.
    static DocumentSettings standard();

    Margins margins() const { return {marginTop, marginBottom, marginLeft, marginRight}; }
    Margins margins(int page) const;
    Columns columnsOnPage(int page) const;
    Unit displayUnit() const;       // mm or in, by the system's region

    // These settings as they apply in a paragraph with its own settings.
    DocumentSettings applying(const ParagraphStyle &overrides) const;

    QJsonObject toJson() const;
    // nullopt if a required setting (paper, margins) is missing.
    static std::optional<DocumentSettings> fromJson(const QJsonObject &o);

    // The settings used last time, for a new document (QSettings: the Mac's defaults,
    // a .config file on Linux, the registry on Windows); nullopt the very first time.
    static std::optional<DocumentSettings> loadSaved();
    void save() const;
};

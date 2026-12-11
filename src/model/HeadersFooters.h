// Running heads and feet, as LaTeX's fancyhdr arranges them: a header and a footer,
// each with a left, centered and right part. "\thepage" in a part is the page's number;
// "\leftmark" and "\rightmark" are the chapter and section. (HeadersFooters.swift.)

#pragma once

#include "model/Styles.h"

#include <QJsonObject>
#include <QStringList>

#include <optional>

struct HeadersFooters
{
    // The six parts of every page (or of right pages, when two-sided), in the order
    // header left, center, right, footer left, center, right.
    QStringList parts = QStringList(6);
    int firstPage = 1;              // the first page that has them
    int firstNumber = 1;            // its number
    bool roman = false;             // roman numerals (front matter)
    CharStyles styles = CharStyles(6);   // each part's formatting; nothing = the document's
    std::optional<Scaled> headerDistance;   // header baseline above the text area (\headsep)
    std::optional<Scaled> footerDistance;   // footer baseline below it (\footskip)
    bool twoSided = false;
    QStringList leftParts = QStringList(6);  // left pages' parts, when two-sided
    CharStyles leftStyles = CharStyles(6);
    std::optional<int> mainMatterPage;      // arabic numbers from this page on, from...
    int mainMatterNumber = 1;               // ... this number

    bool operator==(const HeadersFooters &) const = default;

    static inline const QString pageNumberMark = "\\thepage";
    static inline const QString leftMark = "\\leftmark";
    static inline const QString rightMark = "\\rightmark";

    bool isLeftPage(int index) const { return twoSided && index % 2 == 1; }   // index 0 = first page
    QStringList partsOnPage(int index) const { return isLeftPage(index) ? leftParts : parts; }
    CharStyle style(int part, int index) const;
    bool isEmpty() const;
    bool shows(int index) const { return !isEmpty() && index + 1 >= firstPage; }
    QString pageNumber(int index) const;
    // A part's text on page `index`, with the page number and marks put in.
    QString text(const QString &part, int index, const QString &left = QString(),
                 const QString &right = QString()) const;

    static QString romanNumeral(int number);

    QJsonObject toJson() const;
    static HeadersFooters fromJson(const QJsonObject &o);
};

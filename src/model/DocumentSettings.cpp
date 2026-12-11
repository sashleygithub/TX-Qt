#include "model/DocumentSettings.h"

#include "model/Json.h"
#include "model/PaperSize.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QSettings>

#include <cmath>

Scaled DocumentSettings::defaultLineSpacing(Scaled fontSize)
{
    return Scaled(std::llround(fontSize * 1.2));
}

Scaled DocumentSettings::defaultParagraphSpacing(Scaled lineSpacing)
{
    return lineSpacing / 2;
}

DocumentSettings DocumentSettings::standard()
{
    DocumentSettings s;
    const bool metric = QLocale().measurementSystem() == QLocale::MetricSystem;
    const PaperSize paper = *PaperSize::named(metric ? "A4" : "Letter");
    const Scaled m = metric ? Length::toSp(25, Unit::mm) : Length::toSp(1, Unit::in);
    s.paperName = paper.name;
    s.pageWidth = paper.width;
    s.pageHeight = paper.height;
    s.marginTop = s.marginBottom = s.marginLeft = s.marginRight = m;
    s.fontName = defaultFontName;
    s.fontSize = defaultFontSize;
    s.lineSpacing = defaultLineSpacing(s.fontSize);
    s.paragraphSpacing = defaultParagraphSpacing(s.lineSpacing);
    return s;
}

Margins DocumentSettings::margins(int page) const
{
    for (const PageMargins &own : pageMargins)
        if (own.page == page)
            return own.margins;
    return margins();
}

Columns DocumentSettings::columnsOnPage(int page) const
{
    for (const PageColumns &own : pageColumns)
        if (own.page == page)
            return own.columns;
    return columns;
}

Unit DocumentSettings::displayUnit() const
{
    return QLocale().measurementSystem() == QLocale::MetricSystem ? Unit::mm : Unit::in;
}

DocumentSettings DocumentSettings::applying(const ParagraphStyle &overrides) const
{
    if (!overrides)
        return *this;
    const ParagraphOverrides &o = *overrides;
    DocumentSettings s = *this;      // a copy: structs copy, as in C and Swift
    // C++ idiom: value_or gives the optional's value, or the one given when it has none.
    s.fontName = o.fontName.value_or(s.fontName);
    s.fontSize = o.fontSize.value_or(s.fontSize);
    s.lineSpacing = o.lineSpacing.value_or(s.lineSpacing);
    s.paragraphSpacing = o.paragraphSpacing.value_or(s.paragraphSpacing);
    s.frenchSpacing = o.frenchSpacing.value_or(s.frenchSpacing);
    s.leftIndent = o.leftIndent.value_or(s.leftIndent);
    s.rightIndent = o.rightIndent.value_or(s.rightIndent);
    s.firstLineIndent = o.firstLineIndent.value_or(s.firstLineIndent);
    s.hangingIndent = o.hangingIndent.value_or(s.hangingIndent);
    s.alignment = o.alignment.value_or(s.alignment);
    s.hfuzz = o.hfuzz.value_or(s.hfuzz);
    return s;
}

namespace {

QJsonObject marginsToJson(const Margins &m)
{
    return {{"top", m.top}, {"bottom", m.bottom}, {"left", m.left}, {"right", m.right}};
}

Margins marginsFromJson(const QJsonObject &o)
{
    return {Json::integer(o, "top").value_or(0), Json::integer(o, "bottom").value_or(0),
            Json::integer(o, "left").value_or(0), Json::integer(o, "right").value_or(0)};
}

QJsonObject columnsToJson(const Columns &c)
{
    return {{"count", c.count}, {"gap", c.gap}};
}

Columns columnsFromJson(const QJsonObject &o)
{
    Columns c;
    c.count = Json::integer(o, "count").value_or(1);
    c.gap = Json::integer(o, "gap").value_or(c.gap);
    return c;
}

}  // namespace

QJsonObject DocumentSettings::toJson() const
{
    QJsonObject o;
    o.insert("paperName", paperName);
    o.insert("pageWidth", pageWidth);
    o.insert("pageHeight", pageHeight);
    o.insert("marginTop", marginTop);
    o.insert("marginBottom", marginBottom);
    o.insert("marginLeft", marginLeft);
    o.insert("marginRight", marginRight);
    o.insert("fontName", fontName);
    o.insert("fontSize", fontSize);
    o.insert("baselineSkip", lineSpacing);         // the Swift TX's key names
    o.insert("frenchSpacing", frenchSpacing);
    o.insert("parSkip", paragraphSpacing);
    o.insert("leftIndent", leftIndent);
    o.insert("rightIndent", rightIndent);
    o.insert("firstLineIndent", firstLineIndent);
    o.insert("hangingIndent", hangingIndent);
    o.insert("alignment", alignmentName(alignment));
    o.insert("hfuzz", hfuzz);
    o.insert("hangingPunctuation", hangingPunctuation);
    QJsonArray pm;
    for (const PageMargins &p : pageMargins)
        pm.append(QJsonObject{{"page", p.page}, {"margins", marginsToJson(p.margins)}});
    o.insert("pageMargins", pm);
    o.insert("columns", columnsToJson(columns));
    QJsonArray pc;
    for (const PageColumns &p : pageColumns)
        pc.append(QJsonObject{{"page", p.page}, {"columns", columnsToJson(p.columns)}});
    o.insert("pageColumns", pc);
    QJsonArray plain;
    for (int page : plainPages)
        plain.append(page);
    o.insert("plainPages", plain);
    o.insert("widowPenalty", widowPenalty);
    o.insert("clubPenalty", clubPenalty);
    o.insert("brokenPenalty", brokenPenalty);
    o.insert("headers", headers.toJson());
    o.insert("mirrorMargins", mirrorMargins);
    o.insert("openAnyPage", openAnyPage);
    QJsonArray h;
    for (const HeadingStyle &style : headings)
        h.append(style.toJson());
    o.insert("headings", h);
    return o;
}

std::optional<DocumentSettings> DocumentSettings::fromJson(const QJsonObject &o)
{
    // The paper and margins must be there; everything else came later, so an older
    // file may lack it and gets the default.
    const auto paperName = Json::string(o, "paperName");
    const auto pageWidth = Json::integer(o, "pageWidth");
    const auto pageHeight = Json::integer(o, "pageHeight");
    const auto top = Json::integer(o, "marginTop");
    const auto bottom = Json::integer(o, "marginBottom");
    const auto left = Json::integer(o, "marginLeft");
    const auto right = Json::integer(o, "marginRight");
    if (!paperName || !pageWidth || !pageHeight || !top || !bottom || !left || !right)
        return std::nullopt;

    DocumentSettings s;
    s.paperName = *paperName;
    s.pageWidth = *pageWidth;
    s.pageHeight = *pageHeight;
    s.marginTop = *top;
    s.marginBottom = *bottom;
    s.marginLeft = *left;
    s.marginRight = *right;
    s.fontName = Json::string(o, "fontName").value_or(oldDefaultFontName);
    s.fontSize = Json::integer(o, "fontSize").value_or(defaultFontSize);
    s.lineSpacing = Json::integer(o, "baselineSkip").value_or(defaultLineSpacing(s.fontSize));
    s.frenchSpacing = Json::boolean(o, "frenchSpacing").value_or(false);
    s.paragraphSpacing = Json::integer(o, "parSkip").value_or(defaultParagraphSpacing(s.lineSpacing));
    s.leftIndent = Json::integer(o, "leftIndent").value_or(0);
    s.rightIndent = Json::integer(o, "rightIndent").value_or(0);
    s.firstLineIndent = Json::integer(o, "firstLineIndent").value_or(0);
    s.hangingIndent = Json::integer(o, "hangingIndent").value_or(0);
    // Files from before alignment was a setting were ragged right.
    s.alignment = Alignment::RaggedRight;
    if (auto name = Json::string(o, "alignment"))
        s.alignment = alignmentFromName(*name).value_or(Alignment::RaggedRight);
    s.hfuzz = Json::integer(o, "hfuzz").value_or(6554);
    s.hangingPunctuation = Json::boolean(o, "hangingPunctuation").value_or(false);
    for (const QJsonValue &v : o.value("pageMargins").toArray())
        s.pageMargins.append(PageMargins{Json::integer(v.toObject(), "page").value_or(1),
                              marginsFromJson(v.toObject().value("margins").toObject())});
    if (o.value("columns").isObject())
        s.columns = columnsFromJson(o.value("columns").toObject());
    for (const QJsonValue &v : o.value("pageColumns").toArray())
        s.pageColumns.append(PageColumns{Json::integer(v.toObject(), "page").value_or(1),
                              columnsFromJson(v.toObject().value("columns").toObject())});
    for (const QJsonValue &v : o.value("plainPages").toArray())
        s.plainPages.append(int(v.toInteger()));
    s.widowPenalty = Json::integer(o, "widowPenalty").value_or(preventPenalty);
    s.clubPenalty = Json::integer(o, "clubPenalty").value_or(preventPenalty);
    s.brokenPenalty = Json::integer(o, "brokenPenalty").value_or(texBrokenPenalty);
    s.headers = HeadersFooters::fromJson(o.value("headers").toObject());
    s.mirrorMargins = Json::boolean(o, "mirrorMargins").value_or(false);
    s.openAnyPage = Json::boolean(o, "openAnyPage").value_or(false);
    QList<HeadingStyle> headings;
    for (const QJsonValue &v : o.value("headings").toArray())
        headings.append(HeadingStyle::fromJson(v.toObject()));
    s.headings = HeadingStyle::complete(headings);
    return s;
}

std::optional<DocumentSettings> DocumentSettings::loadSaved()
{
    const QByteArray data = QSettings().value("documentSettings").toByteArray();
    if (data.isEmpty())
        return std::nullopt;
    const QJsonDocument json = QJsonDocument::fromJson(data);
    std::optional<DocumentSettings> saved = fromJson(json.object());
    if (!saved)
        return std::nullopt;
    if (!json.object().contains("alignment"))
        saved->alignment = Alignment::Justified;   // remembered before alignment existed
    // A new document's pages all have the same margins, and no other document's heads.
    saved->pageMargins.clear();
    saved->pageColumns.clear();
    saved->plainPages.clear();
    saved->headers = HeadersFooters();
    return saved;
}

void DocumentSettings::save() const
{
    QSettings().setValue("documentSettings", QJsonDocument(toJson()).toJson(QJsonDocument::Compact));
}

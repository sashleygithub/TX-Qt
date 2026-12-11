#include "model/TXFile.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QObject>

QByteArray TXFile::toBytes() const
{
    QJsonObject o;
    o.insert("format", "TX");
    o.insert("version", 1);
    o.insert("settings", settings.toJson());
    o.insert("text", text);
    // Only a document with some paragraph or character settings writes them.
    bool anyParagraph = false;
    for (const ParagraphStyle &p : paragraphs)
        anyParagraph = anyParagraph || p.has_value();
    if (anyParagraph) {
        QJsonArray list;
        for (const ParagraphStyle &p : paragraphs)
            list.append(p ? QJsonValue(p->toJson()) : QJsonValue(QJsonValue::Null));
        o.insert("paragraphs", list);
    }
    bool anyStyle = false;
    for (const CharStyle &s : styles)
        anyStyle = anyStyle || s.has_value();
    if (anyStyle) {
        QJsonArray runs;
        for (const StyleRun &run : StyleRuns::fromStyles(styles, text)) {
            QJsonObject r{{"length", run.length}};
            if (run.style)
                r.insert("style", run.style->toJson());
            runs.append(r);
        }
        o.insert("styles", runs);
    }
    // QJsonObject keeps its keys sorted, so the file is the same each time it is saved.
    return QJsonDocument(o).toJson(QJsonDocument::Indented);
}

std::optional<TXFile> TXFile::fromBytes(const QByteArray &bytes, QString *error)
{
    // C++ idiom: a lambda that sets *error (if the caller asked for it) and gives nullopt.
    auto fail = [error](const QString &why) -> std::optional<TXFile> {
        if (error)
            *error = why;
        return std::nullopt;
    };
    QJsonParseError parseError;
    const QJsonDocument json = QJsonDocument::fromJson(bytes, &parseError);
    if (json.isNull() || !json.isObject())
        return fail(QObject::tr("This is not a TX document (%1).").arg(parseError.errorString()));
    const QJsonObject o = json.object();
    if (o.value("format").toString() != "TX" || !o.value("version").isDouble())
        return fail(QObject::tr("This is not a TX document."));
    if (o.value("version").toInt() > 1)
        return fail(QObject::tr("This document was made by a newer version of TX."));
    std::optional<DocumentSettings> settings = DocumentSettings::fromJson(o.value("settings").toObject());
    if (!settings)
        return fail(QObject::tr("This TX document is damaged: its settings can't be read."));

    TXFile file;
    file.settings = *settings;
    file.text = o.value("text").toString();          // an older file without text starts empty
    for (const QJsonValue &v : o.value("paragraphs").toArray()) {
        if (v.isObject())
            file.paragraphs.append(ParagraphOverrides::fromJson(v.toObject()));
        else
            file.paragraphs.append(std::nullopt);
    }
    QList<StyleRun> runs;
    for (const QJsonValue &v : o.value("styles").toArray()) {
        const QJsonObject r = v.toObject();
        runs.append({r.value("length").toInt(), StyleRuns::styleFromJson(r.value("style"))});
    }
    file.styles = StyleRuns::toStyles(runs, file.text);
    return file;
}

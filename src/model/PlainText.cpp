#include "model/PlainText.h"

#include <QStringDecoder>

namespace PlainText {

namespace {
// TX's special characters (see LineBuilder.h; the model can't include the layout).
constexpr char16_t fill = 0xE000, newline = 0xE001, lineBreak = 0xE002, hbox = 0xE003, indexMark = 0xE004,
                   footnoteMark = 0xE005, marginMark = 0xE006;
}  // namespace

QString fromText(const QString &text)
{
    QString plain;
    plain.reserve(text.size() + 1);
    for (QChar c : text) {
        switch (c.unicode()) {
        case fill:         plain += '\t'; break;
        case newline:
        case lineBreak:    plain += QChar(0x2028); break;
        case hbox:         plain += ' '; break;
        case indexMark:
        case footnoteMark:
        case marginMark:   break;                 // their notes aren't in the text
        default:           plain += c;
        }
    }
    return plain.isEmpty() ? plain : plain + '\n';
}

QString read(const QByteArray &bytes)
{
    // QStringDecoder::decoderForHtml isn't wanted here: it looks for <meta> tags. A
    // byte-order mark says UTF-16 (or UTF-8); otherwise UTF-8 if the bytes are valid
    // UTF-8, else Latin-1.
    QString text;
    if (std::optional<QStringConverter::Encoding> bom = QStringConverter::encodingForData(bytes); bom) {
        QStringDecoder decoder(*bom);
        text = decoder.decode(bytes);
    } else {
        QStringDecoder utf8(QStringConverter::Utf8, QStringConverter::Flag::Stateless);   // a cut-off letter at the end is an error too
        text = utf8.decode(bytes);
        if (utf8.hasError())
            text = QString::fromLatin1(bytes);
    }
    if (text.startsWith(QChar(0xFEFF)))
        text.remove(0, 1);
    text.replace("\r\n", "\n");
    text.replace('\r', '\n');
    text.replace(QChar(0x2028), '\n');
    text.replace(QChar(0x2029), '\n');
    if (text.endsWith('\n'))
        text.chop(1);
    return text;
}

TXFile document(const QString &text, DocumentSettings settings)
{
    settings.fontName = "CourierNewPSMT";            // Courier New's PostScript name
    settings.fontSize = 12 * kSpPerPoint;
    settings.lineSpacing = DocumentSettings::defaultLineSpacing(settings.fontSize);
    settings.paragraphSpacing = 0;
    settings.alignment = Alignment::RaggedRight;
    settings.frenchSpacing = true;
    settings.leftIndent = settings.rightIndent = settings.firstLineIndent = settings.hangingIndent = 0;
    settings.hangingPunctuation = false;
    TXFile file;
    file.settings = settings;
    file.text = text;
    return file;
}

}  // namespace PlainText

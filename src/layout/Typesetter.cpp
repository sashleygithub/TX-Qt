#include "layout/Typesetter.h"

#include "layout/FontCatalog.h"

LineBuilderPtr Typesetter::builder(const QString &fontName, Scaled size, bool frenchSpacing,
                                   bool hangingPunctuation, const CharacterOverrides *style)
{
    FontSpec spec;
    const FontFace face = FontCatalog::resolve(fontName);
    spec.family = face.family;
    spec.size = size;
    spec.bold = face.bold;
    spec.italic = face.italic;
    spec.frenchSpacing = frenchSpacing;
    spec.hangingPunctuation = hangingPunctuation;
    if (style) {
        // A character's own bold or italic: the same family, bold or not.
        spec.bold = style->bold.value_or(spec.bold);
        spec.italic = style->italic.value_or(spec.italic);
        spec.caps = style->caps.value_or(Caps::Normal);
        spec.underline = style->underline.value_or(false);
        spec.strikethrough = style->strikethrough.value_or(false);
        spec.boxWidth = style->boxWidth.value_or(0);
        // \raise and \kern are kept in ems of the type: 65536 is one em.
        spec.raise = Scaled(qint64(style->raise.value_or(0)) * size / 65536);
        spec.kern = Scaled(qint64(style->kern.value_or(0)) * size / 65536);
    }
    if (face.substituted) {
        const QString note = fontName + " → " + face.family;
        if (!m_substitutions.contains(note))
            m_substitutions.append(note);
    }

    // QString::arg fills in %1, %2... as printf fills in %d.
    const QString key = QString("%1 %2 %3 %4 %5 %6 %7 %8 %9")
                            .arg(spec.family).arg(spec.size).arg(spec.bold).arg(spec.italic)
                            .arg(spec.frenchSpacing).arg(spec.hangingPunctuation).arg(int(spec.caps))
                            .arg(spec.underline).arg(spec.strikethrough)
                        + QString(" %1 %2 %3").arg(spec.boxWidth).arg(spec.raise).arg(spec.kern);
    LineBuilderPtr &found = m_builders[key];      // a reference into the table: setting it sets the entry
    if (!found)
        found = std::make_shared<const LineBuilder>(spec);
    return found;
}

QList<LineBuilderPtr> Typesetter::fonts(const DocumentSettings &paragraph, const CharStyles &styles,
                                        qsizetype start, qsizetype length)
{
    // The builder for each character with settings of its own, nullptr for the
    // others; or an empty list when none has, which is most paragraphs.
    QList<LineBuilderPtr> result;
    bool any = false;
    for (qsizetype i = start; i < start + length && i < styles.size(); ++i) {
        const CharStyle &style = styles[i];
        if (!style || style->isEmpty()) {
            result.append(nullptr);
            continue;
        }
        any = true;
        result.append(builder(style->fontName.value_or(paragraph.fontName), style->fontSize.value_or(paragraph.fontSize),
                              paragraph.frenchSpacing, paragraph.hangingPunctuation, &*style));
    }
    if (!any)
        result.clear();
    return result;
}

void Typesetter::setFile(const TXFile &file)
{
    m_lines.clear();
    m_substitutions.clear();
    const DocumentSettings &document = file.settings;
    const Scaled hsize = document.pageWidth - document.marginLeft - document.marginRight;

    Scaled baseline = 0;
    qsizetype start = 0;                // where the paragraph starts in the text
    const QStringList paragraphs = file.text.split('\n');
    for (int index = 0; index < paragraphs.size(); ++index) {
        const QString &text = paragraphs[index];
        const ParagraphStyle own = index < file.paragraphs.size() ? file.paragraphs[index] : std::nullopt;
        const DocumentSettings settings = document.applying(own);     // the document's, with the paragraph's on top

        LineBuilderPtr paragraphBuilder = builder(settings.fontName, settings.fontSize, settings.frenchSpacing,
                                                  settings.hangingPunctuation);
        LineBuilder::BreakOptions options;
        options.indents.left = settings.leftIndent;
        options.indents.right = settings.rightIndent;
        options.indents.firstLine = settings.firstLineIndent;
        options.indents.hanging = settings.hangingIndent;
        options.alignment = settings.alignment;
        options.fonts = fonts(settings, file.styles, start, text.size());
        options.hyphenate = !(own && own->heading);      // headings are never hyphenated

        if (index > 0)
            baseline += settings.paragraphSpacing;
        for (const BuiltLine &line : paragraphBuilder->breakLines(text, hsize, options)) {
            baseline += settings.lineSpacing;
            m_lines.append({line, baseline, index, paragraphBuilder});
        }
        start += text.size() + 1;       // and the "\n"
    }
}

// One paragraph's own settings (ParagraphSettingsController in the Swift TX), opened
// from the paragraph's round button in the left margin or Format > Paragraph Settings….
//
// Each box shows the value in force for the paragraph: in bold once the paragraph has
// a value of its own, in plain type while it follows Document Settings. Typing or
// choosing a value gives the paragraph its own; emptying a box goes back to the
// document's. Every change shows on the page at once (the `changed` signal); OK keeps
// them, Cancel puts the paragraph back as it was.

#pragma once

#include "layout/LineBuilder.h"
#include "model/DocumentSettings.h"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;

class ParagraphSettingsDialog : public QDialog
{
    Q_OBJECT

public:
    // `paragraphText` and `hsize` (the width of its column) are for the warning about
    // indents that leave too little room for the paragraph's words.
    ParagraphSettingsDialog(const DocumentSettings &document, const ParagraphStyle &overrides,
                            const QString &paragraphText, Scaled hsize, QWidget *parent = nullptr);

    // The paragraph's settings now: nothing if it has none of its own.
    ParagraphStyle style() const;

signals:
    void changed(const ParagraphStyle &style);

public slots:
    void accept() override;            // OK: keep any value being typed
    void reject() override;            // Cancel or Escape: back as it was

private:
    void build();
    void refresh();                    // the settings into the controls
    void readBoxes();                  // the boxes into the settings
    void apply();                      // refresh, and tell the window
    void checkIndents(const Indents *typed = nullptr);
    Indents typedIndents() const;
    void setFontSize(std::optional<Scaled> size);
    void chooseFont();
    void useDocumentSettings();
    void restoreDefaults();
    DocumentSettings effective() const;

    // A box shows the paragraph's own value (bold) or the document's (plain).
    void showValue(QLineEdit *box, std::optional<Scaled> own, Scaled documentValue);
    // What a box says, as a value of the paragraph's own: nothing (the document's) if it
    // is empty or equal to the document's; `bad` set if it isn't a usable value.
    std::optional<Scaled> read(QLineEdit *box, std::optional<Scaled> own, Scaled documentValue,
                               bool isIndent, bool mayBeZero, bool &bad) const;

    const DocumentSettings m_document;
    ParagraphOverrides m_overrides;
    const ParagraphOverrides m_original;
    QString m_text;
    Scaled m_hsize;
    QList<Scaled> m_lineSpacingChoices, m_spaceAboveChoices;
    bool m_refreshing = false;
    bool m_closing = false;

    QComboBox *m_level = nullptr;
    QCheckBox *m_unnumbered = nullptr;
    QLabel *m_fontName = nullptr;
    QComboBox *m_fontSize = nullptr, *m_lineSpacing = nullptr, *m_spaceAbove = nullptr;
    QComboBox *m_alignment = nullptr;
    QLineEdit *m_leftIndent = nullptr, *m_rightIndent = nullptr;
    QLineEdit *m_firstLineIndent = nullptr, *m_hangingIndent = nullptr;
    QComboBox *m_sentences = nullptr;
    QLineEdit *m_hfuzz = nullptr;
    QComboBox *m_pageBreak = nullptr;
    QComboBox *m_dropCap = nullptr;
    QLabel *m_warning = nullptr;
    QPushButton *m_reset = nullptr;
};

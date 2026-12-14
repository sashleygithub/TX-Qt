// Document > Document Settings… (⌘⇧, on the Mac, Ctrl+Shift+, elsewhere): the paper,
// margins, columns, body font, line spacing, alignment, indents and the rules for
// breaking pages (SettingsSheetController.swift in the Swift TX).
//
// The dialog works on its own copy of the settings; the window applies them, as one
// change that Undo can take back, only when OK is pressed.

#pragma once

#include "ui/DialogParts.h"

#include "layout/LineBuilder.h"
#include "model/DocumentSettings.h"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;

class DocumentSettingsDialog : public QDialog
{
    Q_OBJECT

public:
    // `text` is the document's text, for the warning about indents that leave too
    // little room for its widest words.
    DocumentSettingsDialog(const DocumentSettings &settings, const QString &text,
                           QWidget *parent = nullptr);

    const DocumentSettings &settings() const { return m_settings; }

    // A message if the settings make no sense (the page smaller than its margins),
    // or an empty string if they are fine.
    static QString problem(const DocumentSettings &settings);

public slots:
    void accept() override;            // OK: check the settings first

private:
    // The six lengths shown in the region's unit (mm or in).
    enum Field { Width, Height, Top, Bottom, Left, Right, FieldCount };

    void build();
    void loadControls();               // the settings into the controls
    void refreshFields();              // the lengths into the boxes
    void commitAllFields();            // the boxes into the settings
    // Red indents, with a note, when they leave lines too narrow for some of the
    // document's words. `typed` holds indents being typed but not yet entered.
    void checkIndents(const Indents *typed = nullptr);
    Indents typedIndents() const;
    void selectPaper(const QString &name);
    void paperChanged();
    void orientationChanged();
    void setFontSize(Scaled size);
    void setLineSpacing(Scaled spacing);
    void chooseFont();
    void restoreDefaults();
    // Best Line Length: the left and right margins for about 66 characters a line.
    void bestLineLength();
    Scaled averageCharacter();         // in the body font, measured once for each font
    void showLineLength();             // "About 66 characters a line"

    DocumentSettings m_settings;
    QString m_text;
    QString m_measuredFont;            // the font m_widest was measured in
    Scaled m_widestAny = 0, m_widestFirst = 0;
    QString m_averagedFont;            // the font m_average was measured in
    Scaled m_average = 0;
    QList<Scaled> m_lineSpacingChoices, m_paragraphSpacingChoices;

    QComboBox *m_paper = nullptr;
    DialogParts::RadioChoice *m_orientation = nullptr;
    QLineEdit *m_fields[FieldCount] = {};   // a C array of pointers, as in C
    QLabel *m_units[FieldCount] = {};
    QCheckBox *m_mirror = nullptr;
    QCheckBox *m_openRight = nullptr;
    QComboBox *m_columns = nullptr;
    QLineEdit *m_columnGap = nullptr;
    QLabel *m_fontName = nullptr;
    QComboBox *m_fontSize = nullptr;
    QComboBox *m_lineSpacing = nullptr;
    QComboBox *m_paragraphSpacing = nullptr;
    QComboBox *m_alignment = nullptr;
    QLineEdit *m_leftIndent = nullptr, *m_rightIndent = nullptr;
    QLineEdit *m_firstLineIndent = nullptr, *m_hangingIndent = nullptr;
    QCheckBox *m_frenchSpacing = nullptr;
    QCheckBox *m_hangingPunctuation = nullptr;
    QComboBox *m_widows = nullptr, *m_orphans = nullptr, *m_hyphens = nullptr;
    QLineEdit *m_hfuzz = nullptr;
    QLabel *m_lineLength = nullptr;
    QLabel *m_indentWarning = nullptr;
    QLabel *m_error = nullptr;
    bool m_refreshing = false;         // true while the boxes are being filled in
};

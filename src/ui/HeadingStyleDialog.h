// Format > Style > Edit Style…: the look of one heading level or section level, for
// the whole document (HeadingsController in Headings.swift): its type (Format…, the
// Character Settings dialog), alignment, space above and below, and for a section
// whether it is numbered. Body Text's style is Document Settings.

#pragma once

#include "model/Styles.h"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;

class HeadingStyleDialog : public QDialog
{
    Q_OBJECT

public:
    // `level` is 1 to 7 (Heading 1 ... Subsubsection); `fontName`, `fontSize` and
    // `lineSpacing` are the document's.
    HeadingStyleDialog(const QList<HeadingStyle> &headings, int level, const QString &fontName,
                       Scaled fontSize, Scaled lineSpacing, QWidget *parent = nullptr);

    const QList<HeadingStyle> &headings() const { return m_headings; }

public slots:
    void accept() override;

private:
    void showValues();
    void showType();
    void showAutomatic();              // TX's spaces, shown in the empty boxes
    void format();
    void change(const std::function<void(CharacterOverrides &)> &body);
    QString fontName() const;          // the PostScript name of the level's face
    Scaled fontSize() const;

    QList<HeadingStyle> m_headings;
    const int m_i;                     // the level, less 1
    const QString m_documentFont;
    const Scaled m_documentSize;
    const Scaled m_documentSpacing;
    QLabel *m_type = nullptr;
    QComboBox *m_alignment = nullptr;
    QLineEdit *m_above = nullptr, *m_below = nullptr;
    QCheckBox *m_numbered = nullptr;
};

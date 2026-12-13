// Character Settings (Format > Character Settings…, ⌥⌘T on the Mac, Ctrl+Alt+T
// elsewhere): the font, size, style, capitals and lines of the selected characters, or
// of what is typed next (CharacterSettingsController in the Swift TX). The same dialog
// will serve the heading styles and the headers and footers.
//
// Every change shows at once. The dialog doesn't change the text itself: it asks, with
// its signals, and then reads back what the characters are now (`now`), since a change
// to many characters may leave them different from what was asked (the first one shows).

#pragma once

#include "engine/Units.h"
#include "model/Types.h"
#include "ui/DialogParts.h"

#include <QDialog>

#include <functional>
#include <optional>

class QCheckBox;
class QComboBox;
class QLabel;
class QSpinBox;

// What the first selected character (or the typing) is, for the dialog to show.
struct CharacterInfo
{
    QString fontName;            // the PostScript name of the face it is set in
    Scaled size = 10 * kSpPerPoint;
    bool ownName = false;        // its own font, or the paragraph's
    bool ownSize = false;
    bool bold = false, italic = false;
    Caps caps = Caps::Normal;
    bool underline = false, strikethrough = false;
    int kerning = -1;            // TX's kerning, 0 to 100; -1: the font's own
};

class CharacterSettingsDialog : public QDialog
{
    Q_OBJECT

public:
    // `title` heads the dialog ("Selected Characters"); `basis` is what values that
    // aren't the characters' own come from ("paragraph").
    // C++ idiom: std::function<CharacterInfo()> holds any function, or lambda, that
    // takes nothing and returns a CharacterInfo: like a block in Objective-C.
    CharacterSettingsDialog(const QString &title, const QString &basis,
                            std::function<CharacterInfo()> now, QWidget *parent = nullptr);

signals:
    // A new font (its PostScript name) and/or size: nothing leaves that one alone.
    void fontChanged(const std::optional<QString> &name, std::optional<Scaled> size);
    void styleChanged(bool bold, bool italic);
    void decorationsChanged(Caps caps, bool underline, bool strikethrough);
    void removeRequested();              // back to the paragraph's settings
    void kerningChanged(int percent);    // 0 to 100, or -1 for the font's own

public:
    // The Kerning row shows only where something listens to kerningChanged.
    void setKerningShown(bool shown);

public slots:
    void accept() override;
    void reject() override;              // the window puts the characters back

private:
    void refresh();
    void sizeTyped();
    void chooseFont();
    void decorations();

    std::function<CharacterInfo()> m_now;
    CharacterInfo m_info;
    bool m_closing = false;
    QLabel *m_fontName = nullptr;
    QComboBox *m_fontSize = nullptr;
    QComboBox *m_style = nullptr;
    QComboBox *m_caps = nullptr;
    QCheckBox *m_underline = nullptr;
    QCheckBox *m_strikethrough = nullptr;
    QLabel *m_kerningLabel = nullptr;
    DialogParts::RadioChoice *m_kerningKind = nullptr;   // Font's own, or Percentage
    QSpinBox *m_kerning = nullptr;        // the percentage, shown only for Percentage
    bool m_kerningShown = false;
    static constexpr int kStartingPercent = 25;   // when Percentage is first chosen
};

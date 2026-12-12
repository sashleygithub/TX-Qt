// Format > Hyphenation…: the word at the insertion point, large, with its hyphens.
// Click between two letters to put a hyphen there or take it away. Save adds the word
// to TX's list of exceptions (as TeX's \hyphenation does), which every document uses;
// "Use TeX's Hyphenation" takes it off the list again. A word saved with no hyphens is
// never hyphenated. (HyphenationPanel.swift.)

#pragma once

#include <QDialog>
#include <QSet>

class Hyphenator;
class QLabel;
class QPushButton;

// The word, drawn large, with a hyphen wherever it may break. Places nearer the ends
// than TeX allows (\lefthyphenmin, \righthyphenmin) can't be chosen: TeX would ignore a
// hyphen there even in an exception.
class HyphenPicker : public QWidget
{
    Q_OBJECT

public:
    HyphenPicker(const QString &word, const QList<int> &places, QWidget *parent = nullptr);
    QList<int> places() const;                // sorted
    void toggle(int place);                   // a hyphen put in or taken out (if allowed)
    QSize sizeHint() const override;

signals:
    void changed();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

private:
    QList<double> letterStarts() const;
    double gapCenter(int place) const;        // the middle of the gap after `place` letters
    bool allowed(int place) const;

    QString m_word;
    QSet<int> m_places;
    QFont m_font;
};

class HyphenationDialog : public QDialog
{
    Q_OBJECT

public:
    HyphenationDialog(const QString &word, Hyphenator &hyphenator, QWidget *parent = nullptr);
    HyphenPicker *picker() const { return m_picker; }

    // Save (accept) or Use TeX's Hyphenation: the list of exceptions changed.
    void save();
    void useTeX();

private:
    void refresh();

    QString m_word;
    Hyphenator &m_hyphenator;
    HyphenPicker *m_picker;
    QLabel *m_spelled;
    QLabel *m_tex;
    QPushButton *m_reset;
};

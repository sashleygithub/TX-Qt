// TeX's hyphenation: where a word may be broken, found exactly as TeX finds it
// (tex.web parts 40-43, sections 891-965), from plain TeX's hyphen.tex: Liang's
// patterns and Knuth's exceptions. (Hyphenation.swift in the Swift TX.)
//
// A pattern such as "1tion" or "o2n" puts digits between letters: odd wants a hyphen
// there, even forbids one, and the largest digit at each place wins. TeX keeps the
// patterns in a packed trie; TX keeps them in a hash table, which gives the same answers.
// Exceptions (TeX's \hyphenation) win over the patterns; the user's own list wins over
// Knuth's. As in plain TeX, never closer to the ends than 2 letters from the start
// (\lefthyphenmin) and 3 from the end (\righthyphenmin).
//
// Places are counted in UTF-16 units, which for the languages hyphen.tex covers is
// the same as counting letters.

#pragma once

#include <QHash>
#include <QList>
#include <QString>

#include <optional>

class Hyphenator
{
public:
    // `texSource`: the text of hyphen.tex. `userFile`: the user's own exceptions, one
    // word per line with hyphens ("ta-ble"); empty for none.
    explicit Hyphenator(const QString &texSource, const QString &userFile = QString());

    // The one Hyphenator the program uses, made on first use from the copy of
    // hyphen.tex built into TX and the user's file (see userExceptionsPath).
    static Hyphenator &shared();      // `&`: returns a reference to it, never a copy
    static QString bundledSource();   // TX's copy of hyphen.tex
    static QString userExceptionsPath();

    static constexpr int leftHyphenMin = 2;
    static constexpr int rightHyphenMin = 3;

    bool hasPatterns() const { return !m_patterns.isEmpty(); }

    // Where `word` (letters only) may be broken: the number of letters before each
    // possible hyphen, in order. "hyphenation" gives {2, 6}: hy-phen-ation.
    QList<int> hyphens(const QString &word);

    // Make `word` break only after the letters counted in `places` (empty: never), in
    // every document, and save the list. std::nullopt gives it back to TeX's rules.
    void setException(const QString &word, const std::optional<QList<int>> &places);
    const QHash<QString, QList<int>> &userExceptions() const { return m_userExceptions; }

    // TeX's lc_code: each letter in lowercase, one character for one.
    static QString lowercased(const QString &word);
    // The word as \hyphenation writes it: "ta-ble".
    static QString spelled(const QString &word, const QList<int> &places);

private:
    void read(const QString &source, bool userList);
    void addPattern(const QString &pattern);
    void addException(const QString &entry, bool user);
    void save() const;

    QHash<QString, QByteArray> m_patterns;     // "tion" -> {1, 0, 0, 0, 0}
    int m_longestPattern = 0;
    QHash<QString, QList<int>> m_texExceptions;
    QHash<QString, QList<int>> m_userExceptions;
    QString m_userFile;
    QHash<QString, QList<int>> m_cache;
};

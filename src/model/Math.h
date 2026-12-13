// TeX's mathematics: a formula as TeX keeps it while it is being typed, a list of
// atoms ("noads", tex.web part 34), each with its class (Ord, Op, Bin, Rel, Open,
// Close, Punct, Inner), and some with other lists inside them: the radicand and the
// degree of a root, the numerator and denominator of a fraction, the subscript and
// superscript of any atom.
//
// A formula is kept in the .tx file as LaTeX: "\\sqrt[3]{x+1}", "\\frac{a}{b}",
// "x^{2}_{i}", "\\alpha\\le\\beta". MathFormula::toTeX writes it and fromTeX reads it.
//
// MathEditor (below) is the insertion point inside a formula and the changes typing
// and the symbol palette make, as TextEditor is for ordinary text.

#pragma once

#include <QString>
#include <QStringList>

#include <optional>
#include <utility>
#include <vector>

// The classes of TeX's atoms (tex.web section 682), which decide the spaces between
// them (the table in section 764).
enum class MathClass { Ord, Op, Bin, Rel, Open, Close, Punct, Inner };

// The lists inside an atom. Each kind of atom has some of them; see MathAtom::slotOrder.
//
// A matrix's cells come last: MathSlot::Cell is its first cell, and the k-th cell
// (counting across the rows) is Cell + k, made with cellSlot(k). Like a C enum, an
// enum class can hold values beyond the ones it names; static_cast converts.
enum class MathSlot { Body, Degree, Numerator, Denominator, Sub, Sup, Cell };

inline MathSlot cellSlot(int k) { return static_cast<MathSlot>(static_cast<int>(MathSlot::Cell) + k); }
// The cell a slot is, or -1 for any other slot.
inline int cellIndex(MathSlot slot)
{
    const int k = static_cast<int>(slot) - static_cast<int>(MathSlot::Cell);
    return k >= 0 ? k : -1;
}

struct MathAtom;
// C++ idiom: std::vector is C's growable array done for you (NSMutableArray of
// structs). Unlike QList, it may hold the struct it is declared in, which a tree needs.
using MathList = std::vector<MathAtom>;

struct MathAtom
{
    enum class Kind {
        Symbol,       // a letter, digit or symbol: `symbol`
        Group,        // {...}: `body` as one Ord atom (also an empty {} that carries scripts)
        Radical,      // \sqrt[degree]{body}
        Fraction,     // \frac{numerator}{denominator}
        Fenced,       // \left( body \right): `symbol` and `closing`, grown to fit
        Accent,       // \hat{body}, \vec{body}: `symbol` is the accent (U+0302 ...)
        Roman,        // \mathrm{body}: its letters upright
        Matrix,       // \begin{pmatrix} a & b \\ c & d \end{pmatrix}: `cells`, row by row
    };
    Kind kind = Kind::Symbol;
    MathClass mathClass = MathClass::Ord;
    QString symbol;           // as typed: "x", "2", "+", "α", "∑" (letters are set in italic);
                              // "sin", "lim": an operator's name, set upright (\sin)
    QString closing;          // a fence's right delimiter (its left is `symbol`; "." for none)
    bool limits = false;      // an Op whose scripts go above and below it in a display (\sum)
    MathList body;            // the radicand, or a group's contents
    MathList degree;          // a root's degree: empty for a square root
    MathList numerator;
    MathList denominator;
    bool hasSub = false;      // a subscript slot, perhaps still empty
    bool hasSup = false;
    MathList sub;
    MathList sup;
    // A matrix: its LaTeX environment ("matrix", "pmatrix", "bmatrix", "Bmatrix",
    // "vmatrix", "Vmatrix", or "array"); an array's columns as LaTeX writes them
    // ("cc|c": centered, l left, r right, | a rule between); the number of columns;
    // and the cells, row after row. The delimiters of pmatrix and the others are in
    // `symbol` and `closing`, as a fence's are.
    QString environment;
    QString columnSpec;
    int columns = 0;
    std::vector<MathList> cells;
    int rows() const { return columns > 0 ? int(cells.size()) / columns : 0; }
    static bool isMatrixEnvironment(const QString &environment);
    static void setMatrixDelimiters(MathAtom &matrix);      // from its environment
    static int specColumns(const QString &columnSpec);      // "cc|c": 3

    bool operator==(const MathAtom &other) const;

    // The lists this atom holds, in the order the insertion point visits them (left
    // to right as they are read).
    std::vector<MathSlot> slotOrder() const;
    MathList *list(MathSlot slot);
    const MathList *list(MathSlot slot) const;
    // A slot that may stay empty (a root's degree, a big operator's limits): drawn as a
    // dashed box while the formula is edited, and taking no room.
    bool isOptional(MathSlot slot) const;
    bool isEmpty() const;     // no symbol and every list empty
};

struct MathFormula
{
    MathList list;
    bool display = false;     // TeX's $$...$$ (a paragraph of its own), or $...$ in a line

    bool operator==(const MathFormula &other) const { return display == other.display && list == other.list; }

    QString toTeX() const;
    static MathFormula fromTeX(const QString &tex, bool display = false);
    static QString toTeX(const MathList &list);
    static MathList listFromTeX(const QString &tex);
};

// The symbols TX knows, with their TeX names: the palette's buttons and the names
// \alpha and the like that can be typed.
struct MathSymbol
{
    QString name;             // "alpha", without the backslash; empty for keyboard ones
    QString symbol;           // the character
    MathClass mathClass;
    bool limits = false;      // big operators whose limits go above and below in a display
};

namespace MathSymbols {

const std::vector<MathSymbol> &all();
const MathSymbol *named(const QString &name);         // "alpha" -> α
const MathSymbol *forSymbol(const QString &symbol);   // α -> "alpha"
}  // namespace MathSymbols

// TeX's spaces in math (\, \: \; \quad \qquad by name: ",", ":", ";", "quad",
// "qquad"): the Unicode space that stands for each in a formula, or nothing.
QString spaceNamed(const QString &name);

namespace MathSymbols {

// \hat, \vec and the other accents: the combining character, or nothing.
QString accentNamed(const QString &name);
QString accentName(const QString &accent);
// The right delimiter that goes with a left one: ( -> ), \langle -> \rangle.
QString closingFor(const QString &opening);
// A key typed in math mode: its symbol and class ('+' is a Bin, '=' a Rel, a letter
// an Ord); nothing for keys that aren't symbols. ("-" is the minus sign, U+2212.)
std::optional<MathSymbol> forKey(QChar key);

}  // namespace MathSymbols

// Where the insertion point is in a formula: the path down to a list (at each step, an
// atom of the list above and one of its slots), and a place in that list (0 = before
// its first atom).
struct MathPlace
{
    std::vector<std::pair<int, MathSlot>> path;
    int index = 0;

    bool operator==(const MathPlace &other) const = default;
    bool sameList(const MathPlace &other) const { return path == other.path; }
};

class MathEditor
{
public:
    MathEditor(MathFormula &formula, const MathPlace &place);

    const MathPlace &place() const { return m_place; }

    // The list the insertion point is in.
    MathList &currentList();

    // Typing and the palette. Each puts the insertion point where the next thing goes.
    void insertSymbol(const MathSymbol &symbol);
    void insertRadical();                   // \sqrt: the insertion point under the sign
    void insertFraction();                  // \frac: in the numerator
    // \left( \right) (the closing that goes with `opening`), an accent, \mathrm:
    // the insertion point inside.
    void insertFence(const QString &opening);
    void insertAccent(const QString &accent);
    void insertRoman();
    // A matrix of empty cells, the insertion point in the first. `environment` as in
    // MathAtom; `columnSpec` for an array ("cc|c"), from which its columns are counted.
    void insertMatrix(const QString &environment, int rows, int columns, const QString &columnSpec = {});
    // In a matrix's cell: & goes to the next cell in the row (a new column after the
    // last), and \\ goes to the start of the row under this one (a new row, unless
    // the one under it is still empty). False outside a matrix.
    bool nextCell();
    bool newRow();
    // \sum with places for its limits (which may stay empty): the insertion point after
    // it, ready for _ and ^ as in TeX, or (`intoLimit`) in its lower limit.
    void insertBigOperator(const MathSymbol &symbol, bool intoLimit = false);
    // ^ and _: a superscript or subscript on the atom before the insertion point (an
    // empty group if there is none), and the insertion point in it.
    void addScript(bool superscript);

    // Backspace and Delete: a symbol, or a structure that is empty; into a structure
    // that isn't. False at the start (or end) of the formula.
    bool deleteBackward();
    bool deleteForward();

    // The arrow keys and Tab. Left and Right step through every place in reading order
    // (into roots, fractions and scripts); false at the formula's start or end.
    bool moveLeft();
    bool moveRight();
    bool moveUp();                          // denominator to numerator, subscript to superscript
    bool moveDown();
    bool nextSlot(bool backwards = false);  // Tab: the next empty slot (or the next slot)
    void moveToStart();
    void moveToEnd();

    // Every place the insertion point can be, in reading order.
    static std::vector<MathPlace> allPlaces(const MathList &list);
    static const MathList *listAt(const MathList &root, const std::vector<std::pair<int, MathSlot>> &path);

private:
    MathList *listAt(const std::vector<std::pair<int, MathSlot>> &path);
    void insertAtom(const MathAtom &atom);
    void enter(int atomIndex, MathSlot slot);   // into an atom of the current list
    // The innermost matrix around the insertion point: its depth in the path, or -1.
    int matrixDepth() const;
    MathFormula &m_formula;
    MathPlace m_place;
};

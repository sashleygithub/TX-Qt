#include "model/Math.h"

#include <algorithm>

// MARK: - Atoms

bool MathAtom::operator==(const MathAtom &o) const
{
    return kind == o.kind && mathClass == o.mathClass && symbol == o.symbol && closing == o.closing && limits == o.limits
           && body == o.body && degree == o.degree && numerator == o.numerator
           && denominator == o.denominator && hasSub == o.hasSub && hasSup == o.hasSup
           && sub == o.sub && sup == o.sup && environment == o.environment && columnSpec == o.columnSpec
           && columns == o.columns && cells == o.cells;
}

std::vector<MathSlot> MathAtom::slotOrder() const
{
    std::vector<MathSlot> result;
    switch (kind) {
    case Kind::Symbol:
        break;
    case Kind::Group:
        result.push_back(MathSlot::Body);
        break;
    case Kind::Radical:
        result.push_back(MathSlot::Degree);     // above and to the left of the sign
        result.push_back(MathSlot::Body);
        break;
    case Kind::Fraction:
        result.push_back(MathSlot::Numerator);
        result.push_back(MathSlot::Denominator);
        break;
    case Kind::Fenced:
    case Kind::Accent:
    case Kind::Roman:
        result.push_back(MathSlot::Body);
        break;
    case Kind::Matrix:
        for (int k = 0; k < int(cells.size()); ++k)
            result.push_back(cellSlot(k));
        break;
    }
    // TeX's order: \sum_{i=1}^{n}, the subscript first.
    if (hasSub)
        result.push_back(MathSlot::Sub);
    if (hasSup)
        result.push_back(MathSlot::Sup);
    return result;
}

MathList *MathAtom::list(MathSlot slot)
{
    // C++ idiom: a const method's work reused by the non-const one. const_cast takes
    // the const off again, which is safe because this object isn't const.
    return const_cast<MathList *>(static_cast<const MathAtom *>(this)->list(slot));
}

const MathList *MathAtom::list(MathSlot slot) const
{
    switch (slot) {
    case MathSlot::Body:        return &body;
    case MathSlot::Degree:      return &degree;
    case MathSlot::Numerator:   return &numerator;
    case MathSlot::Denominator: return &denominator;
    case MathSlot::Sub:         return &sub;
    case MathSlot::Sup:         return &sup;
    default:
        break;
    }
    const int k = cellIndex(slot);
    if (k >= 0 && k < int(cells.size()))
        return &cells[k];
    return &body;
}

bool MathAtom::isOptional(MathSlot slot) const
{
    if (slot == MathSlot::Degree)
        return true;
    if (slot == MathSlot::Body && kind == Kind::Group)
        return true;
    if ((slot == MathSlot::Sub || slot == MathSlot::Sup) && mathClass == MathClass::Op)
        return true;
    return false;
}

bool MathAtom::isEmpty() const
{
    if (!symbol.isEmpty())
        return false;
    for (MathSlot s : slotOrder())
        if (!list(s)->empty())
            return false;
    return true;
}

bool MathAtom::isMatrixEnvironment(const QString &e)
{
    for (const char *name : {"matrix", "pmatrix", "bmatrix", "Bmatrix", "vmatrix", "Vmatrix", "array"})
        if (e == name)
            return true;
    return false;
}

void MathAtom::setMatrixDelimiters(MathAtom &m)
{
    // amsmath's matrices: \left( \begin{matrix} ... \end{matrix} \right) and so on,
    // an Inner atom like any \left...\right; a bare matrix or array is an Ord.
    const QString &e = m.environment;
    QString open = ".";
    if (e == "pmatrix") open = "(";
    else if (e == "bmatrix") open = "[";
    else if (e == "Bmatrix") open = "{";
    else if (e == "vmatrix") open = "|";
    else if (e == "Vmatrix") open = "‖";
    m.symbol = open;
    m.closing = MathSymbols::closingFor(open);
    m.mathClass = open == "." ? MathClass::Ord : MathClass::Inner;
}

int MathAtom::specColumns(const QString &spec)
{
    int n = 0;
    for (QChar c : spec)
        if (c == 'c' || c == 'l' || c == 'r')
            ++n;
    return n;
}

namespace {

// Whether any list inside an atom has something in it.
bool anySlotFilled(const MathAtom &atom)
{
    for (MathSlot s : atom.slotOrder())
        if (!atom.list(s)->empty())
            return true;
    return false;
}

}  // namespace

// MARK: - Symbols

const std::vector<MathSymbol> &MathSymbols::all()
{
    using C = MathClass;
    // C++ idiom: a static local is made the first time the function runs, then kept
    // (a C static variable with an initializer that may call code).
    static const std::vector<MathSymbol> table = {
        // Greek: lowercase italic, uppercase upright, as in TeX.
        {"alpha", "α", C::Ord}, {"beta", "β", C::Ord}, {"gamma", "γ", C::Ord}, {"delta", "δ", C::Ord},
        {"epsilon", "ϵ", C::Ord}, {"varepsilon", "ε", C::Ord}, {"zeta", "ζ", C::Ord}, {"eta", "η", C::Ord},
        {"theta", "θ", C::Ord}, {"vartheta", "ϑ", C::Ord}, {"iota", "ι", C::Ord}, {"kappa", "κ", C::Ord},
        {"lambda", "λ", C::Ord}, {"mu", "μ", C::Ord}, {"nu", "ν", C::Ord}, {"xi", "ξ", C::Ord},
        {"pi", "π", C::Ord}, {"varpi", "ϖ", C::Ord}, {"rho", "ρ", C::Ord}, {"varrho", "ϱ", C::Ord},
        {"sigma", "σ", C::Ord}, {"varsigma", "ς", C::Ord}, {"tau", "τ", C::Ord}, {"upsilon", "υ", C::Ord},
        {"phi", "ϕ", C::Ord}, {"varphi", "φ", C::Ord}, {"chi", "χ", C::Ord}, {"psi", "ψ", C::Ord},
        {"omega", "ω", C::Ord},
        {"Gamma", "Γ", C::Ord}, {"Delta", "Δ", C::Ord}, {"Theta", "Θ", C::Ord}, {"Lambda", "Λ", C::Ord},
        {"Xi", "Ξ", C::Ord}, {"Pi", "Π", C::Ord}, {"Sigma", "Σ", C::Ord}, {"Upsilon", "Υ", C::Ord},
        {"Phi", "Φ", C::Ord}, {"Psi", "Ψ", C::Ord}, {"Omega", "Ω", C::Ord},
        // Binary operations.
        {"pm", "±", C::Bin}, {"mp", "∓", C::Bin}, {"times", "×", C::Bin}, {"div", "÷", C::Bin},
        {"cdot", "⋅", C::Bin}, {"ast", "∗", C::Bin}, {"circ", "∘", C::Bin}, {"bullet", "∙", C::Bin},
        {"cup", "∪", C::Bin}, {"cap", "∩", C::Bin}, {"setminus", "∖", C::Bin}, {"wedge", "∧", C::Bin},
        {"vee", "∨", C::Bin}, {"oplus", "⊕", C::Bin}, {"otimes", "⊗", C::Bin},
        // Relations.
        {"le", "≤", C::Rel}, {"ge", "≥", C::Rel}, {"ne", "≠", C::Rel}, {"equiv", "≡", C::Rel},
        {"approx", "≈", C::Rel}, {"sim", "∼", C::Rel}, {"simeq", "≃", C::Rel}, {"cong", "≅", C::Rel},
        {"propto", "∝", C::Rel}, {"ll", "≪", C::Rel}, {"gg", "≫", C::Rel},
        {"subset", "⊂", C::Rel}, {"supset", "⊃", C::Rel}, {"subseteq", "⊆", C::Rel}, {"supseteq", "⊇", C::Rel},
        {"in", "∈", C::Rel}, {"notin", "∉", C::Rel}, {"ni", "∋", C::Rel},
        {"to", "→", C::Rel}, {"gets", "←", C::Rel}, {"leftrightarrow", "↔", C::Rel},
        {"Rightarrow", "⇒", C::Rel}, {"Leftarrow", "⇐", C::Rel}, {"Leftrightarrow", "⇔", C::Rel},
        {"mapsto", "↦", C::Rel}, {"parallel", "∥", C::Rel}, {"perp", "⟂", C::Rel}, {"mid", "∣", C::Rel},
        // Big operators: \sum and friends take their limits above and below in a display.
        {"sum", "∑", C::Op, true}, {"prod", "∏", C::Op, true}, {"coprod", "∐", C::Op, true},
        {"bigcup", "⋃", C::Op, true}, {"bigcap", "⋂", C::Op, true},
        {"int", "∫", C::Op}, {"iint", "∬", C::Op}, {"oint", "∮", C::Op},
        // Operator names, set upright with thin spaces as TeX's \sin (limits below \lim in a display).
        {"sin", "sin", C::Op}, {"cos", "cos", C::Op}, {"tan", "tan", C::Op}, {"cot", "cot", C::Op},
        {"sec", "sec", C::Op}, {"csc", "csc", C::Op}, {"arcsin", "arcsin", C::Op}, {"arccos", "arccos", C::Op},
        {"arctan", "arctan", C::Op}, {"sinh", "sinh", C::Op}, {"cosh", "cosh", C::Op}, {"tanh", "tanh", C::Op},
        {"log", "log", C::Op}, {"ln", "ln", C::Op}, {"exp", "exp", C::Op}, {"det", "det", C::Op, true},
        {"dim", "dim", C::Op}, {"ker", "ker", C::Op}, {"deg", "deg", C::Op}, {"arg", "arg", C::Op},
        {"gcd", "gcd", C::Op, true}, {"lim", "lim", C::Op, true}, {"max", "max", C::Op, true},
        {"min", "min", C::Op, true}, {"sup", "sup", C::Op, true}, {"inf", "inf", C::Op, true},
        {"Pr", "Pr", C::Op, true},
        // More relations and symbols the classic formulas use.
        {"rightleftharpoons", "⇌", C::Rel}, {"longrightarrow", "⟶", C::Rel}, {"iff", "⟺", C::Rel},
        {"implies", "⟹", C::Rel}, {"leq", "≤", C::Rel}, {"geq", "≥", C::Rel}, {"neq", "≠", C::Rel},
        {"bmod", "mod", C::Bin}, {"dagger", "†", C::Ord}, {"star", "⋆", C::Bin},
        {"Box", "□", C::Ord}, {"square", "□", C::Ord}, {"degree", "°", C::Ord}, {"Re", "ℜ", C::Ord},
        {"Im", "ℑ", C::Ord}, {"wp", "℘", C::Ord}, {"vdots", "⋮", C::Ord}, {"ddots", "⋱", C::Inner},
        {"mathbb{R}", "ℝ", C::Ord}, {"mathbb{C}", "ℂ", C::Ord}, {"mathbb{Z}", "ℤ", C::Ord},
        {"mathbb{N}", "ℕ", C::Ord}, {"mathbb{Q}", "ℚ", C::Ord},
        // Ordinary symbols.
        {"infty", "∞", C::Ord}, {"partial", "∂", C::Ord}, {"nabla", "∇", C::Ord}, {"forall", "∀", C::Ord},
        {"exists", "∃", C::Ord}, {"emptyset", "∅", C::Ord}, {"hbar", "ℏ", C::Ord}, {"ell", "ℓ", C::Ord},
        {"aleph", "ℵ", C::Ord}, {"neg", "¬", C::Ord}, {"angle", "∠", C::Ord}, {"prime", "′", C::Ord},
        {"ldots", "…", C::Inner}, {"cdots", "⋯", C::Inner},
        // Delimiters.
        {"langle", "⟨", C::Open}, {"rangle", "⟩", C::Close}, {"lfloor", "⌊", C::Open}, {"rfloor", "⌋", C::Close},
        {"lceil", "⌈", C::Open}, {"rceil", "⌉", C::Close}, {"{", "{", C::Open}, {"}", "}", C::Close},
    };
    return table;
}

const MathSymbol *MathSymbols::named(const QString &name)
{
    for (const MathSymbol &s : all())
        if (s.name == name)
            return &s;
    return nullptr;
}

const MathSymbol *MathSymbols::forSymbol(const QString &symbol)
{
    for (const MathSymbol &s : all())
        if (s.symbol == symbol)
            return &s;
    return nullptr;
}

QString MathSymbols::accentNamed(const QString &name)
{
    if (name == "hat") return QString(QChar(0x0302));
    if (name == "tilde") return QString(QChar(0x0303));
    if (name == "bar") return QString(QChar(0x0304));
    if (name == "dot") return QString(QChar(0x0307));
    if (name == "ddot") return QString(QChar(0x0308));
    if (name == "check") return QString(QChar(0x030C));
    if (name == "vec") return QString(QChar(0x20D7));
    return {};
}

QString MathSymbols::accentName(const QString &accent)
{
    for (const char *name : {"hat", "tilde", "bar", "dot", "ddot", "check", "vec"})
        if (accentNamed(name) == accent)
            return name;
    return {};
}

QString MathSymbols::closingFor(const QString &opening)
{
    if (opening == "(") return ")";
    if (opening == "[") return "]";
    if (opening == "{") return "}";
    if (opening == "|") return "|";
    if (opening == "‖") return "‖";
    if (opening == "⟨") return "⟩";
    if (opening == "⌊") return "⌋";
    if (opening == "⌈") return "⌉";
    return ".";
}

std::optional<MathSymbol> MathSymbols::forKey(QChar key)
{
    using C = MathClass;
    const char16_t c = key.unicode();
    if (key.isLetter() && c < 0x80)
        return MathSymbol{{}, QString(key), C::Ord};
    if (key.isDigit() && c < 0x80)
        return MathSymbol{{}, QString(key), C::Ord};
    // TeX's \mathcode table for plain TeX (The TeXbook, appendix B).
    switch (c) {
    case '+': return MathSymbol{{}, "+", C::Bin};
    case '-': return MathSymbol{{}, QString(QChar(0x2212)), C::Bin};   // the minus sign
    case '*': return MathSymbol{{}, "∗", C::Bin};
    case '=': return MathSymbol{{}, "=", C::Rel};
    case '<': return MathSymbol{{}, "<", C::Rel};
    case '>': return MathSymbol{{}, ">", C::Rel};
    case ':': return MathSymbol{{}, ":", C::Rel};
    case '(': return MathSymbol{{}, "(", C::Open};
    case '[': return MathSymbol{{}, "[", C::Open};
    case ')': return MathSymbol{{}, ")", C::Close};
    case ']': return MathSymbol{{}, "]", C::Close};
    case '!': return MathSymbol{{}, "!", C::Close};
    case '?': return MathSymbol{{}, "?", C::Close};
    case ',': return MathSymbol{{}, ",", C::Punct};
    case ';': return MathSymbol{{}, ";", C::Punct};
    case '.': return MathSymbol{{}, ".", C::Ord};
    case '/': return MathSymbol{{}, "/", C::Ord};
    case '|': return MathSymbol{{}, "|", C::Ord};
    case '@': return MathSymbol{{}, "@", C::Ord};
    default:
        break;
    }
    return std::nullopt;
}

// MARK: - LaTeX

QString spaceNamed(const QString &name)
{
    if (name == ",") return QString(QChar(0x2009));             // thin, 3mu
    if (name == ":" || name == ">") return QString(QChar(0x2005)); // medium, 4mu
    if (name == ";") return QString(QChar(0x2004));             // thick, 5mu
    if (name == "quad") return QString(QChar(0x2003));          // 18mu
    if (name == "qquad") return QString(QChar(0x2001));         // 36mu
    return {};
}

namespace {

// The keys whose symbol differs from the key itself ("-" types the minus sign); and
// TeX's spaces, kept as Unicode's spaces of the same widths.
QString keyFor(const QString &symbol)
{
    for (const char *name : {",", ":", ";", "quad", "qquad"})
        if (symbol == spaceNamed(name))
            return QString("\\") + name;
    if (symbol == QString(QChar(0x2212)))
        return "-";
    if (symbol == "∗")
        return "*";
    if (symbol == "′")
        return "'";
    return {};
}

void writeList(const MathList &list, QString &out);

// A delimiter after \left or \right: "(", "\\{", "\\langle", "." for none.
QString delimiterTeX(const QString &d)
{
    if (d == "{" || d == "}")
        return "\\" + d;
    if (d.isEmpty())
        return ".";
    if (d.size() == 1 && d[0].unicode() < 0x80)
        return d;
    const MathSymbol *named = MathSymbols::forSymbol(d);
    return named && !named->name.isEmpty() ? "\\" + named->name : d;
}

// Appends a piece of LaTeX, with a space between a command and a letter after it
// ("\alpha x", not "\alphax").
void put(QString &out, const QString &piece)
{
    if (piece.isEmpty())
        return;
    if (piece[0].isLetter()) {
        int k = int(out.size()) - 1;
        while (k >= 0 && out[k].isLetter())
            --k;
        if (k >= 0 && k < out.size() - 1 && out[k] == '\\')
            out += ' ';
    }
    out += piece;
}

void writeGroup(const MathList &list, QString &out)
{
    out += '{';
    writeList(list, out);
    out += '}';
}

void writeAtom(const MathAtom &atom, QString &out)
{
    switch (atom.kind) {
    case MathAtom::Kind::Symbol: {
        const QString key = keyFor(atom.symbol);
        const MathSymbol *named = MathSymbols::forSymbol(atom.symbol);
        if (!key.isEmpty())
            put(out, key);
        else if (named && !named->name.isEmpty())
            put(out, "\\" + named->name);
        else if (atom.symbol == "{" || atom.symbol == "}")
            put(out, "\\" + atom.symbol);
        else
            put(out, atom.symbol);
        break;
    }
    case MathAtom::Kind::Group:
        writeGroup(atom.body, out);
        break;
    case MathAtom::Kind::Radical:
        put(out, "\\sqrt");
        if (!atom.degree.empty()) {
            out += '[';
            writeList(atom.degree, out);
            out += ']';
        }
        writeGroup(atom.body, out);
        break;
    case MathAtom::Kind::Fraction:
        put(out, "\\frac");
        writeGroup(atom.numerator, out);
        writeGroup(atom.denominator, out);
        break;
    case MathAtom::Kind::Fenced:
        put(out, "\\left");
        put(out, delimiterTeX(atom.symbol));
        writeList(atom.body, out);
        put(out, "\\right");
        put(out, delimiterTeX(atom.closing));
        break;
    case MathAtom::Kind::Accent:
        put(out, "\\" + MathSymbols::accentName(atom.symbol));
        writeGroup(atom.body, out);
        break;
    case MathAtom::Kind::Roman:
        put(out, "\\mathrm");
        writeGroup(atom.body, out);
        break;
    case MathAtom::Kind::Matrix:
        put(out, "\\begin{" + atom.environment + "}");
        if (atom.environment == "array")
            out += "{" + atom.columnSpec + "}";
        for (int k = 0; k < int(atom.cells.size()); ++k) {
            if (k > 0)
                out += (atom.columns > 0 && k % atom.columns == 0) ? "\\\\" : "&";
            writeList(atom.cells[k], out);
        }
        put(out, "\\end{" + atom.environment + "}");
        break;
    }
    if (atom.hasSub) {
        out += '_';
        writeGroup(atom.sub, out);
    }
    if (atom.hasSup) {
        out += '^';
        writeGroup(atom.sup, out);
    }
}

void writeList(const MathList &list, QString &out)
{
    for (const MathAtom &atom : list)
        writeAtom(atom, out);
}

// A small reader for the LaTeX that writeList writes (and a little more: "x^2" with
// no braces, spaces anywhere).
class Reader
{
public:
    explicit Reader(const QString &tex) : m_s(tex) {}

    // The atoms up to `stop` (or, inside \left...\right, up to the \right; in a
    // matrix's cell, up to the & or \\ or \end after it, which are left to read).
    MathList list(QChar stop, bool fenced = false, bool cell = false)
    {
        MathList result;
        while (true) {
            skipSpaces();
            if (atEnd())
                return result;
            const QChar c = m_s[m_i];
            if (fenced && m_s.mid(m_i, 6) == "\\right" && (m_i + 6 >= m_s.size() || !m_s[m_i + 6].isLetter()))
                return result;
            if (cell && (c == '&' || m_s.mid(m_i, 2) == "\\\\" || m_s.mid(m_i, 4) == "\\end"))
                return result;
            if (c == stop) {
                ++m_i;
                return result;
            }
            if (c == '}') {                  // a stray one: skipped
                ++m_i;
                continue;
            }
            if (c == '^' || c == '_') {
                ++m_i;
                if (result.empty()) {
                    MathAtom empty;
                    empty.kind = MathAtom::Kind::Group;
                    result.push_back(empty);
                }
                MathAtom &last = result.back();
                MathList script = argument();
                if (c == '^') {
                    last.hasSup = true;
                    last.sup = script;
                } else {
                    last.hasSub = true;
                    last.sub = script;
                }
                continue;
            }
            if (c == '\'') {
                // x' is x^{\prime} in TeX; a Unicode math font's prime (U+2032) is
                // drawn high and small already, so it goes in the line, as unicode-math does.
                ++m_i;
                MathAtom prime;
                prime.symbol = "′";
                result.push_back(prime);
                continue;
            }
            if (std::optional<MathAtom> a = atom())
                result.push_back(*a);
        }
    }

private:
    bool atEnd() const { return m_i >= m_s.size(); }
    void skipSpaces()
    {
        while (!atEnd() && m_s[m_i].isSpace())
            ++m_i;
    }

    // {name}: an environment's name, or an array's columns.
    QString braced()
    {
        skipSpaces();
        QString text;
        if (atEnd() || m_s[m_i] != '{')
            return text;
        ++m_i;
        while (!atEnd() && m_s[m_i] != '}')
            text += m_s[m_i++];
        if (!atEnd())
            ++m_i;
        return text.trimmed();
    }

    // \begin{pmatrix} a & b \\ c & d \end{pmatrix}, after the \begin.
    std::optional<MathAtom> matrix()
    {
        MathAtom a;
        a.kind = MathAtom::Kind::Matrix;
        a.environment = braced();
        if (!MathAtom::isMatrixEnvironment(a.environment))
            return std::nullopt;
        if (a.environment == "array")
            a.columnSpec = braced();
        MathAtom::setMatrixDelimiters(a);
        // The rows, cell by cell; rows shorter than the longest are filled out.
        std::vector<std::vector<MathList>> rows(1);
        while (true) {
            rows.back().push_back(list(QChar(), false, true));
            skipSpaces();
            if (atEnd())
                break;
            if (m_s[m_i] == '&') {
                ++m_i;
            } else if (m_s.mid(m_i, 2) == "\\\\") {
                m_i += 2;
                rows.emplace_back();
            } else {                         // \end{...}
                m_i += 4;
                braced();
                break;
            }
        }
        // A last row left empty by a \\ before the \end: not a row.
        if (rows.size() > 1 && rows.back().size() == 1 && rows.back()[0].empty())
            rows.pop_back();
        int columns = 1;
        for (const auto &row : rows)
            columns = std::max(columns, int(row.size()));
        if (a.environment == "array")
            columns = std::max(columns, MathAtom::specColumns(a.columnSpec));
        a.columns = columns;
        for (auto &row : rows) {
            row.resize(columns);
            for (MathList &cell : row)
                a.cells.push_back(cell);
        }
        return a;
    }

    // A delimiter after \left or \right: "(", "\{", "\langle", "." (none).
    QString delimiter()
    {
        skipSpaces();
        if (atEnd())
            return ".";
        if (m_s[m_i] != '\\')
            return QString(m_s[m_i++]);
        ++m_i;
        QString name;
        while (!atEnd() && m_s[m_i].isLetter())
            name += m_s[m_i++];
        if (name.isEmpty() && !atEnd())
            return QString(m_s[m_i++]);      // \{ \} \|
        if (name == "vert")
            return "|";
        if (name == "Vert")
            return "‖";
        const MathSymbol *s = MathSymbols::named(name);
        return s ? s->symbol : ".";
    }

    // A script's or command's argument: {...} or a single atom.
    MathList argument()
    {
        skipSpaces();
        if (!atEnd() && m_s[m_i] == '{') {
            ++m_i;
            return list('}');
        }
        MathList one;
        if (std::optional<MathAtom> a = atom())
            one.push_back(*a);
        return one;
    }

    std::optional<MathAtom> atom()
    {
        skipSpaces();
        if (atEnd())
            return std::nullopt;
        const QChar c = m_s[m_i];
        MathAtom a;
        if (c == '{') {
            ++m_i;
            a.kind = MathAtom::Kind::Group;
            a.body = list('}');
            return a;
        }
        if (c == '\\') {
            ++m_i;
            QString name;
            if (!atEnd() && m_s[m_i].isLetter()) {
                while (!atEnd() && m_s[m_i].isLetter())
                    name += m_s[m_i++];
            } else if (!atEnd()) {
                name = m_s[m_i++];
            }
            if (name == "begin")
                return matrix();
            if (name == "sqrt") {
                a.kind = MathAtom::Kind::Radical;
                skipSpaces();
                if (!atEnd() && m_s[m_i] == '[') {
                    ++m_i;
                    a.degree = list(']');
                }
                a.body = argument();
                return a;
            }
            if (name == "left") {
                a.kind = MathAtom::Kind::Fenced;
                a.mathClass = MathClass::Inner;
                a.symbol = delimiter();
                a.body = list(QChar(), true);
                if (m_s.mid(m_i, 6) == "\\right") {
                    m_i += 6;
                    a.closing = delimiter();
                } else {
                    a.closing = ".";
                }
                return a;
            }
            if (const QString accent = MathSymbols::accentNamed(name); !accent.isEmpty()) {
                a.kind = MathAtom::Kind::Accent;
                a.symbol = accent;
                a.body = argument();
                return a;
            }
            if (name == "mathrm" || name == "text") {
                a.kind = MathAtom::Kind::Roman;
                a.body = argument();
                return a;
            }
            if (name == "mathbb") {
                const MathList letter = argument();
                const MathSymbol *s = letter.size() == 1 ? MathSymbols::named("mathbb{" + letter[0].symbol + "}") : nullptr;
                if (!s)
                    return letter.empty() ? std::nullopt : std::optional<MathAtom>(letter[0]);
                a.symbol = s->symbol;
                return a;
            }
            if (const QString space = spaceNamed(name); !space.isEmpty()) {
                a.symbol = space;            // TeX's \, \: \; \quad \qquad
                return a;
            }
            if (name == "!" || name == " ")
                return std::nullopt;
            if (name == "frac") {
                a.kind = MathAtom::Kind::Fraction;
                a.mathClass = MathClass::Inner;
                a.numerator = argument();
                a.denominator = argument();
                return a;
            }
            if (const MathSymbol *s = MathSymbols::named(name)) {
                a.symbol = s->symbol;
                a.mathClass = s->mathClass;
                a.limits = s->limits;
                return a;
            }
            if (name.isEmpty())
                return std::nullopt;
            a.symbol = "\\" + name;          // unknown: kept as written
            return a;
        }
        // One character (two UTF-16 units for one outside the BMP).
        const int units = (c.isHighSurrogate() && m_i + 1 < m_s.size()) ? 2 : 1;
        const QString ch = m_s.mid(m_i, units);
        m_i += units;
        if (units == 1) {
            if (std::optional<MathSymbol> k = MathSymbols::forKey(c)) {
                a.symbol = k->symbol;
                a.mathClass = k->mathClass;
                return a;
            }
        }
        a.symbol = ch;
        if (const MathSymbol *s = MathSymbols::forSymbol(ch)) {
            a.mathClass = s->mathClass;
            a.limits = s->limits;
        }
        return a;
    }

    const QString &m_s;
    qsizetype m_i = 0;
};

}  // namespace

QString MathFormula::toTeX(const MathList &list)
{
    QString out;
    writeList(list, out);
    return out;
}

QString MathFormula::toTeX() const
{
    return toTeX(list);
}

MathList MathFormula::listFromTeX(const QString &tex)
{
    Reader reader(tex);
    return reader.list(QChar());
}

MathFormula MathFormula::fromTeX(const QString &tex, bool display)
{
    MathFormula f;
    f.list = listFromTeX(tex);
    f.display = display;
    return f;
}

// MARK: - Editing

MathEditor::MathEditor(MathFormula &formula, const MathPlace &place)
    : m_formula(formula), m_place(place)
{
    // A place that no longer exists (the formula changed under it): the end.
    const std::vector<MathPlace> places = allPlaces(m_formula.list);
    if (std::find(places.begin(), places.end(), m_place) == places.end())
        moveToEnd();
}

const MathList *MathEditor::listAt(const MathList &root, const std::vector<std::pair<int, MathSlot>> &path)
{
    const MathList *list = &root;
    for (const auto &[atom, slot] : path) {     // C++17: the pair's two halves, named
        if (atom < 0 || atom >= int(list->size()))
            return nullptr;
        list = (*list)[atom].list(slot);
    }
    return list;
}

MathList *MathEditor::listAt(const std::vector<std::pair<int, MathSlot>> &path)
{
    return const_cast<MathList *>(listAt(m_formula.list, path));
}

MathList &MathEditor::currentList()
{
    MathList *list = listAt(m_place.path);
    return list ? *list : m_formula.list;
}

namespace {

void collect(const MathList &list, std::vector<std::pair<int, MathSlot>> &path, std::vector<MathPlace> &out)
{
    for (int i = 0; i <= int(list.size()); ++i) {
        out.push_back(MathPlace{path, i});
        if (i == int(list.size()))
            break;
        for (MathSlot slot : list[i].slotOrder()) {
            path.push_back({i, slot});
            collect(*list[i].list(slot), path, out);
            path.pop_back();
        }
    }
}

}  // namespace

std::vector<MathPlace> MathEditor::allPlaces(const MathList &list)
{
    std::vector<MathPlace> out;
    std::vector<std::pair<int, MathSlot>> path;
    collect(list, path, out);
    return out;
}

void MathEditor::insertAtom(const MathAtom &atom)
{
    MathList &list = currentList();
    const int at = std::clamp(m_place.index, 0, int(list.size()));
    list.insert(list.begin() + at, atom);
    m_place.index = at + 1;
}

void MathEditor::enter(int atomIndex, MathSlot slot)
{
    m_place.path.push_back({atomIndex, slot});
    m_place.index = 0;
}

void MathEditor::insertSymbol(const MathSymbol &symbol)
{
    MathAtom a;
    a.symbol = symbol.symbol;
    a.mathClass = symbol.mathClass;
    a.limits = symbol.limits;
    insertAtom(a);
}

void MathEditor::insertRadical()
{
    MathAtom a;
    a.kind = MathAtom::Kind::Radical;
    insertAtom(a);
    enter(m_place.index - 1, MathSlot::Body);
}

void MathEditor::insertFraction()
{
    MathAtom a;
    a.kind = MathAtom::Kind::Fraction;
    a.mathClass = MathClass::Inner;          // TeX makes a fraction an Inner atom (rule 15e)
    insertAtom(a);
    enter(m_place.index - 1, MathSlot::Numerator);
}

void MathEditor::insertFence(const QString &opening)
{
    MathAtom a;
    a.kind = MathAtom::Kind::Fenced;
    a.mathClass = MathClass::Inner;
    a.symbol = opening;
    a.closing = MathSymbols::closingFor(opening);
    insertAtom(a);
    enter(m_place.index - 1, MathSlot::Body);
}

void MathEditor::insertAccent(const QString &accent)
{
    MathAtom a;
    a.kind = MathAtom::Kind::Accent;
    a.symbol = accent;
    insertAtom(a);
    enter(m_place.index - 1, MathSlot::Body);
}

void MathEditor::insertRoman()
{
    MathAtom a;
    a.kind = MathAtom::Kind::Roman;
    insertAtom(a);
    enter(m_place.index - 1, MathSlot::Body);
}

void MathEditor::insertMatrix(const QString &environment, int rows, int columns, const QString &columnSpec)
{
    MathAtom a;
    a.kind = MathAtom::Kind::Matrix;
    a.environment = environment;
    a.columnSpec = columnSpec;
    a.columns = environment == "array" ? std::max(1, MathAtom::specColumns(columnSpec)) : std::max(1, columns);
    a.cells.resize(size_t(std::max(1, rows) * a.columns));
    MathAtom::setMatrixDelimiters(a);
    insertAtom(a);
    enter(m_place.index - 1, cellSlot(0));
}

int MathEditor::matrixDepth() const
{
    for (int depth = int(m_place.path.size()) - 1; depth >= 0; --depth)
        if (cellIndex(m_place.path[depth].second) >= 0)
            return depth;
    return -1;
}

bool MathEditor::nextCell()
{
    const int depth = matrixDepth();
    if (depth < 0)
        return false;
    const auto [atomIndex, slot] = m_place.path[depth];
    std::vector<std::pair<int, MathSlot>> parentPath(m_place.path.begin(), m_place.path.begin() + depth);
    MathAtom &m = (*listAt(parentPath))[atomIndex];
    const int k = cellIndex(slot);
    int column = k % m.columns;
    const int row = k / m.columns;
    if (column + 1 == m.columns) {
        // After the last column: another column, in every row.
        const int rows = m.rows();
        std::vector<MathList> cells;
        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < m.columns; ++c)
                cells.push_back(m.cells[r * m.columns + c]);
            cells.emplace_back();
        }
        m.cells = cells;
        m.columns += 1;
        if (m.environment == "array")
            m.columnSpec += 'c';
    }
    column += 1;
    parentPath.push_back({atomIndex, cellSlot(row * m.columns + column)});
    m_place = MathPlace{parentPath, 0};
    return true;
}

bool MathEditor::newRow()
{
    const int depth = matrixDepth();
    if (depth < 0)
        return false;
    const auto [atomIndex, slot] = m_place.path[depth];
    std::vector<std::pair<int, MathSlot>> parentPath(m_place.path.begin(), m_place.path.begin() + depth);
    MathAtom &m = (*listAt(parentPath))[atomIndex];
    const int row = cellIndex(slot) / m.columns;
    const int first = (row + 1) * m.columns;
    // The row under this one if it is still empty (a new matrix's), else a new one.
    bool emptyBelow = row + 1 < m.rows();
    for (int c = 0; emptyBelow && c < m.columns; ++c)
        emptyBelow = m.cells[first + c].empty();
    if (!emptyBelow)
        m.cells.insert(m.cells.begin() + first, size_t(m.columns), MathList());
    parentPath.push_back({atomIndex, cellSlot(first)});
    m_place = MathPlace{parentPath, 0};
    return true;
}

void MathEditor::insertBigOperator(const MathSymbol &symbol, bool intoLimit)
{
    MathAtom a;
    a.symbol = symbol.symbol;
    a.mathClass = MathClass::Op;
    a.limits = symbol.limits;
    a.hasSub = a.hasSup = true;              // places for the limits, which may stay empty
    insertAtom(a);
    if (intoLimit)
        enter(m_place.index - 1, MathSlot::Sub);
}

void MathEditor::addScript(bool superscript)
{
    if (m_place.index == 0) {
        MathAtom empty;
        empty.kind = MathAtom::Kind::Group;
        insertAtom(empty);
    }
    MathList &list = currentList();
    const int i = m_place.index - 1;
    MathAtom &atom = list[i];
    if (superscript)
        atom.hasSup = true;
    else
        atom.hasSub = true;
    const MathSlot slot = superscript ? MathSlot::Sup : MathSlot::Sub;
    const int end = int(atom.list(slot)->size());
    enter(i, slot);
    m_place.index = end;
}

bool MathEditor::deleteBackward()
{
    MathList &list = currentList();
    if (m_place.index > 0) {
        MathAtom &atom = list[m_place.index - 1];
        if (anySlotFilled(atom))
            return moveLeft();               // into it, to its last slot's end
        list.erase(list.begin() + (m_place.index - 1));
        m_place.index -= 1;
        return true;
    }
    if (m_place.path.empty())
        return false;
    // At the start of a slot: the structure goes if it is empty; an empty script goes.
    const auto [atomIndex, slot] = m_place.path.back();
    std::vector<std::pair<int, MathSlot>> parentPath = m_place.path;
    parentPath.pop_back();
    MathList &parent = *listAt(parentPath);
    MathAtom &atom = parent[atomIndex];
    if (const int k = cellIndex(slot); k >= 0 && atom.columns > 0 && k % atom.columns == 0 && k > 0) {
        // Backspace at the start of an empty row (not the first): the row goes, and the
        // insertion point goes to the end of the row above.
        bool empty = true;
        for (int c = 0; c < atom.columns; ++c)
            empty = empty && atom.cells[k + c].empty();
        if (empty) {
            atom.cells.erase(atom.cells.begin() + k, atom.cells.begin() + k + atom.columns);
            parentPath.push_back({atomIndex, cellSlot(k - 1)});
            m_place = MathPlace{parentPath, int(atom.cells[k - 1].size())};
            return true;
        }
    }
    if (!anySlotFilled(atom) && (atom.kind != MathAtom::Kind::Symbol || slot == MathSlot::Sub
                                 || slot == MathSlot::Sup)) {
        if (atom.kind == MathAtom::Kind::Symbol && !atom.isOptional(slot)) {
            // x^{} with Backspace in the empty superscript: x again.
            atom.hasSub = atom.hasSup = false;
            m_place = MathPlace{parentPath, atomIndex + 1};
            return true;
        }
        parent.erase(parent.begin() + atomIndex);
        m_place = MathPlace{parentPath, atomIndex};
        return true;
    }
    if ((slot == MathSlot::Sub || slot == MathSlot::Sup) && atom.list(slot)->empty() && !atom.isOptional(slot)) {
        (slot == MathSlot::Sub ? atom.hasSub : atom.hasSup) = false;
        m_place = MathPlace{parentPath, atomIndex + 1};
        return true;
    }
    return moveLeft();
}

bool MathEditor::deleteForward()
{
    MathList &list = currentList();
    if (m_place.index < int(list.size())) {
        if (anySlotFilled(list[m_place.index]))
            return moveRight();
        list.erase(list.begin() + m_place.index);
        return true;
    }
    if (m_place.path.empty())
        return false;
    return moveRight();
}

bool MathEditor::moveLeft()
{
    const std::vector<MathPlace> places = allPlaces(m_formula.list);
    auto it = std::find(places.begin(), places.end(), m_place);
    if (it == places.end() || it == places.begin())
        return false;
    m_place = *(it - 1);
    return true;
}

bool MathEditor::moveRight()
{
    const std::vector<MathPlace> places = allPlaces(m_formula.list);
    auto it = std::find(places.begin(), places.end(), m_place);
    if (it == places.end() || it + 1 == places.end())
        return false;
    m_place = *(it + 1);
    return true;
}

namespace {

// The slot above or below another in the same atom.
std::optional<MathSlot> partner(MathSlot slot, bool up)
{
    switch (slot) {
    case MathSlot::Denominator: return up ? std::optional(MathSlot::Numerator) : std::nullopt;
    case MathSlot::Numerator:   return up ? std::nullopt : std::optional(MathSlot::Denominator);
    case MathSlot::Sub:         return up ? std::optional(MathSlot::Sup) : std::nullopt;
    case MathSlot::Sup:         return up ? std::nullopt : std::optional(MathSlot::Sub);
    case MathSlot::Body:        return up ? std::optional(MathSlot::Degree) : std::nullopt;
    case MathSlot::Degree:      return up ? std::nullopt : std::optional(MathSlot::Body);
    default:                    break;      // a matrix's cell: see moveVertically
    }
    return std::nullopt;
}

}  // namespace

static bool moveVertically(MathFormula &formula, MathPlace &place, bool up)
{
    // From the innermost slot outward: the first that has a partner above (below).
    for (int depth = int(place.path.size()) - 1; depth >= 0; --depth) {
        const auto [atomIndex, slot] = place.path[depth];
        std::vector<std::pair<int, MathSlot>> parentPath(place.path.begin(), place.path.begin() + depth);
        const MathList *parent = MathEditor::listAt(formula.list, parentPath);
        if (!parent)
            return false;
        const MathAtom &atom = (*parent)[atomIndex];
        if (const int k = cellIndex(slot); k >= 0 && atom.columns > 0) {
            // A matrix: the cell above or below, in the same column.
            const int row = k / atom.columns + (up ? -1 : 1);
            if (row < 0 || row >= atom.rows())
                continue;
            const int other = row * atom.columns + k % atom.columns;
            parentPath.push_back({atomIndex, cellSlot(other)});
            place = MathPlace{parentPath, std::min(place.index, int(atom.cells[other].size()))};
            return true;
        }
        const std::optional<MathSlot> other = partner(slot, up);
        if (!other)
            continue;
        const std::vector<MathSlot> order = atom.slotOrder();
        if (std::find(order.begin(), order.end(), *other) == order.end())
            continue;
        parentPath.push_back({atomIndex, *other});
        const int size = int(atom.list(*other)->size());
        place = MathPlace{parentPath, std::min(place.index, size)};
        return true;
    }
    return false;
}

bool MathEditor::moveUp()
{
    return moveVertically(m_formula, m_place, true);
}

bool MathEditor::moveDown()
{
    return moveVertically(m_formula, m_place, false);
}

bool MathEditor::nextSlot(bool backwards)
{
    std::vector<MathPlace> places = allPlaces(m_formula.list);
    if (backwards)
        std::reverse(places.begin(), places.end());
    auto it = std::find(places.begin(), places.end(), m_place);
    if (it == places.end())
        return false;
    // First an empty slot after this one; then the start of any other slot; then the
    // formula's end.
    for (auto p = it + 1; p != places.end(); ++p) {
        const MathList *list = listAt(m_formula.list, p->path);
        if (!p->path.empty() && !p->sameList(m_place) && list && list->empty()) {
            m_place = *p;
            return true;
        }
    }
    for (auto p = it + 1; p != places.end(); ++p) {
        if (!p->path.empty() && !p->sameList(m_place) && p->index == 0) {
            m_place = *p;
            return true;
        }
    }
    if (!m_place.path.empty()) {
        if (backwards)
            moveToStart();
        else
            moveToEnd();
        return true;
    }
    return false;
}

void MathEditor::moveToStart()
{
    m_place = MathPlace{{}, 0};
}

void MathEditor::moveToEnd()
{
    m_place = MathPlace{{}, int(m_formula.list.size())};
}

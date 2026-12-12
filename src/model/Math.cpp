#include "model/Math.h"

#include <algorithm>

// MARK: - Atoms

bool MathAtom::operator==(const MathAtom &o) const
{
    return kind == o.kind && mathClass == o.mathClass && symbol == o.symbol && limits == o.limits
           && body == o.body && degree == o.degree && numerator == o.numerator
           && denominator == o.denominator && hasSub == o.hasSub && hasSup == o.hasSup
           && sub == o.sub && sup == o.sup;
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
    }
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

namespace {

// The keys whose symbol differs from the key itself ("-" types the minus sign).
QString keyFor(const QString &symbol)
{
    if (symbol == QString(QChar(0x2212)))
        return "-";
    if (symbol == "∗")
        return "*";
    return {};
}

void writeList(const MathList &list, QString &out);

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

    MathList list(QChar stop)
    {
        MathList result;
        while (true) {
            skipSpaces();
            if (atEnd())
                return result;
            const QChar c = m_s[m_i];
            if (c == stop) {
                ++m_i;
                return result;
            }
            if (c == '}' || c == ']') {      // a stray one: skipped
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
            if (c == '\'') {                 // x' is x^{\prime}
                ++m_i;
                if (result.empty()) {
                    MathAtom empty;
                    empty.kind = MathAtom::Kind::Group;
                    result.push_back(empty);
                }
                MathAtom prime;
                prime.symbol = "′";
                result.back().hasSup = true;
                result.back().sup.push_back(prime);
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
    }
    return std::nullopt;
}

}  // namespace

static bool moveVertically(MathFormula &formula, MathPlace &place, bool up)
{
    // From the innermost slot outward: the first that has a partner above (below).
    for (int depth = int(place.path.size()) - 1; depth >= 0; --depth) {
        const auto [atomIndex, slot] = place.path[depth];
        const std::optional<MathSlot> other = partner(slot, up);
        if (!other)
            continue;
        std::vector<std::pair<int, MathSlot>> parentPath(place.path.begin(), place.path.begin() + depth);
        const MathList *parent = MathEditor::listAt(formula.list, parentPath);
        if (!parent)
            return false;
        const MathAtom &atom = (*parent)[atomIndex];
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

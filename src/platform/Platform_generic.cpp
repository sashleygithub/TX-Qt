// Platform.h for Linux and Windows.

#include "platform/Platform.h"

namespace Platform {

bool keepsRunningWithNoWindows()
{
    return false;
}

Qt::KeyboardModifiers optionKey()
{
    return Qt::ControlModifier;
}

void prepareApplication()
{
}

bool addTitleBarLight(QWidget *, std::function<void()>)
{
    return false;
}

void setTitleBarLight(QWidget *, const QColor &, const QString &)
{
}

Qt::KeyboardModifiers commandControl()
{
    return Qt::ControlModifier | Qt::AltModifier | Qt::ShiftModifier;
}

bool hasWindowTabs()
{
    return false;
}

void prepareTabs(QWidget *)
{
}

void addAsTab(QWidget *, QWidget *)
{
}

void tabCommand(QWidget *, TabCommand)
{
}

bool tabBarShown(QWidget *)
{
    return false;
}

}  // namespace Platform

// MARK: - Spelling

#ifdef _WIN32

// Windows: the system's spell checker (ISpellChecker, Windows 8 and later), for the
// language of the system's region, or US English. It keeps learned words itself.
// (COM is Windows' Objective-C of sorts: objects reached through interfaces, kept
// alive by AddRef and Release as by retain and release. Qt has started COM already.)

#include <QLocale>
#include <windows.h>
#include <spellcheck.h>

namespace {

ISpellChecker *checker()
{
    static ISpellChecker *found = nullptr;
    static bool tried = false;
    if (tried)
        return found;
    tried = true;
    ISpellCheckerFactory *factory = nullptr;
    if (FAILED(CoCreateInstance(__uuidof(SpellCheckerFactory), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))))
        return nullptr;
    for (QString tag : {QLocale().name().replace('_', '-'), QStringLiteral("en-US")}) {
        BOOL supported = FALSE;
        if (SUCCEEDED(factory->IsSupported(reinterpret_cast<LPCWSTR>(tag.utf16()), &supported)) && supported
            && SUCCEEDED(factory->CreateSpellChecker(reinterpret_cast<LPCWSTR>(tag.utf16()), &found)))
            break;
        found = nullptr;
    }
    factory->Release();
    return found;
}

LPCWSTR wide(const QString &word)
{
    return reinterpret_cast<LPCWSTR>(word.utf16());   // UTF-16, as Windows' wide strings
}

}  // namespace

namespace Platform {

bool canCheckSpelling()
{
    return checker() != nullptr;
}

bool isSpelledRight(const QString &word)
{
    ISpellChecker *c = checker();
    IEnumSpellingError *errors = nullptr;
    if (!c || FAILED(c->Check(wide(word), &errors)))
        return true;
    ISpellingError *error = nullptr;
    const bool right = errors->Next(&error) != S_OK;
    if (error)
        error->Release();
    errors->Release();
    return right;
}

QStringList spellingGuesses(const QString &word)
{
    QStringList list;
    ISpellChecker *c = checker();
    IEnumString *guesses = nullptr;
    if (!c || FAILED(c->Suggest(wide(word), &guesses)))
        return list;
    LPOLESTR guess = nullptr;
    while (guesses->Next(1, &guess, nullptr) == S_OK) {
        list.append(QString::fromWCharArray(guess));
        CoTaskMemFree(guess);
    }
    guesses->Release();
    return list;
}

void learnSpelling(const QString &word)
{
    if (ISpellChecker *c = checker())
        c->Add(wide(word));
}

}  // namespace Platform

#else

// Linux: Hunspell, the checker of LibreOffice and Firefox, loaded as TX runs (QLibrary,
// as dlopen in C), so TX builds and runs without it; with the dictionary for the
// system's language from the folders Linux keeps them in. Hunspell forgets learned
// words when TX quits, so TX keeps them in its settings and teaches them again.

#include <QDir>
#include <QLibrary>
#include <QLocale>
#include <QSettings>
#include <QFile>
#include <QFileInfo>

namespace {

// Hunspell's C functions, found by name in the library.
struct Hunspell {
    void *handle = nullptr;
    int (*spell)(void *, const char *) = nullptr;
    int (*suggest)(void *, char ***, const char *) = nullptr;
    void (*freeList)(void *, char ***, int) = nullptr;
    int (*add)(void *, const char *) = nullptr;
    bool utf8 = true;               // the dictionary's encoding: UTF-8, or else Latin-1

    QByteArray encode(const QString &word) const { return utf8 ? word.toUtf8() : word.toLatin1(); }
    QString decode(const char *s) const { return utf8 ? QString::fromUtf8(s) : QString::fromLatin1(s); }
};

// The dictionary's two files (name.aff and name.dic) for the system's language: its
// own (en_GB), else another of its language (en_US), else US English.
QString dictionaryPath()
{
    const QStringList folders = {"/usr/share/hunspell", "/usr/share/myspell", "/usr/share/myspell/dicts",
                                 "/usr/local/share/hunspell"};
    const QString name = QLocale().name();                    // "en_GB"
    const QString language = name.section('_', 0, 0) + '_';  // "en_"
    for (const QString &wanted : {name, language, QStringLiteral("en_US")}) {
        for (const QString &folder : folders) {
            const QDir dir(folder);
            for (const QString &file : dir.entryList({wanted + "*.dic"}, QDir::Files, QDir::Name)) {
                const QString base = dir.filePath(file.chopped(4));
                if (QFileInfo::exists(base + ".aff"))
                    return base;
            }
        }
    }
    return QString();
}

const Hunspell *hunspell()
{
    static Hunspell h;
    static bool tried = false;
    if (tried)
        return h.handle ? &h : nullptr;
    tried = true;
    const QString dictionary = dictionaryPath();
    if (dictionary.isEmpty())
        return nullptr;
    static QLibrary library;
    for (const auto &[name, version] : {std::pair{"hunspell-1.7", 0}, std::pair{"hunspell-1.6", 0},
                                        std::pair{"hunspell", -1}}) {
        library.setFileNameAndVersion(name, version);
        if (library.load())
            break;
    }
    if (!library.isLoaded())
        return nullptr;
    // C idiom as in dlsym: each function's address, cast to its type.
    auto create = reinterpret_cast<void *(*)(const char *, const char *)>(library.resolve("Hunspell_create"));
    auto encoding = reinterpret_cast<char *(*)(void *)>(library.resolve("Hunspell_get_dic_encoding"));
    h.spell = reinterpret_cast<int (*)(void *, const char *)>(library.resolve("Hunspell_spell"));
    h.suggest = reinterpret_cast<int (*)(void *, char ***, const char *)>(library.resolve("Hunspell_suggest"));
    h.freeList = reinterpret_cast<void (*)(void *, char ***, int)>(library.resolve("Hunspell_free_list"));
    h.add = reinterpret_cast<int (*)(void *, const char *)>(library.resolve("Hunspell_add"));
    if (!create || !h.spell || !h.suggest || !h.freeList || !h.add)
        return nullptr;
    h.handle = create(QFile::encodeName(dictionary + ".aff").constData(), QFile::encodeName(dictionary + ".dic").constData());
    if (!h.handle)
        return nullptr;
    if (encoding) {
        const QByteArray name = QByteArray(encoding(h.handle)).toUpper();
        h.utf8 = name.isEmpty() || name == "UTF-8";
    }
    for (const QString &word : QSettings().value("learnedWords").toStringList())
        h.add(h.handle, h.encode(word).constData());
    return &h;
}

}  // namespace

namespace Platform {

bool canCheckSpelling()
{
    return hunspell() != nullptr;
}

bool isSpelledRight(const QString &word)
{
    const Hunspell *h = hunspell();
    return !h || h->spell(h->handle, h->encode(word).constData()) != 0;
}

QStringList spellingGuesses(const QString &word)
{
    QStringList list;
    const Hunspell *h = hunspell();
    if (!h)
        return list;
    char **guesses = nullptr;
    const int count = h->suggest(h->handle, &guesses, h->encode(word).constData());
    for (int i = 0; i < count; ++i)
        list.append(h->decode(guesses[i]));
    if (guesses)
        h->freeList(h->handle, &guesses, count);
    return list;
}

void learnSpelling(const QString &word)
{
    const Hunspell *h = hunspell();
    if (!h)
        return;
    h->add(h->handle, h->encode(word).constData());
    QSettings settings;
    QStringList learned = settings.value("learnedWords").toStringList();
    if (!learned.contains(word)) {
        learned.append(word);
        settings.setValue("learnedWords", learned);
    }
}

}  // namespace Platform

#endif

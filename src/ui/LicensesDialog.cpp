#include "ui/LicensesDialog.h"

#include <QApplication>
#include <QDialogButtonBox>
#include <QFile>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QTextBrowser>
#include <QVBoxLayout>

namespace {

// The entries on the left: a title, and the license text's place among the files
// compiled into TX (none for the credits).
struct Entry {
    const char *title;
    const char *file;
};
const Entry kEntries[] = {
    {QT_TRANSLATE_NOOP("LicensesDialog", "Credits"), nullptr},
    {QT_TRANSLATE_NOOP("LicensesDialog", "TX: GNU General Public License v3"), ":/licenses/GPL-3.0.txt"},
    {QT_TRANSLATE_NOOP("LicensesDialog", "Qt: GNU Lesser General Public License v3"), ":/licenses/LGPL-3.0.txt"},
    {QT_TRANSLATE_NOOP("LicensesDialog", "Qt: software by others inside it"), ":/licenses/Qt-third-party.txt"},
    {QT_TRANSLATE_NOOP("LicensesDialog", "Fonts: GUST Font License"), ":/fonts/GUST-FONT-LICENSE.txt"},
    {QT_TRANSLATE_NOOP("LicensesDialog", "Fonts: LaTeX Project Public License 1.3c"), ":/fonts/LPPL-1.3c.txt"},
};

}  // namespace

LicensesDialog::LicensesDialog(QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("Licenses"));
    m_list = new QListWidget;
    m_list->setObjectName("entries");
    // C++ idiom: a "range for" over a C array, as Swift's for-in.
    for (const Entry &entry : kEntries)
        m_list->addItem(tr(entry.title));
    m_list->setFixedWidth(m_list->sizeHintForColumn(0) + 24);
    m_text = new QTextBrowser;
    m_text->setObjectName("text");
    m_text->setOpenExternalLinks(true);
    connect(m_list, &QListWidget::currentRowChanged, this, [this](int row) { showEntry(row); });

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    QPushButton *aboutQt = buttons->addButton(tr("About Qt"), QDialogButtonBox::ActionRole);
    aboutQt->setAutoDefault(false);
    connect(aboutQt, &QPushButton::clicked, this, [this] { QMessageBox::aboutQt(this); });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *panes = new QHBoxLayout;
    panes->addWidget(m_list);
    panes->addWidget(m_text, 1);
    auto *stack = new QVBoxLayout(this);
    stack->addLayout(panes, 1);
    stack->addWidget(buttons);
    resize(860, 600);
    m_list->setCurrentRow(0);
}

void LicensesDialog::showEntry(int row)
{
    if (row < 0 || row >= int(std::size(kEntries)))
        return;
    if (!kEntries[row].file) {
        m_text->setFont(font());
        m_text->setHtml(credits());
        return;
    }
    QFile file(QString::fromLatin1(kEntries[row].file));
    const QString text = file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll())
                                                        : tr("The license text is missing from this copy of TX.");
    m_text->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));   // license texts are laid out for a fixed font
    m_text->setPlainText(text);
}

QString LicensesDialog::credits()
{
    return tr(
        "<h3>TX</h3>"
        "<p>Copyright © 2026 Stephen S. Ashley.</p>"
        "<p>TX is free software: you can redistribute it and change it under the terms of the GNU "
        "General Public License, version 3 or (at your choice) any later version. It comes with "
        "<b>no warranty</b>, not even of merchantability or fitness for a particular purpose.</p>"

        "<h3>TeX</h3>"
        "<p>TX breaks paragraphs into lines, hyphenates and sets mathematics by the methods of "
        "TeX, by Donald E. Knuth. Its line breaking is TeX’s, from the work of Knuth and "
        "Michael F. Plass. Its hyphenation patterns are Frank M. Liang’s, in Knuth’s file "
        "<i>hyphen.tex</i>, which TX carries unchanged and which may be copied freely as long "
        "as it is not changed.</p>"
        "<p>TeX is a trademark of the American Mathematical Society. TX is not TeX.</p>"

        "<h3>Fonts</h3>"
        "<p>TeX Gyre Termes, Pagella, Heros and Cursor, copyright © 2006–2018 Bogusław Jackowski, "
        "Janusz M. Nowacki and others (the Vietnamese letters of Pagella by Hàn Thế Thành). "
        "Latin Modern Roman, copyright © 2003–2009 Bogusław Jackowski and Janusz M. Nowacki. "
        "Latin Modern Math, TeX Gyre Termes Math and TeX Gyre Pagella Math, copyright © 2012–2014 "
        "Bogusław Jackowski, Piotr Strzelczyk and Piotr Pianowski.</p>"
        "<p>All are from the GUST e-foundry (<a href=\"http://www.gust.org.pl/projects/e-foundry/\">"
        "gust.org.pl</a>), on behalf of the TeX users groups, and are distributed unchanged under "
        "the GUST Font License, which is the LaTeX Project Public License applied to fonts.</p>"

        "<h3>Qt</h3>"
        "<p>TX is built with Qt %1, copyright © The Qt Company Ltd. and other contributors, used "
        "under the GNU Lesser General Public License, version 3. Qt is linked dynamically, so it "
        "can be replaced by another build of the same version. Its source is at "
        "<a href=\"https://download.qt.io/\">download.qt.io</a>. Qt contains software by others "
        "under their own licenses, listed under “Qt: software by others inside it”.</p>")
        .arg(QString::fromLatin1(qVersion()));
}

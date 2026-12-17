#include "ui/IndexEntryDialog.h"

#include <QApplication>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

IndexEntryDialog::IndexEntryDialog(const QString &title, const QStringList &entry, const QString &sortAs, bool editing,
                                   QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(title);
    auto *heading = new QLabel(title);
    QFont bold = heading->font();
    bold.setBold(true);
    heading->setFont(bold);
    auto *about = new QLabel(tr("As LaTeX’s \\index{entry!subentry!subsubentry}. The index lists the page the "
                                "marker falls on, under the entry (and the subentries, if given)."));
    about->setWordWrap(true);

    auto *form = new QFormLayout;
    const QString labels[3] = {tr("Entry:"), tr("Subentry:"), tr("Sub-subentry:")};
    for (int i = 0; i < 3; ++i) {
        m_fields[i] = new QLineEdit(entry.value(i));
        m_fields[i]->setObjectName(QString("level%1").arg(i));
        m_fields[i]->setMinimumWidth(280);
        form->addRow(labels[i], m_fields[i]);
    }
    // Optional: the entry sorted as this rather than as its own name, so "John Doe"
    // is listed among the D's (makeindex's \index{Doe@John Doe}).
    m_sortAs = new QLineEdit(sortAs);
    m_sortAs->setObjectName("sortAs");
    m_sortAs->setPlaceholderText(tr("Optional, e.g. Doe for John Doe"));
    m_sortAs->setToolTip(tr("Where the entry goes in alphabetical order, if not by its own name"));
    form->addRow(tr("Sort as:"), m_sortAs);

    auto *buttons = new QDialogButtonBox;
    buttons->addButton(editing ? tr("OK") : tr("Insert"), QDialogButtonBox::AcceptRole)->setDefault(true);
    buttons->addButton(QDialogButtonBox::Cancel);
    if (editing) {
        QPushButton *remove = buttons->addButton(tr("Remove"), QDialogButtonBox::DestructiveRole);
        connect(remove, &QPushButton::clicked, this, [this] { done(Removed); });
    }
    connect(buttons, &QDialogButtonBox::accepted, this, &IndexEntryDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(heading);
    layout->addWidget(about);
    layout->addLayout(form);
    layout->addWidget(buttons);
    m_fields[0]->setFocus();
    m_fields[0]->selectAll();
}

QStringList IndexEntryDialog::entry() const
{
    QStringList levels;
    for (QLineEdit *field : m_fields)
        levels.append(field->text().trimmed());
    while (!levels.isEmpty() && levels.last().isEmpty())
        levels.removeLast();
    return levels;
}

std::optional<QString> IndexEntryDialog::sortAs() const
{
    const QString key = m_sortAs->text().trimmed();
    return key.isEmpty() ? std::nullopt : std::optional<QString>(key);
}

void IndexEntryDialog::accept()
{
    // A level can't be left empty above one that is filled in.
    if (entry().contains(QString())) {
        QApplication::beep();
        return;
    }
    QDialog::accept();
}

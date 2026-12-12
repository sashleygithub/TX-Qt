// The dialog that asks for an index entry (LaTeX's \index{entry!subentry!subsubentry}):
// the entry and up to two levels under it.

#pragma once

#include <QDialog>
#include <QStringList>

class QLineEdit;

class IndexEntryDialog : public QDialog
{
    Q_OBJECT

public:
    static constexpr int Removed = 2;        // done() code for Remove, beside Accepted and Rejected

    // `entry`: the levels shown at first. `editing`: OK and Remove, not Insert.
    IndexEntryDialog(const QString &title, const QStringList &entry, bool editing, QWidget *parent = nullptr);

    // The levels filled in, empty ones at the end left out.
    QStringList entry() const;
    QLineEdit *field(int level) const { return m_fields[level]; }

    void accept() override;                  // refuses a gap above a level that is filled in

private:
    QLineEdit *m_fields[3];                  // a plain C array of three pointers
};

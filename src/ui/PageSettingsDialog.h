// One page's own margins, columns, and whether it has a header and footer
// (PageSettingsController in the Swift TX), opened from the "Page N" button at the
// top right of each page. As in Paragraph Settings, a value of the page's own shows in
// bold and the document's in plain type; changes show at once, OK keeps them and
// Cancel puts the page back.

#pragma once

#include "model/DocumentSettings.h"

#include <QDialog>

#include <optional>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;

class PageSettingsDialog : public QDialog
{
    Q_OBJECT

public:
    // `page` counts from 1, as the file does.
    PageSettingsDialog(const DocumentSettings &document, int page, QWidget *parent = nullptr);

    std::optional<Margins> ownMargins() const { return m_own; }
    std::optional<Columns> ownColumns() const { return m_ownColumns; }
    bool plain() const { return m_plain; }

signals:
    void marginsChanged(const std::optional<Margins> &margins);    // nothing: the document's
    void columnsChanged(const std::optional<Columns> &columns);
    void plainChanged(bool plain);                                 // no header or footer

public slots:
    void accept() override;
    void reject() override;

private:
    void refresh();
    void readBoxes();
    void setColumns(const std::optional<Columns> &columns);
    void setMargins(const Margins &margins);
    // Best Line Length: this page's left and right margins for about 66 characters a
    // line in the document's body font.
    void bestLineLength();
    Margins margins() const { return m_own.value_or(m_documentMargins); }
    Columns columns() const { return m_ownColumns.value_or(m_documentColumns); }

    const Margins m_documentMargins;
    const Columns m_documentColumns;
    const Scaled m_pageWidth, m_pageHeight;
    const Unit m_unit;
    const Scaled m_averageCharacter;   // in the document's body font (LineLength)
    std::optional<Margins> m_own;
    std::optional<Columns> m_ownColumns;
    bool m_plain;
    const std::optional<Margins> m_originalMargins;
    const std::optional<Columns> m_originalColumns;
    const bool m_originalPlain;
    bool m_refreshing = false, m_closing = false;

    QLineEdit *m_top = nullptr, *m_bottom = nullptr, *m_left = nullptr, *m_right = nullptr;
    QComboBox *m_columns = nullptr;
    QLineEdit *m_gap = nullptr;
    QLabel *m_lineLength = nullptr;
    QCheckBox *m_plainBox = nullptr;
    QPushButton *m_reset = nullptr;
};

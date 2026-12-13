// Document > Headers and Footers…: the running heads and feet, as LaTeX's fancyhdr
// arranges them (HeadersFootersController in the Swift TX). A header and a footer,
// each with a left, centered and right part; different on left and right pages if
// the document is two-sided; where they start, and how the pages are numbered.

#pragma once

#include "ui/DialogParts.h"

#include "model/HeadersFooters.h"

#include <QDialog>

class QButtonGroup;
class QComboBox;
class QLineEdit;

class HeadersFootersDialog : public QDialog
{
    Q_OBJECT

public:
    // `fontName` and `fontSize` are the document's, which a part without
    // formatting of its own is set in.
    HeadersFootersDialog(const HeadersFooters &headers, const QString &fontName, Scaled fontSize,
                         QWidget *parent = nullptr);

    const HeadersFooters &headers() const { return m_headers; }

public slots:
    void accept() override;            // OK: checks the numbers first

private:
    void storeFields();                // the boxes into the pages they show
    void showSide(int side);           // 0 right pages, 1 left pages
    void sidesChanged(int index);
    void insertCode(const QString &code);
    void format(int part);             // a part's Format… button
    CharStyle partStyle(int part) const;
    void setPartStyle(int part, const CharStyle &style);

    HeadersFooters m_headers;
    const QString m_documentFont;
    const Scaled m_documentSize;
    int m_side = 0;
    QLineEdit *m_parts[6] = {};
    QLineEdit *m_lastPart = nullptr;   // the box last typed in, for Insert
    DialogParts::RadioChoice *m_sides = nullptr;
    QButtonGroup *m_sideButtons = nullptr;
    QLineEdit *m_firstPage = nullptr, *m_firstNumber = nullptr;
    DialogParts::RadioChoice *m_numbers = nullptr;
    QLineEdit *m_mainPage = nullptr, *m_mainNumber = nullptr;
    QLineEdit *m_headerDistance = nullptr, *m_footerDistance = nullptr;
};

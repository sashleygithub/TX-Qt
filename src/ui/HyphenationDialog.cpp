#include "ui/HyphenationDialog.h"

#include "engine/Hyphenator.h"

#include <QApplication>
#include <QDialogButtonBox>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>

namespace {
constexpr double kGap = 16;                    // room between the letters for a hyphen
}

HyphenPicker::HyphenPicker(const QString &word, const QList<int> &places, QWidget *parent)
    : QWidget(parent), m_word(word), m_places(places.begin(), places.end())
{
    m_font = font();
    m_font.setPixelSize(34);
    setCursor(Qt::PointingHandCursor);
    setObjectName("picker");
}

QList<int> HyphenPicker::places() const
{
    QList<int> list(m_places.begin(), m_places.end());
    std::sort(list.begin(), list.end());
    return list;
}

bool HyphenPicker::allowed(int place) const
{
    return place >= Hyphenator::leftHyphenMin && place <= m_word.size() - Hyphenator::rightHyphenMin;
}

QList<double> HyphenPicker::letterStarts() const
{
    const QFontMetricsF metrics(m_font);
    QList<double> xs;
    double x = 10;
    for (QChar c : m_word) {
        xs.append(x);
        x += metrics.horizontalAdvance(c) + kGap;
    }
    xs.append(x - kGap + 10);                  // the right edge
    return xs;
}

double HyphenPicker::gapCenter(int place) const
{
    const QList<double> xs = letterStarts();
    return xs[place] - kGap / 2;
}

QSize HyphenPicker::sizeHint() const
{
    return QSize(std::max(220, int(letterStarts().last())), 64);
}

void HyphenPicker::toggle(int place)
{
    if (!allowed(place)) {
        QApplication::beep();
        return;
    }
    if (m_places.contains(place))
        m_places.remove(place);
    else
        m_places.insert(place);
    update();
    emit changed();
}

void HyphenPicker::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setFont(m_font);
    p.setPen(palette().color(QPalette::WindowText));
    const QList<double> xs = letterStarts();
    const QFontMetricsF metrics(m_font);
    const double baseline = 44;
    for (int i = 0; i < m_word.size(); ++i)
        p.drawText(QPointF(xs[i], baseline), QString(m_word[i]));
    for (int place = 1; place < m_word.size(); ++place) {
        if (!allowed(place))
            continue;
        const double center = gapCenter(place);
        if (m_places.contains(place)) {
            // The hyphen, in blue.
            p.fillRect(QRectF(center - 5, baseline - metrics.xHeight() / 2 - 2, 10, 4), QColor(0, 122, 255));
        } else {
            // A dot under the gap: a place that may be clicked (dark enough to see).
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(110, 110, 110));
            p.drawEllipse(QPointF(center, baseline + 8), 2, 2);
        }
    }
}

void HyphenPicker::mousePressEvent(QMouseEvent *event)
{
    // The gap nearest to the click.
    int best = -1;
    double bestDistance = 1e9;
    for (int place = 1; place < m_word.size(); ++place) {
        const double d = std::abs(event->position().x() - gapCenter(place));
        if (d < bestDistance) {
            bestDistance = d;
            best = place;
        }
    }
    if (best > 0)
        toggle(best);
}

HyphenationDialog::HyphenationDialog(const QString &word, Hyphenator &hyphenator, QWidget *parent)
    : QDialog(parent), m_word(word), m_hyphenator(hyphenator)
{
    setWindowTitle(tr("Hyphenation"));
    auto *title = new QLabel(tr("Hyphenation"));
    QFont bold = title->font();
    bold.setBold(true);
    title->setFont(bold);
    m_picker = new HyphenPicker(word, hyphenator.hyphens(word));
    connect(m_picker, &HyphenPicker::changed, this, &HyphenationDialog::refresh);
    m_spelled = new QLabel;
    m_tex = new QLabel;
    auto *hint = new QLabel(tr("Click between two letters to put a hyphen there or take it away. Save keeps this "
                               "word’s hyphenation in TX’s list of exceptions, used in every document (as "
                               "TeX’s \\hyphenation). TeX never hyphenates within %1 letters of a word’s "
                               "start or %2 of its end.")
                                .arg(Hyphenator::leftHyphenMin)
                                .arg(Hyphenator::rightHyphenMin));
    hint->setWordWrap(true);
    hint->setMinimumWidth(380);

    auto *buttons = new QDialogButtonBox;
    m_reset = buttons->addButton(tr("Use TeX’s Hyphenation"), QDialogButtonBox::ResetRole);
    buttons->addButton(QDialogButtonBox::Cancel);
    buttons->addButton(QDialogButtonBox::Save)->setDefault(true);
    connect(m_reset, &QPushButton::clicked, this, [this] {
        useTeX();
        accept();
    });
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        save();
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(title);
    layout->addWidget(m_picker);
    layout->addWidget(m_spelled);
    layout->addWidget(m_tex);
    layout->addWidget(hint);
    layout->addWidget(buttons);
    refresh();
}

void HyphenationDialog::refresh()
{
    const QList<int> chosen = m_picker->places();
    m_spelled->setText(Hyphenator::spelled(m_word, chosen) + (chosen.isEmpty() ? tr("   (never hyphenated)") : QString()));
    const bool mine = m_hyphenator.userExceptions().contains(Hyphenator::lowercased(m_word));
    m_tex->setText(mine ? tr("This word is in your list of exceptions.")
                        : tr("As TeX hyphenates it: %1").arg(Hyphenator::spelled(m_word, m_hyphenator.hyphens(m_word))));
    m_reset->setEnabled(mine);
}

void HyphenationDialog::save()
{
    m_hyphenator.setException(m_word, m_picker->places());
}

void HyphenationDialog::useTeX()
{
    m_hyphenator.setException(m_word, std::nullopt);
}

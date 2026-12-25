#include "fooscrobblerstatswindow.h"

#include "scrobble_stats.h"

#include <QApplication>
#include <QComboBox>
#include <QDesktopServices>
#include <QEvent>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMainWindow>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QScreen>
#include <QScrollBar>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QTabBar>
#include <QTimer>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

namespace FooScrobbler
{
namespace
{
constexpr int kWidth{600};
constexpr int kHeight{460};
constexpr int kGrip{4};
constexpr int kColumns{3};

class ColumnLineDelegate : public QStyledItemDelegate
{
  public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        QStyledItemDelegate::paint(painter, option, index);
        if (index.column() == kColumns - 1)
            return;

        painter->save();
        QColor line = option.palette.color(QPalette::Text);
        line.setAlphaF(0.15F);
        painter->setPen(line);
        painter->drawLine(option.rect.topRight(), option.rect.bottomRight());
        painter->restore();
    }
};

QWidget* mainWindow()
{
    for (auto* widget : QApplication::topLevelWidgets())
    {
        if (qobject_cast<QMainWindow*>(widget))
            return widget;
    }
    return QApplication::activeWindow();
}
}

class FooScrobblerStatsWindow : public QWidget
{
    Q_OBJECT

  public:
    FooScrobblerStatsWindow(ScrobbleStats& stats, QWidget* parent);

    void reload();

  protected:
    void changeEvent(QEvent* event) override;
    void closeEvent(QCloseEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

  private:
    void onClicked(QTreeWidgetItem* item);
    void fitColumns();
    int columnEdgeAt(int x) const;

    ScrobbleStats& m_stats;
    QTabBar* m_tabs;
    QComboBox* m_period;
    QTreeWidget* m_table;
    std::vector<StatsRow> m_rows;
    bool m_fitPending{true};
    int m_dragColumn{-1};
    int m_dragOrigin{0};
    int m_dragWidth{0};
};

FooScrobblerStatsWindow::FooScrobblerStatsWindow(ScrobbleStats& stats, QWidget* parent)
    : QWidget{parent, Qt::Window}, m_stats{stats}, m_tabs{new QTabBar(this)}, m_period{new QComboBox(this)},
      m_table{new QTreeWidget(this)}
{
    setWindowTitle(QString::fromStdString(m_stats.name + " Statistics"));
    setAttribute(Qt::WA_QuitOnClose, false);
    setMinimumSize(kWidth, kHeight);
    resize(kWidth, kHeight);

    for (const auto& tab : STATS_TABS)
        m_tabs->addTab(QString::fromUtf8(tab[0]));
    m_tabs->setDrawBase(false);
    m_tabs->setExpanding(false);

    for (const auto& period : m_stats.periods)
        m_period->addItem(QString::fromUtf8(period.label));

    auto* refresh = new QPushButton(tr("Refresh"), this);

    auto* bar = new QHBoxLayout();
    bar->addWidget(m_tabs);
    bar->addWidget(m_period);
    bar->addWidget(refresh);
    bar->addStretch();

    m_table->setColumnCount(kColumns);
    m_table->setRootIsDecorated(false);
    m_table->setUniformRowHeights(true);
    m_table->setSelectionMode(QAbstractItemView::NoSelection);
    m_table->setFocusPolicy(Qt::NoFocus);
    m_table->setTextElideMode(Qt::ElideRight);
    m_table->setMouseTracking(true);
    m_table->viewport()->setMouseTracking(true);
    m_table->viewport()->installEventFilter(this);
    m_table->setItemDelegate(new ColumnLineDelegate(m_table));

    auto* header = m_table->header();
    header->setSectionsMovable(false);
    header->setSectionResizeMode(QHeaderView::Interactive);
    header->setStretchLastSection(true);
    header->resizeSection(0, 32);

    auto* credit = new QLabel(this);
    credit->setText(QStringLiteral("<a href=\"%1\">%2</a>")
                        .arg(QString::fromUtf8(m_stats.creditUrl), QString::fromUtf8(m_stats.credit)));
    credit->setTextFormat(Qt::RichText);
    credit->setOpenExternalLinks(true);
    QFont font = credit->font();
    font.setPointSizeF(font.pointSizeF() * 0.85);
    credit->setFont(font);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(bar);
    layout->addWidget(m_table, 1);
    layout->addWidget(credit, 0, Qt::AlignRight);

    QObject::connect(m_tabs, &QTabBar::currentChanged, this,
                     [this]
                     {
                         m_fitPending = true;
                         reload();
                     });
    QObject::connect(m_period, &QComboBox::currentIndexChanged, this,
                     [this]
                     {
                         m_fitPending = true;
                         reload();
                     });
    QObject::connect(refresh, &QPushButton::clicked, this,
                     [this]
                     {
                         m_stats.clear();
                         m_fitPending = true;
                         reload();
                     });
    QObject::connect(m_table, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem* item) { onClicked(item); });

    if (parent)
        move(parent->geometry().center() - rect().center());
    else if (auto* screen = QApplication::primaryScreen())
        move(screen->availableGeometry().center() - rect().center());
}

void FooScrobblerStatsWindow::reload()
{
    if (!isVisible())
        return;

    const int tab = m_tabs->currentIndex();
    const int period = m_period->currentIndex();
    m_period->setEnabled(tab > 0);
    m_table->setColumnHidden(0, tab == 0);

    QStringList titles;
    for (int i{0}; i < kColumns; ++i)
        titles << QString::fromUtf8(STATS_TABS[tab][i + 1]);
    m_table->setHeaderLabels(titles);
    m_table->headerItem()->setTextAlignment(0, Qt::AlignRight | Qt::AlignVCenter);
    m_table->headerItem()->setTextAlignment(2, Qt::AlignRight | Qt::AlignVCenter);

    QPointer<FooScrobblerStatsWindow> self{this};
    m_rows = m_stats.rows(tab, period,
                          [self]
                          {
                              if (!self)
                                  return;
                              self->m_fitPending = true;
                              self->reload();
                          });

    const QColor linkColor = palette().color(QPalette::Link);

    m_table->clear();
    QList<QTreeWidgetItem*> items;
    for (const auto& row : m_rows)
    {
        auto* item = new QTreeWidgetItem();
        item->setText(0, QString::fromStdString(row.rank));
        item->setText(1, QString::fromStdString(row.text));
        item->setText(2, QString::fromStdString(row.value));
        item->setToolTip(1, item->text(1));
        item->setToolTip(2, item->text(2));
        item->setTextAlignment(0, Qt::AlignRight | Qt::AlignVCenter);
        item->setTextAlignment(2, Qt::AlignRight | Qt::AlignVCenter);
        if (!row.url.empty())
            item->setForeground(1, linkColor);
        items.append(item);
    }
    m_table->addTopLevelItems(items);

    if (m_fitPending)
    {
        m_fitPending = false;
        QTimer::singleShot(0, this, [this] { fitColumns(); });
    }
}

void FooScrobblerStatsWindow::fitColumns()
{
    const QAbstractItemView* view = m_table;
    auto* header = m_table->header();
    if (!m_table->isColumnHidden(0))
        header->resizeSection(0, std::max(header->sectionSizeHint(0), view->sizeHintForColumn(0)));

    const int rank = m_table->isColumnHidden(0) ? 0 : header->sectionSize(0);
    const int value = std::max(header->sectionSizeHint(2), view->sizeHintForColumn(2)) +
                      2 * m_table->fontMetrics().horizontalAdvance(QLatin1Char('0'));
    const QScrollBar* scrollBar = m_table->verticalScrollBar();
    const int reserve = scrollBar->isVisible() ? 0 : style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, scrollBar);
    header->resizeSection(1, std::max(header->minimumSectionSize(),
                                      m_table->viewport()->width() - rank - value - reserve));
}

int FooScrobblerStatsWindow::columnEdgeAt(int x) const
{
    const auto* header = m_table->header();
    for (int column{0}; column < kColumns - 1; ++column)
    {
        if (header->isSectionHidden(column))
            continue;
        const int edge = header->sectionViewportPosition(column) + header->sectionSize(column);
        if (std::abs(x - edge) <= kGrip)
            return column;
    }
    return -1;
}

bool FooScrobblerStatsWindow::eventFilter(QObject* watched, QEvent* event)
{
    if (watched != m_table->viewport())
        return QWidget::eventFilter(watched, event);

    switch (event->type())
    {
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick:
    {
        const auto* mouse = static_cast<QMouseEvent*>(event);
        if (mouse->button() != Qt::LeftButton)
            break;
        const int x = mouse->position().toPoint().x();
        m_dragColumn = columnEdgeAt(x);
        if (m_dragColumn < 0)
            break;
        m_dragOrigin = x;
        m_dragWidth = m_table->header()->sectionSize(m_dragColumn);
        return true;
    }
    case QEvent::MouseMove:
    {
        const int x = static_cast<QMouseEvent*>(event)->position().toPoint().x();
        if (m_dragColumn >= 0)
        {
            auto* header = m_table->header();
            header->resizeSection(m_dragColumn,
                                  std::max(header->minimumSectionSize(), m_dragWidth + x - m_dragOrigin));
            return true;
        }
        if (columnEdgeAt(x) >= 0)
            m_table->viewport()->setCursor(Qt::SplitHCursor);
        else
            m_table->viewport()->unsetCursor();
        break;
    }
    case QEvent::MouseButtonRelease:
        if (m_dragColumn >= 0)
        {
            m_dragColumn = -1;
            return true;
        }
        break;
    case QEvent::Leave:
        if (m_dragColumn < 0)
            m_table->viewport()->unsetCursor();
        break;
    default:
        break;
    }
    return QWidget::eventFilter(watched, event);
}

void FooScrobblerStatsWindow::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::ActivationChange && isActiveWindow())
        reload();
}

void FooScrobblerStatsWindow::closeEvent(QCloseEvent* event)
{
    m_stats.clear();
    QWidget::closeEvent(event);
}

void FooScrobblerStatsWindow::onClicked(QTreeWidgetItem* item)
{
    const int index = m_table->indexOfTopLevelItem(item);
    if (index < 0 || static_cast<std::size_t>(index) >= m_rows.size())
        return;

    const QUrl url{QString::fromStdString(m_rows[static_cast<std::size_t>(index)].url)};
    if (!url.host().isEmpty())
        QDesktopServices::openUrl(url);
}

namespace
{
std::map<std::string, QPointer<FooScrobblerStatsWindow>>& statsWindows()
{
    static std::map<std::string, QPointer<FooScrobblerStatsWindow>> windows;
    return windows;
}
}

void destroyStatsWindow()
{
    for (auto& [name, window] : statsWindows())
        delete window.data();
}
}

void showStatsWindow(ScrobbleStats& stats)
{
    auto& window = FooScrobbler::statsWindows()[stats.name];
    if (!window)
    {
        window = new FooScrobbler::FooScrobblerStatsWindow(stats, FooScrobbler::mainWindow());
        const int step = window->style()->pixelMetric(QStyle::PM_TitleBarHeight);
        for (const auto& [name, other] : FooScrobbler::statsWindows())
            if (other && other != window)
                window->move(other->pos() + QPoint{step, step});
    }

    stats.clear();
    window->show();
    window->raise();
    window->activateWindow();
    window->reload();
}

#include "fooscrobblerstatswindow.moc"

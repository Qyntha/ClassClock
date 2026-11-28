#include "historydialog.h"

#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QStringList>
#include <QVBoxLayout>
#include <QVector>
#include <QWidget>

#include "version.h"

namespace {

QString cssColor(const QColor &color)
{
    return QStringLiteral("rgba(%1,%2,%3,%4)")
        .arg(color.red())
        .arg(color.green())
        .arg(color.blue())
        .arg(color.alpha());
}

QColor withAlpha(const QColor &color, int alpha)
{
    QColor result = color;
    result.setAlpha(alpha);
    return result;
}

QColor mixColor(const QColor &a, const QColor &b, double t)
{
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t,
                            a.greenF() + (b.greenF() - a.greenF()) * t,
                            a.blueF() + (b.blueF() - a.blueF()) * t,
                            a.alphaF() + (b.alphaF() - a.alphaF()) * t);
}

QFont makeFont(int pixelSize, bool bold = false, const char *family = "Microsoft YaHei")
{
    QFont font(QString::fromLatin1(family));
    font.setPixelSize(pixelSize);
    font.setBold(bold);
    return font;
}

struct VersionNote {
    QString version;
    QString date;
    QStringList points;
};

// 本地更新记录：只读、按时间倒序。当前版本用 version.h 的宏比对。
const QVector<VersionNote> kVersions = {
    {QStringLiteral("1.1.010"), QStringLiteral("2026-11-24 · 未发布"),
     {QStringLiteral("修复时钟偶发跳 2 秒：减少每秒重复样式/布局，singleShot 对齐整秒"),
      QStringLiteral("新增 HTTPS Date 网络授时，单调时间轴不受系统改钟影响"),
      QStringLiteral("倒计时向上取整，开考瞬间不再少 1 秒")}},
    {QStringLiteral("1.1.009"), QStringLiteral("2026-11-22 · 未发布"),
     {QStringLiteral("工具栏新增「延时」，本场结束时间可 +1/+2/+5/+10/+30 分"),
      QStringLiteral("延时写回 exams.json，撤销可恢复本次运行前的结束时间"),
      QStringLiteral("延时后铃声按新 end 重算，已响过的提醒不重响")}},
    {QStringLiteral("1.1.008"), QStringLiteral("2026-11-22 · 未发布"),
     {QStringLiteral("工具栏新增暂停/继续，冻结考试时间轴"),
      QStringLiteral("大屏暂停态：橙色状态胶囊、倒计时/进度变淡、暂停计时"),
      QStringLiteral("暂停与恢复写入 exam_clock_qt.log")}},
    {QStringLiteral("1.1.007"), QStringLiteral("2026-11-22"),
     {QStringLiteral("工具栏新增「历史版本」按钮，文件诊断顺延为第四个"),
      QStringLiteral("本地只读版本记录，当前版本置顶高亮")}},
    {QStringLiteral("1.1.006"), QStringLiteral("2026-11-22"),
     {QStringLiteral("考试结束或没有考试时，中部改为显示北京时间"),
      QStringLiteral("空状态不再显示进度条与说明文字")}},
    {QStringLiteral("1.1.005"), QStringLiteral("2026-11-22"),
     {QStringLiteral("新增青植·绿、霓虹夜·黑、晴空·蓝三套主题"),
      QStringLiteral("顶部渐变线、状态胶囊、渐变倒计时、进度光点")}},
    {QStringLiteral("1.1.004"), QStringLiteral("2026-11-21"),
     {QStringLiteral("顶部/日程文字自动省略，内容区居中"),
      QStringLiteral("最低 Qt 6.6；修正界面与交接文档不一致")}},
    {QStringLiteral("1.1.003"), QStringLiteral("2026-11-21"),
     {QStringLiteral("日志超过 1 MB 自动轮转，最多保留 2 份"),
      QStringLiteral("铃声设置增加试听与停止试听")}},
    {QStringLiteral("1.1.002"), QStringLiteral("2026-11-21"),
     {QStringLiteral("开考/结束/30/15/5 分钟铃声改为按每场考试判定"),
      QStringLiteral("支持跨天考试，倒计时对齐整秒，修复首尾相接漏铃")}},
    {QStringLiteral("1.1.001"), QStringLiteral("2026-11-14"),
     {QStringLiteral("首个正式版：大屏倒计时、今日安排、五种铃声"),
      QStringLiteral("图形化安装包：可选快捷方式、共存安装")}},
};

class HistoryEntry : public QWidget
{
public:
    HistoryEntry(const VersionNote &note, const theme::Palette &palette,
                 const QColor &panelBg, bool current, bool first, bool last,
                 QWidget *parent = nullptr)
        : QWidget(parent)
        , m_note(note)
        , m_palette(palette)
        , m_panelBg(panelBg)
        , m_current(current)
        , m_first(first)
        , m_last(last)
    {
        setAttribute(Qt::WA_TranslucentBackground);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);

        auto *outer = new QHBoxLayout(this);
        outer->setContentsMargins(0, 0, 0, 0);
        outer->setSpacing(0);

        auto *version = new QLabel(QStringLiteral("v") + m_note.version, this);
        version->setFixedWidth(126);
        version->setAlignment(Qt::AlignRight | Qt::AlignTop);
        version->setFont(makeFont(21, m_current, "Consolas"));
        version->setStyleSheet(QStringLiteral(
            "background: transparent; color: %1;")
            .arg(m_current ? cssColor(m_palette.status_gap)
                           : cssColor(m_palette.text_secondary)));
        outer->addWidget(version);

        auto *content = new QWidget(this);
        content->setAttribute(Qt::WA_TranslucentBackground);
        auto *contentLayout = new QVBoxLayout(content);
        contentLayout->setContentsMargins(60, 0, 0, 26);
        contentLayout->setSpacing(8);
        outer->addWidget(content, 1);

        auto *dateRow = new QHBoxLayout;
        dateRow->setContentsMargins(0, 0, 0, 0);
        dateRow->setSpacing(10);

        auto *date = new QLabel(m_note.date, content);
        date->setFont(makeFont(20));
        date->setFixedHeight(28);
        date->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        date->setStyleSheet(QStringLiteral(
            "background: transparent; color: %1;")
            .arg(cssColor(m_palette.text_secondary)));
        dateRow->addWidget(date);

        if (m_current) {
            auto *pill = new QLabel(QStringLiteral("当前"), content);
            pill->setFont(makeFont(15, true));
            pill->setFixedHeight(24);
            pill->setAlignment(Qt::AlignCenter);
            pill->setStyleSheet(QStringLiteral(
                "background: %1; color: %2; border-radius: 12px;"
                " padding: 0 10px;")
                .arg(cssColor(m_palette.status_gap), cssColor(m_palette.bg)));
            dateRow->addWidget(pill, 0, Qt::AlignVCenter);
        }
        dateRow->addStretch();
        contentLayout->addLayout(dateRow);

        for (const QString &point : m_note.points) {
            auto *pointRow = new QHBoxLayout;
            pointRow->setContentsMargins(0, 0, 0, 0);
            pointRow->setSpacing(12);

            auto *dot = new QLabel(content);
            dot->setFixedSize(6, 6);
            dot->setStyleSheet(QStringLiteral(
                "background: %1; border-radius: 3px;")
                .arg(cssColor(m_palette.text_secondary)));

            auto *text = new QLabel(point, content);
            text->setFont(makeFont(24));
            text->setFixedHeight(37);
            text->setWordWrap(true);
            text->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
            text->setStyleSheet(QStringLiteral(
                "background: transparent; color: %1;")
                .arg(cssColor(m_palette.text_primary)));

            pointRow->addWidget(dot, 0, Qt::AlignVCenter);
            pointRow->addWidget(text, 1);
            contentLayout->addLayout(pointRow);
        }
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event)
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);

        constexpr qreal kTimelineX = 150.0;
        constexpr qreal kNodeY = 14.0;

        QColor lineColor = m_palette.text_secondary;
        lineColor.setAlpha(85);
        painter.setPen(QPen(lineColor, 1.0));

        const qreal top = m_first ? kNodeY : 0.0;
        const qreal bottom = m_last ? kNodeY : height();
        if (bottom > top)
            painter.drawLine(QPointF(kTimelineX, top), QPointF(kTimelineX, bottom));

        const QPointF center(kTimelineX, kNodeY);
        if (m_current) {
            QColor halo = m_palette.status_gap;
            halo.setAlpha(55);
            painter.setPen(Qt::NoPen);
            painter.setBrush(halo);
            painter.drawEllipse(center, 14.0, 14.0);
            painter.setBrush(m_palette.status_gap);
            painter.drawEllipse(center, 7.0, 7.0);
        } else {
            painter.setPen(QPen(m_palette.text_secondary, 1.5));
            painter.setBrush(m_panelBg);
            painter.drawEllipse(center, 6.0, 6.0);
        }
    }

private:
    VersionNote m_note;
    const theme::Palette &m_palette;
    QColor m_panelBg;
    bool m_current = false;
    bool m_first = false;
    bool m_last = false;
};

} // namespace

HistoryDialog::HistoryDialog(const theme::Palette &palette, QWidget *parent)
    : QDialog(parent)
    , m_palette(palette)
{
    setWindowTitle(QStringLiteral("历史版本"));
    setModal(true);
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_NoSystemBackground);

    m_panelBg = theme::isDark(m_palette)
                    ? mixColor(m_palette.bg, m_palette.text_primary, 0.08)
                    : QColor(255, 255, 255);
    m_panelBg.setAlpha(theme::isDark(m_palette) ? 250 : 247);
    m_border = withAlpha(m_palette.text_secondary, 50);

    buildUi();

    QSize target(1160, 800);
    QScreen *screen = parent ? parent->screen() : QGuiApplication::primaryScreen();
    if (!screen)
        screen = QGuiApplication::primaryScreen();
    if (screen) {
        const QRect available = screen->availableGeometry();
        target.setWidth(qMin(target.width(), available.width() - 120));
        target.setHeight(qMin(target.height(), available.height() - 120));
        resize(target);

        QRect geometry(QPoint(0, 0), target);
        const QPoint center = parent
                                  ? parent->mapToGlobal(parent->rect().center())
                                  : available.center();
        geometry.moveCenter(center);
        geometry.moveLeft(qBound(available.left(), geometry.left(),
                                 available.right() - target.width() + 1));
        geometry.moveTop(qBound(available.top(), geometry.top(),
                                available.bottom() - target.height() + 1));
        move(geometry.topLeft());
    } else {
        resize(target);
    }
}

void HistoryDialog::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QRectF rect = QRectF(this->rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    painter.setPen(QPen(m_border, 1.0));
    painter.setBrush(m_panelBg);
    painter.drawRoundedRect(rect, 26.0, 26.0);
}

void HistoryDialog::buildUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(44, 44, 44, 24);
    root->setSpacing(0);

    auto *header = new QHBoxLayout;
    header->setContentsMargins(0, 0, 0, 0);

    auto *titles = new QVBoxLayout;
    titles->setContentsMargins(0, 0, 0, 0);
    titles->setSpacing(6);

    auto *title = new QLabel(QStringLiteral("历史版本"), this);
    title->setFont(makeFont(38, true));
    title->setStyleSheet(QStringLiteral(
        "background: transparent; color: %1;")
        .arg(cssColor(m_palette.text_primary)));

    auto *subtitle = new QLabel(
        QStringLiteral("考试时钟 · 更新记录（按时间倒序，当前版本置顶）"), this);
    subtitle->setFont(makeFont(20));
    subtitle->setStyleSheet(QStringLiteral(
        "background: transparent; color: %1;")
        .arg(cssColor(m_palette.text_secondary)));

    titles->addWidget(title);
    titles->addWidget(subtitle);
    header->addLayout(titles);
    header->addStretch();

    auto *topClose = new QPushButton(QStringLiteral("×"), this);
    topClose->setFixedSize(44, 44);
    topClose->setCursor(Qt::PointingHandCursor);
    topClose->setStyleSheet(QStringLiteral(
        "QPushButton { background: transparent; color: %1;"
        " border: 1px solid %2; border-radius: 22px; font-size: 24px; }"
        "QPushButton:hover { background: %3; }")
        .arg(cssColor(m_palette.text_secondary), cssColor(m_border),
             cssColor(withAlpha(m_palette.status_gap, 35))));
    connect(topClose, &QPushButton::clicked, this, &QDialog::reject);
    header->addWidget(topClose, 0, Qt::AlignTop);

    root->addLayout(header);
    root->addSpacing(14);

    const QString currentVersion = QString::fromLatin1(APP_VERSION_STRING);
    QVector<VersionNote> notes = kVersions;
    int currentIndex = -1;
    for (int i = 0; i < notes.size(); ++i) {
        if (notes[i].version == currentVersion) {
            currentIndex = i;
            break;
        }
    }
    if (currentIndex < 0) {
        notes.prepend(VersionNote{
            currentVersion, QStringLiteral("当前版本"),
            {QStringLiteral("当前版本记录待补充")}});
        currentIndex = 0;
    } else if (currentIndex > 0) {
        notes.move(currentIndex, 0);
    }

    m_scroll = new QScrollArea(this);
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_scroll->viewport()->setAutoFillBackground(false);
    m_scroll->viewport()->setStyleSheet(QStringLiteral("background: transparent;"));
    m_scroll->verticalScrollBar()->setStyleSheet(QStringLiteral(
        "QScrollBar:vertical { background: transparent; width: 8px;"
        " margin: 0; border: none; }"
        "QScrollBar::handle:vertical { background: %1; border: none;"
        " border-radius: 4px; min-height: 40px; }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical"
        " { height: 0; background: transparent; }"
        "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical"
        " { background: transparent; }")
        .arg(cssColor(withAlpha(m_palette.text_secondary, 80))));

    auto *list = new QWidget;
    list->setAttribute(Qt::WA_TranslucentBackground);
    auto *listLayout = new QVBoxLayout(list);
    listLayout->setContentsMargins(0, 0, 0, 0);
    listLayout->setSpacing(0);

    for (int i = 0; i < notes.size(); ++i) {
        const bool current = notes[i].version == currentVersion;
        auto *entry = new HistoryEntry(notes[i], m_palette, m_panelBg, current,
                                       i == 0, i == notes.size() - 1, list);
        listLayout->addWidget(entry);
    }
    listLayout->addStretch();
    m_scroll->setWidget(list);
    root->addWidget(m_scroll, 1);

    auto *footer = new QWidget(this);
    auto *footerLayout = new QVBoxLayout(footer);
    footerLayout->setContentsMargins(0, 0, 0, 0);
    footerLayout->setSpacing(12);

    auto *line = new QFrame(footer);
    line->setFixedHeight(1);
    line->setStyleSheet(QStringLiteral("background: %1;")
                            .arg(cssColor(withAlpha(m_palette.text_secondary, 55))));
    footerLayout->addWidget(line);

    auto *footerRow = new QHBoxLayout;
    footerRow->setContentsMargins(0, 0, 0, 0);
    footerRow->setSpacing(12);

    auto *note = new QLabel(
        QStringLiteral("本地记录 · 只读 · 当前版本 v%1").arg(currentVersion), footer);
    note->setFont(makeFont(18));
    note->setStyleSheet(QStringLiteral(
        "background: transparent; color: %1;")
        .arg(cssColor(m_palette.text_secondary)));
    footerRow->addWidget(note);
    footerRow->addStretch();

    auto *close = new QPushButton(QStringLiteral("关闭"), footer);
    close->setFixedHeight(40);
    close->setMinimumWidth(86);
    close->setCursor(Qt::PointingHandCursor);
    close->setStyleSheet(QStringLiteral(
        "QPushButton { background: %1; color: %2; border: none;"
        " border-radius: 10px; padding: 0 20px; font-weight: bold;"
        " font-size: 20px; }"
        "QPushButton:hover { background: %3; }")
        .arg(cssColor(m_palette.status_gap), cssColor(m_palette.bg),
             cssColor(mixColor(m_palette.status_gap, m_palette.text_primary, 0.15))));
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
    footerRow->addWidget(close);

    footerLayout->addLayout(footerRow);
    root->addSpacing(12);
    root->addWidget(footer);
}

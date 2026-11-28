#include "mainwindow.h"

#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QFileInfo>
#include <QFontMetricsF>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QIcon>
#include <QIntValidator>
#include <QLabel>
#include <QInputDevice>
#include <QKeyEvent>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QLinearGradient>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QRadialGradient>
#include <QResizeEvent>
#include <QScreen>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QTimer>
#include <QTouchEvent>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>

#include "exameditor.h"
#include "historydialog.h"
#include "version.h"

namespace {
// 设计稿尺寸，与 Python 版 ui.py 顶部常量一致
constexpr double kDesignW = 1920.0;
constexpr double kDesignH = 1080.0;
constexpr double kTopBarH = 108.0;     // 顶部条 10%
constexpr double kBottomTop = 756.0;   // 底部日程条起点（中部占 60%）
constexpr int kToolBarHeight = 42;     // 顶部按钮条高度（按钮 30 + 上下 5）
constexpr int kRingGapMs = 700;        // 多个铃声之间的最小间隔
constexpr int kMaxRingQueue = 4;       // 一次最多补 4 个，避免刷屏
constexpr int kMaxCatchUpMs = 30000;   // 超过这个空档视为睡眠，不补旧铃

QString inputDeviceTypeName(QInputDevice::DeviceType type)
{
    switch (type) {
    case QInputDevice::DeviceType::Mouse:       return QStringLiteral("鼠标");
    case QInputDevice::DeviceType::TouchScreen: return QStringLiteral("触摸屏");
    case QInputDevice::DeviceType::TouchPad:    return QStringLiteral("触控板");
    case QInputDevice::DeviceType::Stylus:      return QStringLiteral("手写笔");
    case QInputDevice::DeviceType::Puck:        return QStringLiteral("定位器");
    case QInputDevice::DeviceType::Airbrush:    return QStringLiteral("喷枪");
    case QInputDevice::DeviceType::Keyboard:    return QStringLiteral("键盘");
    default:                                    return QStringLiteral("其它(%1)").arg(int(type));
    }
}

QColor mixColor(const QColor &a, const QColor &b, double t)
{
    const double k = std::clamp(t, 0.0, 1.0);
    return QColor(qRound(a.red() + (b.red() - a.red()) * k),
                  qRound(a.green() + (b.green() - a.green()) * k),
                  qRound(a.blue() + (b.blue() - a.blue()) * k),
                  qRound(a.alpha() + (b.alpha() - a.alpha()) * k));
}

QColor withAlpha(QColor color, int alpha)
{
    color.setAlpha(std::clamp(alpha, 0, 255));
    return color;
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme::kDark)
    , m_themeKey(QStringLiteral("light"))
{
    // 标题栏带版本号，方便区分不同机器上装的是哪一版
    setWindowTitle(QStringLiteral("考试时钟  v%1").arg(appversion::text()));
    // 窗口 / 任务栏图标（资源文件里嵌的 256px 版本）
    setWindowIcon(QIcon(QStringLiteral(":/icons/logo_256.png")));

    // 不再设 FramelessWindowHint：保留系统标题栏，窗口可拖动、可最小化
    // 窗口里没有子控件抢焦点，键盘事件会直接送到这里（Esc 靠它）
    setFocusPolicy(Qt::StrongFocus);

    loadData();
    buildToolBar();

    // 每秒刷新一次：重算状态 -> 重画。用 singleShot 每次对齐下一个整秒，
    // 避免 setInterval(1000) 长时间运行后的累积漂移。
    m_timer = new QTimer(this);
    m_timer->setSingleShot(true);
    m_timer->setTimerType(Qt::PreciseTimer);
    connect(m_timer, &QTimer::timeout, this, &MainWindow::tick);

    // 铃声队列：一次 tick 可能同时产生“结束+开考”两个事件，按 700ms 间隔播
    m_ringTimer = new QTimer(this);
    m_ringTimer->setSingleShot(true);
    m_ringTimer->setInterval(kRingGapMs);
    connect(m_ringTimer, &QTimer::timeout, this, &MainWindow::playNextRing);

    connect(&m_timeSync, &TimeSync::syncFinished, this,
            [this](bool ok, qint64 offsetMs, const QString &detail) {
                if (ok) {
                    writeEventLog(QStringLiteral("网络授时成功：%1（本机偏差 %2 ms）")
                                      .arg(detail)
                                      .arg(offsetMs));
                    tick();          // 校正后立即刷新并重新对齐整秒
                } else {
                    writeEventLog(QStringLiteral("网络授时失败：%1，继续使用本机时钟")
                                      .arg(detail));
                }
            });

    tick();      // 立即先画一次，窗口出现时就有内容；tick 内部会排下一次
    m_timeSync.start();
}

void MainWindow::setTheme(const QString &name)
{
    m_themeKey = theme::normalizeKey(name);
    m_theme = &theme::get(m_themeKey);
    applyToolBarStyle();
    syncThemeCombo();
    updatePauseUi();
    if (m_extendPanel)
        updateExtendUi();
    update();
}

void MainWindow::setFixedNow(const QDateTime &now)
{
    m_hasFixedNow = true;
    m_fixedNow = now;
    tick();
}

void MainWindow::setDebugPaused(qint64 seconds)
{
    const QDateTime now = m_hasFixedNow ? m_fixedNow : m_timeSync.now();
    m_realNow = now;
    m_paused = true;
    m_pausedAt = now.addSecs(-std::max<qint64>(0, seconds));
    m_pausedAccumMs = 0;
    clearRingQueue();
    m_ringtone.stop();
    tick();
}

QDateTime MainWindow::effectiveNow(const QDateTime &realNow) const
{
    qint64 pausedMs = m_pausedAccumMs;
    if (m_paused && m_pausedAt.isValid())
        pausedMs += std::max<qint64>(0, m_pausedAt.msecsTo(realNow));
    return realNow.addMSecs(-pausedMs);
}

qint64 MainWindow::currentPauseSeconds() const
{
    if (!m_paused || !m_pausedAt.isValid())
        return 0;
    return std::max<qint64>(0, m_pausedAt.secsTo(m_realNow));
}

void MainWindow::togglePause()
{
    const QDateTime now = m_hasFixedNow ? m_fixedNow : m_timeSync.now();

    if (!m_paused) {
        // 只有正在进行考试时才能暂停；状态由有效时间轴计算。
        const QDateTime effective = effectiveNow(now);
        if (scheduler::getStatus(m_exams, effective) != scheduler::State::InProgress)
            return;

        m_paused = true;
        m_pausedAt = now;
        m_realNow = now;
        clearRingQueue();
        m_ringtone.stop();

        writeEventLog(QStringLiteral("暂停考试：%1，累计暂停 %2 秒")
                          .arg(now.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")))
                          .arg(m_pausedAccumMs / 1000));
    } else {
        const qint64 elapsedMs = std::max<qint64>(0, m_pausedAt.msecsTo(now));
        m_pausedAccumMs += elapsedMs;
        m_paused = false;
        m_pausedAt = QDateTime();
        m_realNow = now;
        clearRingQueue();

        writeEventLog(QStringLiteral("恢复考试：本次暂停 %1 秒，累计 %2 秒")
                          .arg(elapsedMs / 1000)
                          .arg(m_pausedAccumMs / 1000));
    }

    tick();
}

void MainWindow::updatePauseUi()
{
    if (!m_pauseButton || !m_pausePill)
        return;

    const QDateTime stateNow = m_realNow.isValid()
                                   ? m_realNow
                                   : (m_hasFixedNow ? m_fixedNow : m_timeSync.now());
    const bool canPause = m_paused
                          || scheduler::getStatus(m_exams, effectiveNow(stateNow))
                                 == scheduler::State::InProgress;

    if (m_pauseButton->isEnabled() != canPause)
        m_pauseButton->setEnabled(canPause);
    const QString buttonText = m_paused ? QStringLiteral("继续")
                                        : QStringLiteral("暂停");
    if (m_pauseButton->text() != buttonText)
        m_pauseButton->setText(buttonText);
    if (m_pausePill->isVisible() != m_paused)
        m_pausePill->setVisible(m_paused);

    // 样式只在“暂停状态 / 主题”变化时重算。原来每秒 setStyleSheet，
    // 在低配机上会拖慢事件循环，导致时钟偶发跳 2 秒。
    if (!m_pauseUiStyled || m_pauseUiPaused != m_paused || m_pauseUiTheme != m_themeKey) {
        const QColor base = m_paused ? m_theme->status_warning : m_theme->status_gap;
        const QColor disabledBg = mixColor(m_theme->status_gap, m_theme->bg, 0.58);
        const QColor disabledText = m_theme->text_secondary;

        m_pauseButton->setStyleSheet(QStringLiteral(
            "QPushButton { background: %1; color: %2; border: none;"
            " border-radius: 6px; padding: 4px 10px; font-weight: bold; }"
            "QPushButton:disabled { background: %3; color: %4; }")
            .arg(base.name(), m_theme->bg.name(),
                 disabledBg.name(), disabledText.name()));

        if (m_paused) {
            m_pausePill->setStyleSheet(QStringLiteral(
                "QFrame#pausePill { background: rgba(%1,%2,%3,31);"
                " border: 1px solid rgba(%1,%2,%3,87); border-radius: 15px; }"
                "QFrame#pausePill QLabel { color: rgb(%1,%2,%3); background: transparent; }")
                .arg(m_theme->status_warning.red())
                .arg(m_theme->status_warning.green())
                .arg(m_theme->status_warning.blue()));
        }
        m_pauseUiTheme = m_themeKey;
        m_pauseUiPaused = m_paused;
        m_pauseUiStyled = true;
    }

    updateExtendButton();

    if (!m_paused)
        return;

    const QString elapsed = scheduler::formatHms(currentPauseSeconds());
    if (m_pausePillTime->text() != elapsed)
        m_pausePillTime->setText(elapsed);
}

// ---------------------------------------------------------------- 延时面板

void MainWindow::buildExtendPanel()
{
    if (m_extendPanel)
        return;

    m_extendPanel = new QFrame(this);
    m_extendPanel->setObjectName(QStringLiteral("extendPanel"));
    m_extendPanel->setAttribute(Qt::WA_StyledBackground, true);
    m_extendPanel->setFrameShape(QFrame::NoFrame);
    m_extendPanel->setFixedWidth(560);
    m_extendPanel->hide();

    auto *effect = new QGraphicsDropShadowEffect(m_extendPanel);
    effect->setBlurRadius(42);
    effect->setOffset(0, 12);
    effect->setColor(QColor(0, 0, 0, 85));
    m_extendPanel->setGraphicsEffect(effect);

    auto *outer = new QVBoxLayout(m_extendPanel);
    outer->setContentsMargins(24, 22, 24, 18);
    outer->setSpacing(12);

    auto *title = new QLabel(QStringLiteral("延长本场考试"), m_extendPanel);
    title->setObjectName(QStringLiteral("extendTitle"));
    QFont titleFont(QStringLiteral("Microsoft YaHei"));
    titleFont.setPixelSize(26);
    titleFont.setBold(true);
    title->setFont(titleFont);
    outer->addWidget(title);

    m_extendSubtitle = new QLabel(m_extendPanel);
    m_extendSubtitle->setObjectName(QStringLiteral("extendSubtitle"));
    QFont subtitleFont(QStringLiteral("Microsoft YaHei"));
    subtitleFont.setPixelSize(16);
    m_extendSubtitle->setFont(subtitleFont);
    m_extendSubtitle->setWordWrap(true);
    outer->addWidget(m_extendSubtitle);

    m_extendWarning = new QLabel(m_extendPanel);
    m_extendWarning->setObjectName(QStringLiteral("extendWarning"));
    QFont warningFont(QStringLiteral("Microsoft YaHei"));
    warningFont.setPixelSize(14);
    m_extendWarning->setFont(warningFont);
    m_extendWarning->setWordWrap(true);
    m_extendWarning->hide();
    outer->addWidget(m_extendWarning);

    auto *quickRow = new QHBoxLayout;
    quickRow->setSpacing(8);
    const int quickMinutes[] = {1, 2, 5, 10, 30};
    for (int minutes : quickMinutes) {
        auto *button = new QPushButton(QStringLiteral("+%1 分").arg(minutes), m_extendPanel);
        button->setObjectName(QStringLiteral("extendQuick"));
        button->setCursor(Qt::PointingHandCursor);
        button->setFixedHeight(46);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        connect(button, &QPushButton::clicked, this, [this, minutes] {
            applyExtension(minutes);
        });
        quickRow->addWidget(button);
        m_extendQuickButtons.append(button);
    }
    outer->addLayout(quickRow);

    auto *customRow = new QHBoxLayout;
    customRow->setSpacing(10);
    auto *customLabel = new QLabel(QStringLiteral("自定义"), m_extendPanel);
    QFont bodyFont(QStringLiteral("Microsoft YaHei"));
    bodyFont.setPixelSize(15);
    customLabel->setFont(bodyFont);
    m_extendInput = new QLineEdit(QStringLiteral("15"), m_extendPanel);
    m_extendInput->setObjectName(QStringLiteral("extendInput"));
    m_extendInput->setFixedSize(78, 44);
    m_extendInput->setAlignment(Qt::AlignCenter);
    m_extendInput->setValidator(new QIntValidator(1, 60, m_extendInput));
    m_extendInput->setFont(QFont(QStringLiteral("Consolas"), 18));
    auto *minuteLabel = new QLabel(QStringLiteral("分钟"), m_extendPanel);
    minuteLabel->setFont(bodyFont);
    m_extendConfirm = new QPushButton(QStringLiteral("确定"), m_extendPanel);
    m_extendConfirm->setObjectName(QStringLiteral("extendPrimary"));
    m_extendConfirm->setCursor(Qt::PointingHandCursor);
    m_extendConfirm->setFixedSize(88, 40);
    connect(m_extendConfirm, &QPushButton::clicked, this, [this] {
        const int minutes = m_extendInput->text().toInt();
        if (minutes >= 1 && minutes <= 60)
            applyExtension(minutes);
    });
    connect(m_extendInput, &QLineEdit::textChanged, this, [this] {
        updateExtendUi();
    });
    customRow->addWidget(customLabel);
    customRow->addWidget(m_extendInput);
    customRow->addWidget(minuteLabel);
    customRow->addStretch();
    customRow->addWidget(m_extendConfirm);
    outer->addLayout(customRow);

    auto *separator = new QFrame(m_extendPanel);
    separator->setObjectName(QStringLiteral("extendSep"));
    separator->setFixedHeight(1);
    outer->addWidget(separator);

    auto *footerRow = new QHBoxLayout;
    footerRow->setSpacing(8);
    m_extendFooter = new QLabel(m_extendPanel);
    m_extendFooter->setObjectName(QStringLiteral("extendFooter"));
    QFont footerFont(QStringLiteral("Microsoft YaHei"));
    footerFont.setPixelSize(14);
    m_extendFooter->setFont(footerFont);
    m_extendUndo = new QPushButton(QStringLiteral("撤销延时"), m_extendPanel);
    m_extendUndo->setObjectName(QStringLiteral("extendUndo"));
    m_extendUndo->setCursor(Qt::PointingHandCursor);
    m_extendUndo->setFixedHeight(30);
    connect(m_extendUndo, &QPushButton::clicked, this, &MainWindow::undoExtension);
    footerRow->addWidget(m_extendFooter);
    footerRow->addStretch();
    footerRow->addWidget(m_extendUndo);
    outer->addLayout(footerRow);

    applyExtendPanelStyle();
    m_extendPanel->adjustSize();
    m_extendPanel->setFixedHeight(m_extendPanel->sizeHint().height());
}

void MainWindow::applyExtendPanelStyle()
{
    if (!m_extendPanel)
        return;

    const QColor panelBg = theme::isDark(*m_theme)
                               ? mixColor(m_theme->bg, m_theme->text_primary, 0.07)
                               : mixColor(m_theme->bg, QColor(Qt::white), 0.72);
    const QColor inputBg = mixColor(panelBg, m_theme->text_primary, 0.05);
    const QColor border = withAlpha(m_theme->text_secondary, 55);
    const QColor accent = m_theme->status_gap;
    const QColor warning = m_theme->status_warning;

    m_extendPanel->setStyleSheet(QStringLiteral(
        "QFrame#extendPanel { background: %1; border: 1px solid rgba(%2,%3,%4,%5);"
        " border-radius: 20px; }"
        "QFrame#extendPanel QLabel { color: %6; background: transparent; }"
        "QLabel#extendSubtitle, QLabel#extendFooter { color: %7; }"
        "QLabel#extendWarning { color: %8; }"
        "QFrame#extendSep { background: rgba(%2,%3,%4,%5); border: none; }"
        "QPushButton#extendQuick { background: rgba(%9,%10,%11,18);"
        " border: 1px solid rgba(%9,%10,%11,51); border-radius: 11px;"
        " color: rgb(%9,%10,%11); font-weight: bold; font-size: 15px; }"
        "QPushButton#extendQuick:disabled { color: %7;"
        " background: rgba(%9,%10,%11,8); border-color: rgba(%2,%3,%4,30); }"
        "QPushButton#extendPrimary { background: rgb(%9,%10,%11); color: %12;"
        " border: none; border-radius: 10px; font-weight: bold; font-size: 15px; }"
        "QPushButton#extendPrimary:disabled { background: rgba(%9,%10,%11,60);"
        " color: %7; }"
        "QPushButton#extendUndo { background: transparent; border: none; color: rgb(%9,%10,%11);"
        " font-size: 15px; }"
        "QPushButton#extendUndo:disabled { color: %7; }"
        "QLineEdit#extendInput { background: %13; border: 1px solid rgba(%2,%3,%4,%5);"
        " border-radius: 8px; color: %6; font-family: Consolas; font-size: 18px; }")
        .arg(panelBg.name())
        .arg(border.red()).arg(border.green()).arg(border.blue()).arg(border.alpha())
        .arg(m_theme->text_primary.name())
        .arg(m_theme->text_secondary.name())
        .arg(warning.name())
        .arg(accent.red()).arg(accent.green()).arg(accent.blue())
        .arg(m_theme->bg.name())
        .arg(inputBg.name()));

    // 快捷块单独上色：父级 QSS 的 ID 选择器在本机 Qt 上对这几个按钮不总生效，
    // 直接给每个按钮写一份最简单的样式，避免出现“能用但看起来像禁用”的灰字。
    for (QPushButton *button : m_extendQuickButtons) {
        button->setStyleSheet(QStringLiteral(
            "QPushButton { background: rgba(%1,%2,%3,18);"
            " border: 1px solid rgba(%1,%2,%3,51); border-radius: 11px;"
            " color: rgb(%1,%2,%3); font-weight: bold; font-size: 15px; }"
            "QPushButton:hover { background: rgba(%1,%2,%3,32); }"
            "QPushButton:disabled { color: %4; background: rgba(%1,%2,%3,8);"
            " border-color: rgba(%1,%2,%3,24); }")
            .arg(accent.red())
            .arg(accent.green())
            .arg(accent.blue())
            .arg(m_theme->text_secondary.name()));
    }
}

void MainWindow::showExtendPanel()
{
    const int index = currentExamIndex();
    if (index < 0 || !m_extendPanel)
        return;

    m_extendPanelExam = index;
    if (m_extendPanel->isVisible()) {
        updateExtendUi();
        return;
    }

    // 先 show 再填内容：updateExtendUi 只处理可见面板，避免隐藏时每秒布局。
    m_extendPanel->show();
    m_extendPanel->raise();
    updateExtendUi();
    qApp->installEventFilter(this);
}

void MainWindow::hideExtendPanel()
{
    if (m_extendPanel)
        m_extendPanel->hide();
    m_extendPanelExam = -1;
    if (qApp)
        qApp->removeEventFilter(this);
}

void MainWindow::updateExtendUi()
{
    updateExtendButton();
    if (!m_extendPanel || !m_extendPanel->isVisible())
        return;

    const int index = currentExamIndex();
    if (index < 0
        || scheduler::getStatus(m_exams, effectiveNow(m_realNow)) != scheduler::State::InProgress) {
        if (m_extendPanel->isVisible())
            hideExtendPanel();
        return;
    }

    if (m_extendPanel->isVisible() && m_extendPanelExam >= 0 && index != m_extendPanelExam) {
        hideExtendPanel();
        return;
    }

    m_extendPanelExam = index;
    const Exam &exam = m_exams.at(index);
    const QDateTime originalEnd = m_originalEnds.value(index, exam.end);
    const int extended = extensionMinutes(index);

    // 副标：语文 · 09:45 - 11:45 → 11:51
    const auto clockText = [](const QDateTime &start, const QDateTime &end) {
        QString endText = end.toString(QStringLiteral("HH:mm"));
        if (end.date() > start.date())
            endText.prepend(QStringLiteral("次日 "));
        return QStringLiteral("%1 - %2").arg(start.toString(QStringLiteral("HH:mm")), endText);
    };
    QString subtitle = QStringLiteral("%1 · %2").arg(exam.subject, clockText(exam.start, originalEnd));
    if (extended > 0)
        subtitle += QStringLiteral(" → %1").arg(exam.end.toString(QStringLiteral("HH:mm")));
    m_extendSubtitle->setText(subtitle);

    const int quickMinutes[] = {1, 2, 5, 10, 30};
    for (int i = 0; i < m_extendQuickButtons.size() && i < 5; ++i) {
        const bool allowed = extended + quickMinutes[i] <= 120;
        m_extendQuickButtons[i]->setEnabled(allowed);
        m_extendQuickButtons[i]->setToolTip(allowed
            ? QString()
            : QStringLiteral("累计延时已达上限（120 分钟）"));
    }

    const int custom = m_extendInput->text().toInt();
    const bool customValid = custom >= 1 && custom <= 60 && extended + custom <= 120;
    m_extendConfirm->setEnabled(customValid);
    m_extendConfirm->setToolTip(customValid ? QString()
        : QStringLiteral("输入 1~60 分钟，且累计不超过 120 分钟"));

    m_extendFooter->setText(QStringLiteral("已延时 %1 分 · 结束时间 %2")
                                .arg(extended)
                                .arg(exam.end.toString(QStringLiteral("HH:mm"))));
    m_extendUndo->setEnabled(extended > 0);

    // 与下一场的关系：只提示，不修改下一场。
    QString warning;
    int nextIndex = -1;
    for (int i = 0; i < m_exams.size(); ++i) {
        if (i == index)
            continue;
        if (m_exams[i].start <= exam.start)
            continue;
        if (nextIndex < 0 || m_exams[i].start < m_exams[nextIndex].start)
            nextIndex = i;
    }
    if (nextIndex >= 0) {
        const Exam &next = m_exams.at(nextIndex);
        if (next.start < exam.end) {
            warning = QStringLiteral("延时后将与下一场「%1 %2」重叠")
                          .arg(next.subject, next.start.toString(QStringLiteral("HH:mm")));
        } else {
            const qint64 gapSeconds = exam.end.secsTo(next.start);
            if (gapSeconds < 30 * 60) {
                warning = QStringLiteral("距下一场「%1 %2」仅剩 %3 分钟")
                              .arg(next.subject, next.start.toString(QStringLiteral("HH:mm")))
                              .arg(std::max<qint64>(0, gapSeconds / 60));
            }
        }
    }
    m_extendWarning->setText(warning);
    m_extendWarning->setVisible(!warning.isEmpty());

    m_extendPanel->adjustSize();
    m_extendPanel->setFixedHeight(m_extendPanel->sizeHint().height());
    m_extendPanel->move(std::max(12, width() - m_extendPanel->width() - 12), 52);
}

void MainWindow::updateExtendButton()
{
    if (!m_extendButton)
        return;
    const bool canExtend = currentExamIndex() >= 0;
    if (m_extendButton->isEnabled() != canExtend)
        m_extendButton->setEnabled(canExtend);
    const QString tip = canExtend
                            ? QStringLiteral("延长当前这场考试的结束时间")
                            : QStringLiteral("只有考试进行中才能延时");
    if (m_extendButton->toolTip() != tip)
        m_extendButton->setToolTip(tip);
}

int MainWindow::currentExamIndex() const
{
    int index = -1;
    const QDateTime base = m_realNow.isValid()
                               ? m_realNow
                               : (m_hasFixedNow ? m_fixedNow : m_timeSync.now());
    scheduler::getStatus(m_exams, effectiveNow(base), &index);
    return index;
}

int MainWindow::extensionMinutes(int index) const
{
    if (index < 0 || index >= m_exams.size() || !m_originalEnds.contains(index))
        return 0;
    const qint64 seconds = std::max<qint64>(0, m_originalEnds.value(index).secsTo(m_exams[index].end));
    return int(seconds / 60);
}

int MainWindow::currentExtensionMinutes() const
{
    return extensionMinutes(currentExamIndex());
}

void MainWindow::applyExtension(int minutes, bool persist)
{
    const int index = currentExamIndex();
    if (index < 0 || minutes < 1 || minutes > 60)
        return;

    const int total = extensionMinutes(index);
    if (total + minutes > 120) {
        updateExtendUi();
        return;
    }

    const QDateTime oldEnd = m_exams[index].end;
    if (!m_originalEnds.contains(index))
        m_originalEnds.insert(index, oldEnd);
    const QDateTime newEnd = oldEnd.addSecs(minutes * 60);
    m_exams[index].end = newEnd;

    // 诊断/编辑器重开时也看到新时间，但不改变文件里的其它字段。
    for (Exam &exam : m_lastLoad.exams) {
        if (exam.subject == m_exams[index].subject && exam.start == m_exams[index].start)
            exam.end = newEnd;
    }

    clearRingQueue();     // 已响过的 key 保留，避免延时后旧提醒重响

    if (persist) {
        writeEventLog(QStringLiteral("延时考试：%1 %2，结束时间 %3 -> %4，本次累计 %5 分")
                          .arg(m_exams[index].subject,
                               m_exams[index].start.toString(QStringLiteral("yyyy-MM-dd HH:mm")),
                               oldEnd.toString(QStringLiteral("HH:mm")),
                               newEnd.toString(QStringLiteral("HH:mm")))
                          .arg(total + minutes));
    }

    if (persist) {
        const QString path = m_lastLoad.info.usedPath.isEmpty()
                                 ? examFilePrimaryPath()
                                 : m_lastLoad.info.usedPath;
        if (path.isEmpty() || !QFileInfo::exists(path)) {
            QMessageBox::information(
                this, QStringLiteral("延时"),
                QStringLiteral("当前没有 exams.json，延时只在本次运行生效。"));
        } else {
            QString error;
            if (!saveExamEnd(path, m_exams[index].subject, m_exams[index].start, newEnd, &error))
                QMessageBox::warning(this, QStringLiteral("延时未能保存"), error);
        }
    }

    updatePauseUi();
    updateExtendUi();
    tick();
}

void MainWindow::undoExtension()
{
    const int index = currentExamIndex();
    if (index < 0 || !m_originalEnds.contains(index))
        return;

    const QDateTime originalEnd = m_originalEnds.take(index);
    const QDateTime changedEnd = m_exams[index].end;
    m_exams[index].end = originalEnd;

    for (Exam &exam : m_lastLoad.exams) {
        if (exam.subject == m_exams[index].subject && exam.start == m_exams[index].start)
            exam.end = originalEnd;
    }

    clearRingQueue();
    writeEventLog(QStringLiteral("撤销延时：%1 %2，结束时间 %3 -> %4")
                      .arg(m_exams[index].subject,
                           m_exams[index].start.toString(QStringLiteral("yyyy-MM-dd HH:mm")),
                           changedEnd.toString(QStringLiteral("HH:mm")),
                           originalEnd.toString(QStringLiteral("HH:mm"))));

    const QString path = m_lastLoad.info.usedPath.isEmpty()
                             ? examFilePrimaryPath()
                             : m_lastLoad.info.usedPath;
    if (!path.isEmpty() && QFileInfo::exists(path)) {
        QString error;
        if (!saveExamEnd(path, m_exams[index].subject, m_exams[index].start,
                         originalEnd, &error))
            QMessageBox::warning(this, QStringLiteral("撤销延时未能保存"), error);
    }

    updatePauseUi();
    updateExtendUi();
    tick();
}

void MainWindow::setDebugExtension(int minutes)
{
    applyExtension(minutes, false);
    showExtendPanel();
}

void MainWindow::setInputLogging(bool enabled)
{
    m_inputLogEnabled = enabled;
    if (!enabled) {
        removeEventFilter(this);
        if (m_inputLogFile.isOpen())
            m_inputLogFile.close();
        return;
    }

    // 日志优先放 exe 同目录；写不了就退到 TEMP
    QString path = QCoreApplication::applicationDirPath()
                   + QStringLiteral("/exam_clock_input.log");
    rotateLogIfNeeded(path);
    m_inputLogFile.setFileName(path);
    if (!m_inputLogFile.open(QIODevice::Append | QIODevice::Text)) {
        path = QDir::tempPath() + QStringLiteral("/exam_clock_input.log");
        rotateLogIfNeeded(path);
        m_inputLogFile.setFileName(path);
        if (!m_inputLogFile.open(QIODevice::Append | QIODevice::Text)) {
            m_inputLogEnabled = false;
            return;
        }
    }

    // 标题上标出来，免得忘了自己还开着诊断模式
    setWindowTitle(QStringLiteral("考试时钟  v%1（输入诊断）").arg(appversion::text()));

    writeInputLog(QStringLiteral("================ 输入诊断开始 v%1 ================")
                      .arg(appversion::text()));
    writeInputLog(QStringLiteral("日志文件：%1").arg(path));

    const QList<const QInputDevice *> devices = QInputDevice::devices();
    for (const QInputDevice *device : devices) {
        writeInputLog(QStringLiteral("输入设备：%1 | 类型=%2 | systemId=%3")
                          .arg(device->name(), inputDeviceTypeName(device->type()))
                          .arg(device->systemId()));
    }
    writeInputLog(QStringLiteral("说明：只记录本程序窗口收到的输入。"
                                 "如果幽灵点触期间这份日志为空，说明那些点触没有经过本程序。"));

    installEventFilter(this);
    m_moveLogClock.start();

}

void MainWindow::writeInputLog(const QString &line)
{
    if (!m_inputLogFile.isOpen())
        return;
    const QString stamp =
        QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz"));
    m_inputLogFile.write(QStringLiteral("[%1] %2\n").arg(stamp, line).toUtf8());
    m_inputLogFile.flush();     // 立刻落盘，程序被强杀也不丢最后几条
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    // 延时浮层的“点外面关闭”。不装遮罩，中心倒计时继续可见、继续走。
    if (m_extendPanel && m_extendPanel->isVisible()
        && event->type() == QEvent::MouseButtonPress) {
        auto *clicked = qobject_cast<QWidget *>(watched);
        const bool inPanel = clicked
                             && (clicked == m_extendPanel
                                 || m_extendPanel->isAncestorOf(clicked));
        const bool onExtendButton = clicked
                                    && (clicked == m_extendButton
                                        || m_extendButton->isAncestorOf(clicked));
        if (clicked && !inPanel && !onExtendButton)
            hideExtendPanel();
    }

    if (m_inputLogEnabled && watched == this) {
        switch (event->type()) {
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonRelease:
        case QEvent::MouseButtonDblClick: {
            auto *mouse = static_cast<QMouseEvent *>(event);
            const QString what =
                (event->type() == QEvent::MouseButtonPress)     ? QStringLiteral("鼠标按下")
                : (event->type() == QEvent::MouseButtonRelease) ? QStringLiteral("鼠标抬起")
                                                                : QStringLiteral("鼠标双击");
            const QPointingDevice *device = mouse->pointingDevice();
            writeInputLog(QStringLiteral("%1 | 位置=(%2,%3) | 全局=(%4,%5) | 按键=%6 | 设备=%7[%8]")
                              .arg(what)
                              .arg(mouse->position().x(), 0, 'f', 1)
                              .arg(mouse->position().y(), 0, 'f', 1)
                              .arg(mouse->globalPosition().x(), 0, 'f', 1)
                              .arg(mouse->globalPosition().y(), 0, 'f', 1)
                              .arg(int(mouse->button()))
                              .arg(device ? device->name() : QStringLiteral("未知"),
                                   device ? inputDeviceTypeName(device->type())
                                          : QStringLiteral("未知")));
            break;
        }
        case QEvent::MouseMove: {
            auto *mouse = static_cast<QMouseEvent *>(event);
            const bool pressed = (mouse->buttons() != Qt::NoButton);
            // 没按键的移动量太大，限流到每秒最多 5 条
            if (!pressed && m_moveLogClock.isValid() && m_moveLogClock.elapsed() < 200)
                break;
            if (!pressed)
                m_moveLogClock.restart();
            const QPointingDevice *device = mouse->pointingDevice();
            writeInputLog(QStringLiteral("鼠标移动%1 | 位置=(%2,%3) | 设备=%4[%5]")
                              .arg(pressed ? QStringLiteral("(按住)") : QString())
                              .arg(mouse->position().x(), 0, 'f', 1)
                              .arg(mouse->position().y(), 0, 'f', 1)
                              .arg(device ? device->name() : QStringLiteral("未知"),
                                   device ? inputDeviceTypeName(device->type())
                                          : QStringLiteral("未知")));
            break;
        }
        case QEvent::Wheel: {
            auto *wheel = static_cast<QWheelEvent *>(event);
            writeInputLog(QStringLiteral("滚轮 | 位置=(%1,%2) | delta=%3,%4")
                              .arg(wheel->position().x(), 0, 'f', 1)
                              .arg(wheel->position().y(), 0, 'f', 1)
                              .arg(wheel->angleDelta().x())
                              .arg(wheel->angleDelta().y()));
            break;
        }
        case QEvent::TouchBegin:
        case QEvent::TouchUpdate:
        case QEvent::TouchEnd:
        case QEvent::TouchCancel: {
            auto *touch = static_cast<QTouchEvent *>(event);
            QStringList points;
            for (const QEventPoint &point : touch->points()) {
                points << QStringLiteral("(%1,%2)")
                              .arg(point.position().x(), 0, 'f', 1)
                              .arg(point.position().y(), 0, 'f', 1);
            }
            writeInputLog(QStringLiteral("触摸事件 | 点数=%1 %2")
                              .arg(touch->points().size())
                              .arg(points.join(QStringLiteral(" "))));
            break;
        }
        case QEvent::WindowActivate:
            writeInputLog(QStringLiteral("窗口激活"));
            break;
        case QEvent::WindowDeactivate:
            writeInputLog(QStringLiteral("窗口失活"));
            break;
        default:
            break;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void MainWindow::loadData()
{
    m_lastLoad = loadExamFileAuto();
    const ExamFile &file = m_lastLoad;

    m_exams = file.exams;
    m_examName = file.examName.isEmpty() ? QStringLiteral("考试时钟") : file.examName;
    m_errorText = file.errorText;

    // 延时记录和“已响过”的铃声都是运行期状态：重新加载后从文件里的 end 重新开始。
    m_originalEnds.clear();
    m_rungKeys.clear();
    if (m_extendPanel)
        hideExtendPanel();

    // exams.json 的 theme 字段 -> 配色。未知值统一回落浅色。
    setTheme(file.themeName);
    syncThemeCombo();
    m_ringtone.setPaths(file.ringtone);
    m_ringtone.setDisabled(file.ringtoneDisabled);

    // 重新加载后只重设基线：不要让“新增/修改考试”在保存瞬间误响开考/结束铃
    m_hasLastTick = false;
    clearRingQueue();

    // 每次加载都追加一行日志，出问题时可以直接看历史
    writeDiagnosticLog(file);

    qInfo().noquote() << QStringLiteral("[%1] %2 -> %3 场考试")
                             .arg(examcode::tag(file.errorCode),
                                  file.info.usedPath.isEmpty() ? QStringLiteral("(未找到)")
                                                               : file.info.usedPath)
                             .arg(m_exams.size());

    // 启动时如果读不到文件，等窗口画出来再弹诊断框（带上错误码和查找路径）
    if (m_firstLoad) {
        m_firstLoad = false;
        if (examcode::isFatal(file.errorCode)) {
            QTimer::singleShot(400, this, [this] {
                QMessageBox::critical(
                    this, QStringLiteral("无法读取 exams.json（%1）")
                              .arg(examcode::tag(m_lastLoad.errorCode)),
                    buildDiagnosticText(m_lastLoad));
            });
        }
    }
}

void MainWindow::tick()
{
    const QDateTime realNow = m_hasFixedNow ? m_fixedNow : m_timeSync.now();
    m_realNow = realNow;

    // 暂停不是一堆 if(paused)：把整条时间轴整体后移，倒计时、进度、
    // 日程状态和铃声检测都自动按同一条有效时间轴工作。
    const QDateTime now = effectiveNow(realNow);
    m_data = scheduler::buildDisplay(m_exams, now, m_examName);
    m_data.errorText = m_errorText;
    // 右上角时钟永远显示真实时间，暂停时也照走。
    m_data.clockText = realNow.toString(QStringLiteral("HH:mm:ss"));

    // 延时后进度文字追加提示（次要色，不抢眼）；暂停态画的是另一段文案。
    const int extendedNow = currentExtensionMinutes();
    if (extendedNow > 0)
        m_data.progressText += QStringLiteral(" · 已延时 %1 分").arg(extendedNow);

    // ---- 铃声：按“这场考试跨过了哪个时刻”检测，不再依赖全局状态跳变 ----
    if (m_hasLastTick && !m_paused) {
        // 用毫秒判断：定时器若在整秒前 1ms 提前触发，也算同一秒内的小空档，
        // 不能因为 secsTo() 截断成 0 而把这一秒内的事件丢掉。
        const qint64 gap = m_lastTick.msecsTo(now);
        if (gap <= 0) {
            clearRingQueue();                 // 时钟回拨：重设基线，不补铃
        } else if (gap <= kMaxCatchUpMs) {
            enqueueRings(scheduler::detectRingEvents(m_exams, m_lastTick, now));
        } else {
            // 睡眠/卡死超过 30 秒：不补睡醒前的旧铃，避免突然连响
            clearRingQueue();
        }
    }
    m_lastTick = now;
    m_hasLastTick = true;

    updatePauseUi();
    // 延时面板隐藏时只更新按钮可用状态；不要每秒对隐藏面板做 adjustSize，
    // 低配机器上那会拖慢事件循环，造成倒计时跳秒。
    if (m_extendPanel && m_extendPanel->isVisible())
        updateExtendUi();
    update();     // 只重绘，不做别的
    scheduleNextTick();
}

void MainWindow::scheduleNextTick()
{
    if (!m_timer)
        return;
    if (m_hasFixedNow) {
        m_timer->stop();                      // 调试固定时间：不再自动走
        return;
    }

    // 按“校正后的时间轴”对齐到下一个整秒，而不是系统时钟：
    // 网络授时把基准重置后，显示秒的跳变点可能落在非整毫秒位置。
    const QDateTime now = m_timeSync.now();
    int delay = 1000 - now.time().msec();
    if (delay <= 0)
        delay = 1000;
    m_timer->start(delay);
}

void MainWindow::clearRingQueue()
{
    m_ringQueue.clear();
    if (m_ringTimer)
        m_ringTimer->stop();
}

void MainWindow::enqueueRings(const QVector<scheduler::RingEvent> &events)
{
    for (const scheduler::RingEvent &event : events) {
        if (m_ringQueue.size() >= kMaxRingQueue)
            break;
        // 延时会让提醒时刻整体后移；已经响过的那一档不能因为 end 变了再响一次。
        const QString key = QStringLiteral("%1:%2").arg(event.examIndex).arg(event.kind);
        if (m_rungKeys.contains(key))
            continue;
        m_rungKeys.insert(key);
        m_ringQueue.append(event.kind);
    }
    playNextRing();
}

void MainWindow::playNextRing()
{
    if (m_ringQueue.isEmpty())
        return;
    if (m_ringTimer && m_ringTimer->isActive())
        return;                              // 上一个铃还在排队间隔里

    const QString kind = m_ringQueue.takeFirst();
    m_ringtone.play(kind);

    if (!m_ringQueue.isEmpty() && m_ringTimer)
        m_ringTimer->start();
}

// ------------------------------------------------------------------ 菜单栏

void MainWindow::buildToolBar()
{
    // 原本用的是 QMenuBar，但在这台机器上 QMenuBar::setStyleSheet() 会让整个进程
    // 卡死在样式计算里（最小复现同样卡死，CPU 0%）。QPushButton 完全正常，
    // 所以这里用一条按钮栏代替菜单栏，功能一样、还能更显眼。
    m_toolBar = new QWidget(this);
    m_toolBar->setObjectName(QStringLiteral("toolBar"));
    m_toolBar->setAttribute(Qt::WA_StyledBackground, true);

    auto *layout = new QHBoxLayout(m_toolBar);
    layout->setContentsMargins(12, 5, 12, 5);
    layout->setSpacing(10);

    auto *editButton = new QPushButton(QStringLiteral("编辑考试安排"), m_toolBar);
    editButton->setShortcut(QKeySequence(QStringLiteral("Ctrl+E")));
    editButton->setCursor(Qt::PointingHandCursor);
    editButton->setMinimumHeight(30);
    connect(editButton, &QPushButton::clicked, this, &MainWindow::openEditor);

    // 主题、历史版本依次夹在“编辑”和“文件诊断”之间；诊断因此变成第四个按钮。
    m_themeCombo = new QComboBox(m_toolBar);
    m_themeCombo->setObjectName(QStringLiteral("themeCombo"));
    m_themeCombo->setCursor(Qt::PointingHandCursor);
    m_themeCombo->setMinimumHeight(30);
    m_themeCombo->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_themeCombo->addItem(QStringLiteral("主题：浅色"), QStringLiteral("light"));
    m_themeCombo->addItem(QStringLiteral("主题：深色"), QStringLiteral("dark"));
    m_themeCombo->addItem(QStringLiteral("主题：青植·绿"), QStringLiteral("green"));
    m_themeCombo->addItem(QStringLiteral("主题：霓虹夜·黑"), QStringLiteral("black"));
    m_themeCombo->addItem(QStringLiteral("主题：晴空·蓝"), QStringLiteral("blue"));
    connect(m_themeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onThemeChanged);

    auto *historyButton = new QPushButton(QStringLiteral("历史版本"), m_toolBar);
    historyButton->setCursor(Qt::PointingHandCursor);
    historyButton->setMinimumHeight(30);
    connect(historyButton, &QPushButton::clicked, this, &MainWindow::showHistory);

    auto *diagButton = new QPushButton(QStringLiteral("文件诊断"), m_toolBar);
    diagButton->setCursor(Qt::PointingHandCursor);
    diagButton->setMinimumHeight(30);
    connect(diagButton, &QPushButton::clicked, this, &MainWindow::showDiagnostics);

    layout->addWidget(editButton);
    layout->addWidget(m_themeCombo);
    layout->addWidget(historyButton);
    layout->addWidget(diagButton);

    // 右侧暂停组：先弹性空隙，再胶囊，最后固定宽度按钮。
    // 这样左侧四个按钮位置不动，胶囊出现/消失也不会让按钮跳动。
    layout->addStretch();

    m_pausePill = new QFrame(m_toolBar);
    m_pausePill->setObjectName(QStringLiteral("pausePill"));
    m_pausePill->setFixedHeight(30);
    m_pausePill->setVisible(false);
    auto *pillLayout = new QHBoxLayout(m_pausePill);
    pillLayout->setContentsMargins(12, 0, 12, 0);
    pillLayout->setSpacing(6);
    auto *pauseText = new QLabel(QStringLiteral("已暂停"), m_pausePill);
    QFont pauseTextFont(QStringLiteral("Microsoft YaHei"));
    pauseTextFont.setPixelSize(13);
    pauseTextFont.setBold(true);
    pauseText->setFont(pauseTextFont);
    m_pausePillTime = new QLabel(QStringLiteral("00:00:00"), m_pausePill);
    QFont pauseTimeFont(QStringLiteral("Consolas"));
    pauseTimeFont.setPixelSize(15);
    pauseTimeFont.setBold(true);
    m_pausePillTime->setFont(pauseTimeFont);
    pillLayout->addWidget(pauseText);
    pillLayout->addWidget(m_pausePillTime);

    m_pauseButton = new QPushButton(QStringLiteral("暂停"), m_toolBar);
    m_pauseButton->setCursor(Qt::PointingHandCursor);
    m_pauseButton->setFixedWidth(92);
    m_pauseButton->setMinimumHeight(30);
    connect(m_pauseButton, &QPushButton::clicked, this, &MainWindow::togglePause);

    // 最右侧是「延时」；暂停按钮因此左移一位。
    m_extendButton = new QPushButton(QStringLiteral("延时"), m_toolBar);
    m_extendButton->setCursor(Qt::PointingHandCursor);
    m_extendButton->setFixedWidth(76);
    m_extendButton->setMinimumHeight(30);
    connect(m_extendButton, &QPushButton::clicked, this, [this] {
        if (m_extendPanel && m_extendPanel->isVisible())
            hideExtendPanel();
        else
            showExtendPanel();
    });

    layout->addWidget(m_pausePill);
    layout->addWidget(m_pauseButton);
    layout->addWidget(m_extendButton);

    buildExtendPanel();

    m_toolBar->setGeometry(0, 0, width(), kToolBarHeight);
    syncThemeCombo();
    applyToolBarStyle();
    updatePauseUi();
    updateExtendButton();
}

void MainWindow::applyToolBarStyle()
{
    if (!m_toolBar)
        return;
    // 工具栏透明，让主题背景渐变透上来；按钮统一用主题的间隙色。
    const QColor disabledBg = mixColor(m_theme->status_gap, m_theme->bg, 0.58);
    m_toolBar->setStyleSheet(QStringLiteral(
        "QWidget#toolBar { background: transparent; }"
        "QPushButton { background: %1; color: %2; border: none;"
        " border-radius: 6px; padding: 4px 18px; font-weight: bold; }"
        "QPushButton:hover { background: %3; color: %4; }"
        "QPushButton:disabled { background: %5; color: %6; }")
        .arg(m_theme->status_gap.name(), m_theme->bg.name(),
             m_theme->text_primary.name(), m_theme->bg.name(),
             disabledBg.name(), m_theme->text_secondary.name()));

    // QComboBox 不参与上面的 QSS：本机 Qt 6.12 对“QComboBox + 下拉项”样式表
    // 会在窗口创建阶段卡死（和 QMenuBar 同类问题）。这里改用调色板 + 字体，
    // 保留原生下拉，只让文字/底色跟随主题。
    if (m_extendPanel)
        applyExtendPanelStyle();

    if (m_themeCombo) {
        QPalette palette = m_themeCombo->palette();
        palette.setColor(QPalette::Base, m_theme->bg);
        palette.setColor(QPalette::Text, m_theme->text_primary);
        palette.setColor(QPalette::Button, m_theme->status_gap);
        palette.setColor(QPalette::ButtonText, m_theme->bg);
        palette.setColor(QPalette::Highlight, m_theme->status_gap);
        palette.setColor(QPalette::HighlightedText, m_theme->bg);
        m_themeCombo->setPalette(palette);
        QFont comboFont = m_themeCombo->font();
        comboFont.setBold(true);
        m_themeCombo->setFont(comboFont);
        // 只给 QComboBox 本体上色；不要再写 ::drop-down / QAbstractItemView，
        // 那些选择器会触发本机 Qt 的样式递归卡死。
        m_themeCombo->setStyleSheet(QStringLiteral(
            "QComboBox { background: %1; color: %2; border: none;"
            " border-radius: 6px; padding: 4px 18px; font-weight: bold; }")
            .arg(m_theme->status_gap.name(), m_theme->bg.name()));
    }
}

void MainWindow::syncThemeCombo()
{
    if (!m_themeCombo)
        return;
    const int index = m_themeCombo->findData(m_themeKey);
    if (index < 0)
        return;
    const QSignalBlocker blocker(m_themeCombo);
    m_themeCombo->setCurrentIndex(index);
}

void MainWindow::onThemeChanged(int index)
{
    if (!m_themeCombo || index < 0)
        return;
    const QString key = m_themeCombo->itemData(index).toString();
    if (key == m_themeKey)
        return;

    // 先切换画面，再尝试写回 exams.json；写失败时主题仍可在本次运行使用。
    setTheme(key);
    m_lastLoad.themeName = key;

    const QString path = m_lastLoad.info.usedPath.isEmpty()
                             ? examFilePrimaryPath()
                             : m_lastLoad.info.usedPath;
    if (path.isEmpty() || !QFileInfo::exists(path)) {
        QMessageBox::information(
            this, QStringLiteral("主题"),
            QStringLiteral("当前没有 exams.json，主题只在本次运行生效。"));
        return;
    }

    QString error;
    if (!saveThemeName(path, key, &error))
        QMessageBox::warning(this, QStringLiteral("主题未能保存"), error);
}

void MainWindow::openEditor()
{
    // 找到了就用找到的那份；没找到就指向第一候选（exe 同目录），保存时会新建
    const QString path = m_lastLoad.info.usedPath.isEmpty()
                             ? examFilePrimaryPath()
                             : m_lastLoad.info.usedPath;
    ExamEditor editor(path, this);
    connect(&editor, &ExamEditor::saved, this, [this] {
        loadData();     // 重新读：考试、主题、铃声都可能变了
        tick();
    });
    editor.exec();
}

void MainWindow::showHistory()
{
    HistoryDialog dialog(*m_theme, this);
    dialog.exec();
}

void MainWindow::showDiagnostics()
{
    QMessageBox::information(this, QStringLiteral("文件诊断"),
                             buildDiagnosticText(m_lastLoad));
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (m_toolBar)
        m_toolBar->setGeometry(0, 0, width(), kToolBarHeight);
    if (m_extendPanel && m_extendPanel->isVisible())
        m_extendPanel->move(std::max(12, width() - m_extendPanel->width() - 12), 52);
}

// ---------------------------------------------------------------- 字体与颜色

QFont MainWindow::uiFont(double pixelSize, bool bold) const
{
    QFont font(QStringLiteral("Microsoft YaHei"));
    font.setPixelSize(qRound(pixelSize * m_scale));   // 像素字号，不用 pt
    font.setBold(bold);
    return font;
}

QFont MainWindow::numFont(double pixelSize, bool bold) const
{
    // 数字等宽：时钟/倒计时跳秒时宽度不变，不会左右抖
    QFont font(QStringLiteral("Consolas"));
    font.setPixelSize(qRound(pixelSize * m_scale));
    font.setBold(bold);
    return font;
}

QColor MainWindow::colorFor(const QString &kind) const
{
    // C++ 版的 COLOR_FIELD：语义名 -> 主题字段，界面代码里不出现色值
    if (kind == QLatin1String("text_primary"))   return m_theme->text_primary;
    if (kind == QLatin1String("text_secondary")) return m_theme->text_secondary;
    if (kind == QLatin1String("normal"))         return m_theme->status_normal;
    if (kind == QLatin1String("warning"))        return m_theme->status_warning;
    if (kind == QLatin1String("urgent"))         return m_theme->status_urgent;
    if (kind == QLatin1String("gap"))            return m_theme->status_gap;
    if (kind == QLatin1String("progress_fill"))  return m_theme->progress_fill;
    return m_theme->text_primary;
}

void MainWindow::drawText(QPainter &painter, const QString &text, double x, double y,
                          const QFont &font, const QColor &color, Qt::Alignment anchor) const
{
    painter.setFont(font);
    painter.setPen(color);

    // Tk 的 anchor 按文字外框居中；这里用 font metrics 换算出基线位置，
    // 让 (x, y) 的语义和 Python 版一致（直接用 AlignCenter 会差半个行高）
    const QFontMetricsF metrics(font);
    const double width = metrics.horizontalAdvance(text);
    double left = x;
    if (anchor & Qt::AlignHCenter)
        left -= width / 2.0;
    else if (anchor & Qt::AlignRight)
        left -= width;
    const double baseline = y + (metrics.ascent() - metrics.descent()) / 2.0;
    painter.drawText(QPointF(left, baseline), text);
}

void MainWindow::drawGradientText(QPainter &painter, const QString &text, double x, double y,
                                  const QFont &font, const QColor &from, const QColor &to,
                                  Qt::Alignment anchor) const
{
    const QFontMetricsF metrics(font);
    const double width = metrics.horizontalAdvance(text);
    double left = x;
    if (anchor & Qt::AlignHCenter)
        left -= width / 2.0;
    else if (anchor & Qt::AlignRight)
        left -= width;

    QLinearGradient gradient(left, y, left + width, y);
    gradient.setColorAt(0.0, from);
    gradient.setColorAt(1.0, to.isValid() ? to : from);

    const double baseline = y + (metrics.ascent() - metrics.descent()) / 2.0;
    painter.setFont(font);
    painter.setPen(QPen(QBrush(gradient), 1.0));
    painter.drawText(QPointF(left, baseline), text);
}

// -------------------------------------------------------------------- 背景

void MainWindow::drawBackdrop(QPainter &painter)
{
    // 浅色/深色是原有主题，保持原来的平铺底色，避免主题化改动把它们染成蓝/紫；
    // 只有新增的绿/黑/蓝三套走渐变 + 光雾。
    if (m_themeKey == QLatin1String("light") || m_themeKey == QLatin1String("dark")) {
        painter.fillRect(rect(), m_theme->bg);
        return;
    }

    const bool dark = theme::isDark(*m_theme);

    QLinearGradient background(0, 0, width(), height());
    background.setColorAt(0.0, m_theme->bg);
    background.setColorAt(0.55, mixColor(m_theme->bg, m_theme->accent_secondary, 0.18));
    background.setColorAt(1.0, m_theme->bg_gradient_end);
    painter.fillRect(rect(), background);

    if (!dark)
        return;

    const auto glow = [&](double cx, double cy, double radius, const QColor &color, int alpha) {
        QRadialGradient gradient(QPointF(cx, cy), radius);
        gradient.setColorAt(0.0, withAlpha(color, alpha));
        gradient.setColorAt(1.0, withAlpha(color, 0));
        painter.fillRect(rect(), gradient);
    };
    glow(width() * 0.12, height() * 0.10, width() * 0.72,
         m_theme->status_normal, 64);
    glow(width() * 0.92, height() * 0.08, width() * 0.58,
         m_theme->accent_secondary, 54);
    glow(width() * 0.55, height() * 0.92, width() * 0.55,
         m_theme->status_gap, 28);
}

void MainWindow::drawDecorations(QPainter &painter)
{
    // 原有浅色/深色不加额外光雾/网格，保持原观感。
    if (m_themeKey == QLatin1String("light") || m_themeKey == QLatin1String("dark"))
        return;

    const bool dark = theme::isDark(*m_theme);

    if (dark) {
        // 64px 网格只保留上半部，模仿设计稿里被径向遮罩淡出的效果。
        painter.save();
        painter.setClipRect(QRectF(0, 0, S(kDesignW), S(660)));
        painter.setPen(QPen(QColor(255, 255, 255, 12), 1.0));
        for (double x = 0; x <= kDesignW; x += 64)
            painter.drawLine(QPointF(S(x), 0), QPointF(S(x), S(660)));
        for (double y = 0; y <= 660; y += 64)
            painter.drawLine(QPointF(0, S(y)), QPointF(S(kDesignW), S(y)));
        painter.restore();
        return;
    }

    // 浅色主题：三团柔光 + 右下同心圆环
    const auto blob = [&](double cx, double cy, double radius,
                          const QColor &color, int alpha) {
        QRadialGradient gradient(QPointF(S(cx), S(cy)), S(radius));
        gradient.setColorAt(0.0, withAlpha(color, alpha));
        gradient.setColorAt(1.0, withAlpha(color, 0));
        painter.fillRect(QRectF(S(cx - radius), S(cy - radius),
                                S(radius * 2), S(radius * 2)),
                         gradient);
    };
    blob(60, 80, 560, m_theme->progress_fill, 44);
    blob(1880, 30, 520, m_theme->progress_fill_end, 40);
    blob(30, 1030, 460, m_theme->status_gap, 28);

    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(withAlpha(m_theme->progress_fill, 42), S(2)));
    painter.drawEllipse(QPointF(S(1780), S(1000)), S(210), S(210));
    painter.setPen(QPen(withAlpha(m_theme->status_gap, 30), S(2)));
    painter.drawEllipse(QPointF(S(1780), S(1000)), S(280), S(280));
}

void MainWindow::drawGradientRule(QPainter &painter, double y, double thickness) const
{
    QLinearGradient gradient(0, 0, S(kDesignW), 0);
    const QColor start = m_theme->progress_fill;
    const QColor end = m_theme->progress_fill_end;
    gradient.setColorAt(0.0, withAlpha(start, 0));
    gradient.setColorAt(0.12, start);
    gradient.setColorAt(0.55, end);
    gradient.setColorAt(0.88, start);
    gradient.setColorAt(1.0, withAlpha(start, 0));
    painter.setPen(QPen(QBrush(gradient), S(thickness)));
    painter.drawLine(QPointF(0, S(y)), QPointF(S(kDesignW), S(y)));
}

// -------------------------------------------------------------------- 三段式

void MainWindow::drawTopBar(QPainter &painter)
{
    const double y = S(kTopBarH / 2.0);          // 108 高的条里垂直居中
    const double left = S(60);
    const double right = S(kDesignW - 60);
    const double gap = S(40);

    const QFont nameFont = uiFont(48, true);
    const QFont dateFont = uiFont(48);
    // 空状态中心已有大号北京时间，右上角降级为灰色、不加粗，避免两个时钟抢视线
    const QFont clockFont = numFont(48, !m_data.clockMode);

    // 右侧时钟先占位，错误提示放在时钟左边
    const QFontMetricsF clockMetrics(clockFont);
    const double clockLeft = right - clockMetrics.horizontalAdvance(m_data.clockText);
    double leftZoneRight = clockLeft - gap;

    if (!m_data.errorText.isEmpty()) {
        const QFont errorFont = uiFont(36, true);
        const QFontMetricsF errorMetrics(errorFont);
        // 错误提示最多占左侧区域的一半多一点，避免把考试名称完全挤掉
        const double maxErrorWidth =
            std::min(S(720), std::max(S(160), (clockLeft - left - 2 * gap) * 0.55));
        const QString errorText = errorMetrics.elidedText(
            m_data.errorText, Qt::ElideRight, maxErrorWidth);
        const double errorWidth = errorMetrics.horizontalAdvance(errorText);
        drawText(painter, errorText, clockLeft - gap, y, errorFont,
                 m_theme->status_urgent, Qt::AlignRight);
        leftZoneRight = clockLeft - gap - errorWidth - gap;
    }
    leftZoneRight = std::max(left, leftZoneRight);

    // 左侧：考试名称 + 日期。空间不够时先省略考试名称，极端情况下再省略日期。
    const double available = leftZoneRight - left;
    const QFontMetricsF nameMetrics(nameFont);
    const QFontMetricsF dateMetrics(dateFont);
    QString name = m_data.examName;
    QString date = m_data.dateText;
    double nameWidth = 0.0;

    if (available <= 0.0) {
        name.clear();
        date.clear();
    } else if (dateMetrics.horizontalAdvance(date) + gap >= available) {
        name.clear();
        date = dateMetrics.elidedText(date, Qt::ElideRight, available);
    } else {
        name = nameMetrics.elidedText(name, Qt::ElideRight,
                                      available - dateMetrics.horizontalAdvance(date) - gap);
        nameWidth = nameMetrics.horizontalAdvance(name);
    }

    if (!name.isEmpty())
        drawText(painter, name, left, y, nameFont, m_theme->text_primary, Qt::AlignLeft);
    if (!date.isEmpty()) {
        const double dateX = left + (name.isEmpty() ? 0.0 : nameWidth + gap);
        drawText(painter, date, dateX, y, dateFont,
                 m_theme->text_secondary, Qt::AlignLeft);
    }

    // 右：当前时间（等宽字体，右对齐到距右边 60px）
    drawText(painter, m_data.clockText, right, y, clockFont,
             m_data.clockMode ? m_theme->text_secondary : m_theme->text_primary,
             Qt::AlignRight);

    // 顶部分隔线：3px 渐变细线，两端透明
    drawGradientRule(painter, kTopBarH, 3);
}

void MainWindow::drawMain(QPainter &painter)
{
    const double cx = S(kDesignW / 2.0);
    const bool dark = theme::isDark(*m_theme);

    // 科目名 100px，字距按设计稿 14px
    QFont subjectFont = uiFont(100, true);
    subjectFont.setLetterSpacing(QFont::AbsoluteSpacing, S(14));
    drawText(painter, m_data.subject, cx, S(200),
             subjectFont, m_theme->text_primary, Qt::AlignHCenter);

    // 状态胶囊：圆角 999 + 左侧 18px 圆点；暂停时换成两根橙色竖条。
    const bool paused = m_paused;
    const QColor statusColor =
        paused ? m_theme->status_warning : colorFor(m_data.statusKind);
    const QString statusLabel =
        paused ? QStringLiteral("考试已暂停") : m_data.statusLabel;
    const QFont statusFont = uiFont(46, true);
    const QFontMetricsF statusMetrics(statusFont);
    const double pillH = S(76);
    const double dot = S(18);
    const double dotGap = S(16);
    const double pad = S(34);
    const double textWidth = statusMetrics.horizontalAdvance(statusLabel);
    const double pillWidth = pad * 2.0 + dot + dotGap + textWidth;
    const double pillX = cx - pillWidth / 2.0;
    const double pillY = S(320) - pillH / 2.0;

    painter.setPen(QPen(withAlpha(statusColor, paused ? 87 : (dark ? 160 : 110)),
                        std::max(1.0, S(2))));
    painter.setBrush(withAlpha(statusColor, paused ? 31 : (dark ? 38 : 26)));
    painter.drawRoundedRect(QRectF(pillX, pillY, pillWidth, pillH),
                            pillH / 2.0, pillH / 2.0);
    painter.setPen(Qt::NoPen);
    painter.setBrush(statusColor);
    if (paused) {
        // 两根竖条 ≈ 暂停图标，和文字一起居中在胶囊左侧
        const double barW = S(7);
        const double barH = S(28);
        const double barGap = S(8);
        painter.drawRoundedRect(
            QRectF(pillX + pad, S(320) - barH / 2.0, barW, barH),
            S(2), S(2));
        painter.drawRoundedRect(
            QRectF(pillX + pad + barW + barGap, S(320) - barH / 2.0, barW, barH),
            S(2), S(2));
    } else {
        painter.drawEllipse(QPointF(pillX + pad + dot / 2.0, S(320)), dot / 2.0, dot / 2.0);
    }
    drawText(painter, statusLabel, pillX + pad + dot + dotGap, S(320),
             statusFont, statusColor, Qt::AlignLeft);

    // 中心大数字：倒计时，或空状态下的北京时间
    const bool clockMode = m_data.clockMode;
    const double centerY = clockMode ? S(505) : S(480);
    const QString centerText = clockMode ? m_data.clockText : m_data.countdownText;

    QFont countFont = numFont(180, true);
    countFont.setLetterSpacing(QFont::AbsoluteSpacing, S(6));
    const QFontMetricsF countMetrics(countFont);
    const double countWidth = countMetrics.horizontalAdvance(centerText);
    const double countLeft = cx - countWidth / 2.0;

    QColor countFrom;
    QColor countTo;
    if (clockMode) {
        // 空状态用品牌渐变，不读 status_urgent，避免把时钟误读成倒计时
        countFrom = m_theme->progress_fill;
        countTo = m_theme->progress_fill_end;
    } else {
        countFrom = colorFor(m_data.countdownKind);
        countTo = m_theme->progress_fill_end;
        if (m_data.countdownKind == QLatin1String("normal")) {
            countFrom = m_theme->progress_fill;
            countTo = m_theme->progress_fill_end;
        } else if (m_data.countdownKind == QLatin1String("gap")) {
            countFrom = m_theme->status_gap;
            countTo = m_theme->accent_secondary;
        } else {
            countTo = countFrom.lighter(140);
        }
    }

    if (paused) {
        // 只降透明度，不改色相：暂停不是告急。
        countFrom.setAlpha(qRound(countFrom.alpha() * 0.68));
        countTo.setAlpha(qRound(countTo.alpha() * 0.68));
    }

    if (dark) {
        const double baseline =
            centerY + (countMetrics.ascent() - countMetrics.descent()) / 2.0;
        painter.setFont(countFont);
        for (int i = 2; i >= 1; --i) {
            QPen glow(withAlpha(countFrom,
                                qRound((45.0 / i) * (paused ? 0.68 : 1.0))),
                      i * 7.0 * S(1));
            glow.setJoinStyle(Qt::RoundJoin);
            painter.setPen(glow);
            painter.drawText(QPointF(countLeft, baseline), centerText);
        }
    }
    drawGradientText(painter, centerText, cx, centerY, countFont,
                     countFrom, countTo, Qt::AlignHCenter);

    // 空状态：大数字下方只留“北京时间”标签和两侧渐隐短线。
    // 进度条、端点光点、progressText 全部不画。
    if (clockMode) {
        const double labelY = S(645);
        const double lineW = S(110);
        const double lineY = labelY;
        const double lineLeft = cx - S(110) - lineW;
        const double lineRight = cx + S(110);
        QColor fade = m_theme->text_secondary;
        fade.setAlpha(115);
        QColor clear = fade;
        clear.setAlpha(0);

        QLinearGradient leftGradient(lineLeft, 0, lineLeft + lineW, 0);
        leftGradient.setColorAt(0.0, clear);
        leftGradient.setColorAt(1.0, fade);
        painter.setPen(QPen(QBrush(leftGradient), std::max(1.0, S(2))));
        painter.drawLine(QPointF(lineLeft, lineY), QPointF(lineLeft + lineW, lineY));

        QLinearGradient rightGradient(lineRight, 0, lineRight + lineW, 0);
        rightGradient.setColorAt(0.0, fade);
        rightGradient.setColorAt(1.0, clear);
        painter.setPen(QPen(QBrush(rightGradient), std::max(1.0, S(2))));
        painter.drawLine(QPointF(lineRight, lineY), QPointF(lineRight + lineW, lineY));

        QFont labelFont = uiFont(32);
        labelFont.setLetterSpacing(QFont::AbsoluteSpacing, S(10));
        drawText(painter, QStringLiteral("北京时间"), cx, labelY, labelFont,
                 m_theme->text_secondary, Qt::AlignHCenter);
        return;
    }

    // 进度条：宽 60% 屏宽、高 30px、圆角 15px，填充用主题渐变
    const double barX0 = cx - S(kDesignW * 0.30);
    const double barX1 = cx + S(kDesignW * 0.30);
    const double barY0 = S(640);
    const double barH = S(30);
    const double radius = S(15);

    if (paused) {
        painter.save();
        painter.setOpacity(0.5);
    }

    painter.setPen(Qt::NoPen);
    painter.setBrush(m_theme->progress_bg);
    painter.drawRoundedRect(QRectF(barX0, barY0, barX1 - barX0, barH), radius, radius);

    QLinearGradient fillGradient(barX0, 0, barX1, 0);
    fillGradient.setColorAt(0.0, m_theme->progress_fill);
    fillGradient.setColorAt(1.0, m_theme->progress_fill_end);
    const double fillWidth = (barX1 - barX0) * std::clamp(m_data.progress, 0.0, 1.0);
    if (fillWidth > 0.5) {
        painter.setBrush(QBrush(fillGradient));
        if (fillWidth >= 2.0 * radius) {
            // 和 Python 版一致：够宽才画圆角，太窄时画直角，避免成了橄榄形
            painter.drawRoundedRect(QRectF(barX0, barY0, fillWidth, barH), radius, radius);
        } else {
            painter.drawRect(QRectF(barX0, barY0, fillWidth, barH));
        }

        if (!paused) {
            // 进度条端点光点：44px 圆 + 外圈柔光。暂停时隐藏，因为它代表“在走”。
            const QPointF dotCenter(barX0 + fillWidth, barY0 + barH / 2.0);
            painter.setBrush(withAlpha(m_theme->progress_fill_end, 60));
            painter.drawEllipse(dotCenter, S(30), S(30));
            painter.setBrush(m_theme->progress_fill_end);
            painter.drawEllipse(dotCenter, S(22), S(22));
        }
    }

    if (paused)
        painter.restore();

    // 进度文字 32px：暂停时改为橙色加粗的暂停说明。
    if (paused) {
        drawText(painter,
                 QStringLiteral("已暂停 %1 · 恢复后自动顺延")
                     .arg(scheduler::formatHms(currentPauseSeconds())),
                 cx, S(706), uiFont(32, true), m_theme->status_warning,
                 Qt::AlignHCenter);
    } else {
        drawText(painter, m_data.progressText, cx, S(706),
                 uiFont(32), m_theme->text_secondary, Qt::AlignHCenter);
    }
}

// 日程行左侧的状态标记。全部用几何图形绘制，不依赖字体里的符号字符，
// 换机器/换字体时外观不会变。
void MainWindow::drawScheduleMark(QPainter &painter, const QString &state,
                                  double cx, double cy, const QColor &color) const
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);

    if (state == QLatin1String("done")) {
        // 已结束：对勾，两段折线，圆头
        QPainterPath path;
        path.moveTo(cx - S(13), cy + S(1));
        path.lineTo(cx - S(4), cy + S(10));
        path.lineTo(cx + S(14), cy - S(11));
        QPen pen(color, std::max(1.0, S(4.5)));
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::RoundJoin);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(path);
    } else if (state == QLatin1String("now")) {
        // 进行中：实心圆 + 一圈半透明光环
        QColor halo = color;
        halo.setAlpha(48);
        painter.setPen(Qt::NoPen);
        painter.setBrush(halo);
        painter.drawEllipse(QPointF(cx, cy), S(15), S(15));
        painter.setBrush(color);
        painter.drawEllipse(QPointF(cx, cy), S(8), S(8));
    } else {
        // 未开始：空心圆
        QPen pen(color, std::max(1.0, S(3.5)));
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(QPointF(cx, cy), S(9), S(9));
    }

    painter.restore();
}

void MainWindow::drawSchedule(QPainter &painter)
{
    // 底部分区玻璃带：浅色提亮、深色压暗，让日程区与中部有层次
    const QColor glass = theme::isDark(*m_theme)
                             ? QColor(4, 6, 10, 72)
                             : QColor(255, 255, 255, 44);
    painter.fillRect(QRectF(0, S(kBottomTop), S(kDesignW), S(kDesignH - kBottomTop)),
                     glass);

    // 与中部之间的分隔线：渐变细线
    drawGradientRule(painter, kBottomTop, 3);

    // 「今日安排」左侧 8×34 渐变竖条
    QLinearGradient headingGradient(0, S(780), 0, S(814));
    headingGradient.setColorAt(0.0, m_theme->progress_fill);
    headingGradient.setColorAt(1.0, m_theme->progress_fill_end);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QBrush(headingGradient));
    painter.drawRoundedRect(QRectF(S(60), S(780), S(8), S(34)), S(4), S(4));

    // 标题「今日安排」36px
    drawText(painter, m_data.scheduleTitle, S(80), S(796),
             uiFont(36, true), m_theme->text_secondary, Qt::AlignLeft);

    const int count = m_data.schedule.size();
    if (count == 0) {
        drawText(painter, QStringLiteral("今日没有考试安排"), S(kDesignW / 2.0), S(940),
                 uiFont(40), m_theme->text_secondary, Qt::AlignHCenter);
        return;
    }

    // 行高自适应：最多 62px，行数多时压缩，整体在 830~1070 之间垂直居中
    const double top = S(830);
    const double bottom = S(1070);
    const double step = std::min(S(62), (bottom - top) / count);
    const double startY = (top + bottom) / 2.0 - step * count / 2.0 + step / 2.0;

    for (int i = 0; i < count; ++i) {
        const scheduler::ScheduleRow &row = m_data.schedule.at(i);
        const double y = startY + i * step;
        const bool isNow = (row.state == QLatin1String("now"));

        QColor iconColor;
        QColor mainColor;
        QColor timeColor;
        if (row.state == QLatin1String("done")) {
            iconColor = mainColor = timeColor = m_theme->schedule_done;
        } else if (isNow) {
            iconColor = mainColor = timeColor = m_theme->schedule_active_text;
            // 进行中的行铺一条高亮底色，远看更醒目
            painter.setPen(Qt::NoPen);
            painter.setBrush(m_theme->schedule_active_bg);
            painter.drawRoundedRect(
                QRectF(S(120), y - step / 2.0 + S(6),
                       S(1800) - S(120), step - S(12)),
                S(16), S(16));
        } else {
            iconColor = m_theme->text_secondary;      // 未开始：图标压暗一档
            mainColor = timeColor = m_theme->text_primary;
        }

        // 三列固定起点，但按实际文字宽度省略，避免长科目/长跨天时间压住下一列
        const QFont rowFont = uiFont(40, isNow);
        const QFont timeFont = uiFont(40);
        const QFontMetricsF rowMetrics(rowFont);
        const QFontMetricsF timeMetrics(timeFont);
        const double subjectX = S(240);
        const double timeX = S(760);
        const double countdownRight = S(1740);
        const double countdownLeft =
            countdownRight - rowMetrics.horizontalAdvance(row.countdown);
        const double subjectMax = std::max(0.0, timeX - subjectX - S(40));
        const double timeMax = std::max(0.0, countdownLeft - timeX - S(40));
        const QString subject =
            rowMetrics.elidedText(row.subject, Qt::ElideRight, subjectMax);
        const QString timeRange =
            timeMetrics.elidedText(row.timeRange, Qt::ElideRight, timeMax);

        drawScheduleMark(painter, row.state, S(180), y, iconColor);
        drawText(painter, subject, subjectX, y,
                 rowFont, mainColor, Qt::AlignLeft);
        drawText(painter, timeRange, timeX, y,
                 timeFont, timeColor, Qt::AlignLeft);
        drawText(painter, row.countdown, countdownRight, y,
                 rowFont, mainColor, Qt::AlignRight);
    }
}

// -------------------------------------------------------------------- 绘制入口

void MainWindow::paintEvent(QPaintEvent *)
{
    // 输入诊断：第一次真正绘制时窗口已经最大化，这时候记尺寸才准确
    if (m_inputLogEnabled && !m_inputGeometryLogged) {
        m_inputGeometryLogged = true;
        const QScreen *currentScreen = screen();
        writeInputLog(QStringLiteral("窗口尺寸：%1×%2 | 缩放=%3 | 屏幕=%4×%5")
                          .arg(width()).arg(height())
                          .arg(devicePixelRatioF())
                          .arg(currentScreen ? currentScreen->geometry().width() : 0)
                          .arg(currentScreen ? currentScreen->geometry().height() : 0));
    }

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    // 顶部让出一条按钮栏的位置，三段式从它下面开始画
    const int toolBarHeight = m_toolBar ? m_toolBar->height() : 0;

    // 缩放系数：以窗口宽度为基准（1920 设计稿），1920 宽时正好是 1.0。
    // 再用高度兜底：16:9 屏最大化后客户区高度只有约 1040px（标题栏 + 任务栏
    // 吃掉 70px），只按宽度算会导致底部日程条被切掉 40px。
    // 本机 1920×1200 最大化时两者都是 1.0，结果和「只按宽度」完全一致。
    m_scale = std::min(width() / kDesignW, (height() - toolBarHeight) / kDesignH);

    // 背景铺满整窗：浅色走渐变，深色叠辉光（工具栏也透出同一层背景）
    drawBackdrop(painter);

    // 内容按比例缩放后居中：非 16:9 的窗口不再全部挤在左上角
    const double contentW = kDesignW * m_scale;
    const double contentH = kDesignH * m_scale;
    const double offsetX = (width() - contentW) / 2.0;
    const double offsetY =
        toolBarHeight + ((height() - toolBarHeight) - contentH) / 2.0;

    painter.save();
    painter.translate(offsetX, offsetY);
    drawDecorations(painter);
    drawTopBar(painter);
    drawMain(painter);
    drawSchedule(painter);
    painter.restore();
}

void MainWindow::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        if (m_extendPanel && m_extendPanel->isVisible()) {
            hideExtendPanel();     // 先关浮层，不误退程序
            return;
        }
        close();      // 直接关闭程序
        return;
    }
    QWidget::keyPressEvent(event);
}

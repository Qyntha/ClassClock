#pragma once

#include <QDateTime>
#include <QElapsedTimer>
#include <QFile>
#include <QFont>
#include <QHash>
#include <QSet>
#include <QStringList>
#include <QVector>
#include <QWidget>

#include "examdata.h"
#include "ringtone.h"
#include "scheduler.h"
#include "theme.h"
#include "timesync.h"

class QComboBox;
class QFrame;
class QLabel;
class QLineEdit;
class QPushButton;
class QResizeEvent;
class QTimer;

// 主窗口：启动即最大化的大屏画面（保留系统标题栏）。
// 第 3 步：每秒读一次当前时间，交给 scheduler 算出状态和全部显示数据，
// 再按 1920×1080 设计稿自绘（坐标与 Python 版 ui.py 一一对应）。
class MainWindow : public QWidget
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

    // 换配色（theme 字段或顶部主题按钮传入的主题 key）
    void setTheme(const QString &name);

    // 调试用：把"当前时间"固定成指定值（main.cpp 的 --now 参数）
    void setFixedNow(const QDateTime &now);

    // 调试用：以固定时间进入暂停态，seconds 为已经暂停的秒数
    void setDebugPaused(qint64 seconds);

    // 调试用：给当前进行中的考试加 minutes 分钟并打开延时面板（不写文件）
    void setDebugExtension(int minutes);

    // 输入诊断：把本窗口收到的鼠标/触摸/激活事件写进 exam_clock_input.log
    void setInputLogging(bool enabled);

protected:
    void paintEvent(QPaintEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void loadData();      // 读 exams.json
    void tick();          // 每秒算一次数据并重绘
    void scheduleNextTick();  // 对齐到下一个整秒
    void clearRingQueue();    // 清空待播铃声（重载数据 / 时钟回拨 / 睡醒）
    void enqueueRings(const QVector<scheduler::RingEvent> &events);
    void playNextRing();      // 按队列逐个播放，间隔约 700ms
    void buildToolBar();       // 顶部按钮条（编辑 / 主题 / 历史版本 / 诊断 / 暂停）
    void applyToolBarStyle();
    void syncThemeCombo();     // 主题按钮跟随 exams.json / 编辑器变化
    void onThemeChanged(int index);
    void togglePause();        // 暂停 / 继续
    void updatePauseUi();      // 按钮文字、胶囊、可用状态
    QDateTime effectiveNow(const QDateTime &realNow) const;
    qint64 currentPauseSeconds() const;

    void buildExtendPanel();       // 右上角弹出的「延时」面板
    void applyExtendPanelStyle();  // 面板随主题换色
    void showExtendPanel();        // 打开并刷新面板
    void hideExtendPanel();
    void updateExtendUi();         // 面板文案、按钮可用状态
    void applyExtension(int minutes, bool persist = true);
    void undoExtension();          // 撤销当前这场考试的本次运行全部延时
    int currentExamIndex() const;  // 有效时间轴上的当前考试，-1 表示没有
    int extensionMinutes(int index) const;
    int currentExtensionMinutes() const;
    void updateExtendButton();     // 工具栏延时按钮的可用状态
    void openEditor();
    void showHistory();         // 「历史版本」面板
    void showDiagnostics();     // 「文件诊断」对话框
    void writeInputLog(const QString &line);

    // 设计稿坐标 -> 实际像素（按窗口宽度等比缩放）
    double S(double value) const { return value * m_scale; }

    QFont uiFont(double pixelSize, bool bold = false) const;
    QFont numFont(double pixelSize, bool bold = false) const;
    QColor colorFor(const QString &kind) const;

    // anchor 取 Qt::AlignLeft / Qt::AlignHCenter / Qt::AlignRight；
    // (x, y) 的含义与 Tk 的 create_text 一致：y 是文字行的垂直中心
    void drawText(QPainter &painter, const QString &text, double x, double y,
                  const QFont &font, const QColor &color, Qt::Alignment anchor) const;

    // 渐变文字：QPainter 的 pen 可以用 QBrush，因此文字本身能填充渐变。
    void drawGradientText(QPainter &painter, const QString &text, double x, double y,
                          const QFont &font, const QColor &from, const QColor &to,
                          Qt::Alignment anchor) const;

    void drawBackdrop(QPainter &painter);       // 整窗背景渐变 / 辉光
    void drawDecorations(QPainter &painter);    // 设计稿坐标里的光斑、网格、圆环
    void drawGradientRule(QPainter &painter, double y, double thickness) const;

    void drawTopBar(QPainter &painter);
    void drawMain(QPainter &painter);
    void drawSchedule(QPainter &painter);

    // 日程行左侧的状态标记：done 画对勾、now 画实心圆、todo 画空心圆。
    // 一律用几何图形绘制，不依赖任何字体里的符号字符。
    void drawScheduleMark(QPainter &painter, const QString &state,
                          double cx, double cy, const QColor &color) const;

    const theme::Palette *m_theme;   // 当前配色
    QString m_themeKey;              // light / dark / green / black / blue
    scheduler::DisplayData m_data;   // 当前这一秒要画的内容
    QVector<Exam> m_exams;           // 从 exams.json 读到的考试
    QString m_examName;
    QString m_errorText;             // 读文件失败时的提示
    ExamFile m_lastLoad;             // 最近一次加载结果（诊断用）
    bool m_firstLoad = true;         // 启动首次加载失败时弹一次诊断框
    QTimer *m_timer = nullptr;
    QTimer *m_ringTimer = nullptr;
    QWidget *m_toolBar = nullptr;
    QComboBox *m_themeCombo = nullptr;
    QFrame *m_pausePill = nullptr;
    QLabel *m_pausePillTime = nullptr;
    QPushButton *m_pauseButton = nullptr;
    QPushButton *m_extendButton = nullptr;
    QString m_pauseUiTheme;          // 暂停按钮/胶囊上次套用的主题
    bool m_pauseUiPaused = false;
    bool m_pauseUiStyled = false;

    // 「延时」浮层：面板、快捷按钮、自定义输入、底栏。
    QFrame *m_extendPanel = nullptr;
    QLabel *m_extendSubtitle = nullptr;
    QLabel *m_extendWarning = nullptr;
    QLabel *m_extendFooter = nullptr;
    QLineEdit *m_extendInput = nullptr;
    QPushButton *m_extendConfirm = nullptr;
    QPushButton *m_extendUndo = nullptr;
    QVector<QPushButton *> m_extendQuickButtons;
    int m_extendPanelExam = -1;      // 面板打开时对应的考试索引

    // 延时是真实时间变更：原 end 只用于本次运行的撤销；不写进 exams.json。
    QHash<int, QDateTime> m_originalEnds;

    // 每场每种铃声只响一次。key = "examIndex:kind"，延时/重算后仍不重响。
    QSet<QString> m_rungKeys;

    // 暂停是运行期状态，不写进 exams.json。
    // 有效时间轴 = 真实时间 - 累计暂停时长；暂停期间 effectiveNow 不动。
    bool m_paused = false;
    QDateTime m_pausedAt;
    qint64 m_pausedAccumMs = 0;
    QDateTime m_realNow;
    TimeSync m_timeSync;             // 网络授时 + 单调时间轴

    Ringtone m_ringtone;             // 五种铃声
    bool m_hasLastTick = false;      // 第一帧只建基线，不补铃
    QDateTime m_lastTick;
    QStringList m_ringQueue;         // 待播铃声，最多 4 个

    bool m_hasFixedNow = false;      // 调试用：固定当前时间
    QDateTime m_fixedNow;
    double m_scale = 1.0;            // 缩放系数

    // ---- 输入诊断 ----
    bool m_inputLogEnabled = false;
    bool m_inputGeometryLogged = false;
    QFile m_inputLogFile;
    QElapsedTimer m_moveLogClock;    // 鼠标移动限流用
};

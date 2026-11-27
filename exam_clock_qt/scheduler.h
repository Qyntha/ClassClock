#pragma once

#include <QDateTime>
#include <QString>
#include <QVector>

#include "examdata.h"

// 状态判断 + 产出整屏显示数据（对应 Python 版 scheduler.py）
namespace scheduler {

enum class State {
    BeforeAll,      // 今日考试还没开始
    InProgress,     // 正在考试
    BetweenExams,   // 考试间隙
    AfterAll        // 今日考试全部结束
};

// 枚举名，方便日志和自测打印
QString stateName(State state);

// 底部日程列表的一行
struct ScheduleRow {
    QString icon;        // ✓ / ▶ / ○
    QString subject;
    QString timeRange;   // 08:00 - 08:45 / 23:00 - 次日 01:00
    QString countdown;   // 已结束 / 剩余 1小时24分 / 距开考 3小时55分
    QString state;       // done / now / todo
};

// 一次 tick 里检测到的铃声事件。kind 与 exams.json 的 ringtone 键一致：
// start / end / warning30 / warning15 / warning5。
struct RingEvent {
    QString kind;
    int examIndex = -1;
    QDateTime at;
};

// 检测 (fromExclusive, toInclusive] 内发生的铃声事件，按发生时间升序、
// 同一时刻按 end > start > warning5 > warning15 > warning30 排序。
// 同一场考试在同一批里跨过多个提醒阈值时，只保留最紧急的一档。
QVector<RingEvent> detectRingEvents(const QVector<Exam> &exams,
                                    const QDateTime &fromExclusive,
                                    const QDateTime &toInclusive);

// 一屏要显示的全部内容（字段与 Python 版 build_display() 一致）
struct DisplayData {
    QString examName;
    QString errorText;
    QString dateText;
    QString clockText;
    QString subject;
    QString statusLabel;
    QString statusKind;       // normal / warning / urgent / gap
    QString countdownText;
    QString countdownKind;    // text_primary / warning / urgent / gap
    bool clockMode = false;   // true = 中心显示北京时间，而不是倒计时
    double progress = 0.0;
    QString progressText;
    QString scheduleTitle;
    QVector<ScheduleRow> schedule;
};

// 判断当前状态；currentIndex / nextIndex 可选，返回 -1 表示没有
State getStatus(const QVector<Exam> &exams, const QDateTime &now,
                int *currentIndex = nullptr, int *nextIndex = nullptr);

// 组装一屏数据
DisplayData buildDisplay(const QVector<Exam> &exams, const QDateTime &now,
                         const QString &examName);

// 剩余秒数 -> 倒计时颜色语义（>15 分 text_primary / 5~15 分 warning / <5 分 urgent）
QString countdownKind(qint64 remainingSeconds);

// 时间差 -> "01:24:33"（小时按总小时算，跨天就是 "10:00:00" 这种）
QString formatHms(qint64 seconds);

// 时间差 -> "1小时24分" / "18分" / "35秒"
QString formatCn(qint64 seconds);

// 固定时间的自测（main.cpp 里用 --selftest 调用），返回失败个数
int runSelfTest();

} // namespace scheduler

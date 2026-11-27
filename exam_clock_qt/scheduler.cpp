#include "scheduler.h"

#include <QDebug>
#include <QTextStream>
#include <QTime>

#include <algorithm>

namespace scheduler {

qint64 secondsCeil(const QDateTime &from, const QDateTime &to);

namespace {
// 中文星期：QDate::dayOfWeek() 返回 1=周一 ... 7=周日
const QString kWeekdays = QStringLiteral("一二三四五六日");

constexpr qint64 kWarningSeconds = 15 * 60;
constexpr qint64 kUrgentSeconds = 5 * 60;

QString formatDateCn(const QDateTime &moment)
{
    return moment.toString(QStringLiteral("yyyy-MM-dd"))
           + QStringLiteral(" 星期") + kWeekdays.at(moment.date().dayOfWeek() - 1);
}

// 日程行/下一场提示里的时间范围；跨天考试标出“次日”
QString formatExamRange(const Exam &exam)
{
    QString text = exam.start.toString(QStringLiteral("HH:mm"))
                   + QStringLiteral(" - ");
    const qint64 dayDiff = exam.start.date().daysTo(exam.end.date());
    if (dayDiff == 1)
        text += QStringLiteral("次日 ");
    else if (dayDiff > 1)
        text += QStringLiteral("第%1天 ").arg(dayDiff + 1);
    text += exam.end.toString(QStringLiteral("HH:mm"));
    return text;
}

QString warningKind(qint64 seconds)
{
    if (seconds == 1800)
        return QStringLiteral("warning30");
    if (seconds == 900)
        return QStringLiteral("warning15");
    return QStringLiteral("warning5");
}

int ringPriority(const QString &kind)
{
    if (kind == QLatin1String("end"))
        return 5;
    if (kind == QLatin1String("start"))
        return 4;
    if (kind == QLatin1String("warning5"))
        return 3;
    if (kind == QLatin1String("warning15"))
        return 2;
    if (kind == QLatin1String("warning30"))
        return 1;
    return 0;
}

// 底部「今日安排」的行
QVector<ScheduleRow> buildScheduleRows(const QVector<Exam> &exams, const QDateTime &now)
{
    QVector<ScheduleRow> rows;
    for (const Exam &exam : exams) {
        ScheduleRow row;
        if (exam.end <= now) {
            row.icon = QStringLiteral("✓");
            row.countdown = QStringLiteral("已结束");
            row.state = QStringLiteral("done");
        } else if (exam.start <= now) {
            row.icon = QStringLiteral("▶");
            row.countdown = QStringLiteral("剩余 ") + formatCn(secondsCeil(now, exam.end));
            row.state = QStringLiteral("now");
        } else {
            row.icon = QStringLiteral("○");
            row.countdown = QStringLiteral("距开考 ") + formatCn(secondsCeil(now, exam.start));
            row.state = QStringLiteral("todo");
        }
        row.subject = exam.subject;
        row.timeRange = formatExamRange(exam);
        rows.append(row);
    }
    return rows;
}
} // namespace

QString stateName(State state)
{
    switch (state) {
    case State::BeforeAll:    return QStringLiteral("BEFORE_ALL");
    case State::InProgress:   return QStringLiteral("IN_PROGRESS");
    case State::BetweenExams: return QStringLiteral("BETWEEN_EXAMS");
    case State::AfterAll:     return QStringLiteral("AFTER_ALL");
    }
    return QStringLiteral("UNKNOWN");
}

State getStatus(const QVector<Exam> &exams, const QDateTime &now,
                int *currentIndex, int *nextIndex)
{
    int current = -1;
    int next = -1;
    QDateTime earliestStart;

    // 1) 落在 [start, end) 区间内就是正在考试
    //    now 正好等于 start 算刚开始；正好等于 end 算已结束（区间右开）
    for (int i = 0; i < exams.size(); ++i) {
        const Exam &exam = exams.at(i);
        if (!earliestStart.isValid() || exam.start < earliestStart)
            earliestStart = exam.start;
        if (current < 0 && exam.start <= now && now < exam.end)
            current = i;
        // 2) 开始时间在 now 之后、且最早的一场
        if (exam.start > now && (next < 0 || exam.start < exams.at(next).start))
            next = i;
    }

    if (currentIndex)
        *currentIndex = current;
    if (nextIndex)
        *nextIndex = next;

    if (current >= 0)
        return State::InProgress;
    if (next < 0)
        return State::AfterAll;
    if (earliestStart.isValid() && now < earliestStart)
        return State::BeforeAll;
    return State::BetweenExams;
}

QVector<RingEvent> detectRingEvents(const QVector<Exam> &exams,
                                    const QDateTime &fromExclusive,
                                    const QDateTime &toInclusive)
{
    QVector<RingEvent> events;
    if (!fromExclusive.isValid() || !toInclusive.isValid()
        || toInclusive <= fromExclusive) {
        return events;      // 时钟回拨/参数非法：不补铃
    }

    static const struct {
        qint64 seconds;
        const char *kind;
    } kThresholds[] = {
        {1800, "warning30"},
        {900,  "warning15"},
        {300,  "warning5"},
    };

    auto addEvent = [&](const QString &kind, int examIndex, const QDateTime &at) {
        if (fromExclusive < at && at <= toInclusive)
            events.append(RingEvent{kind, examIndex, at});
    };

    for (int i = 0; i < exams.size(); ++i) {
        const Exam &exam = exams.at(i);
        addEvent(QStringLiteral("start"), i, exam.start);
        addEvent(QStringLiteral("end"), i, exam.end);
        for (const auto &threshold : kThresholds) {
            const QDateTime at = exam.end.addSecs(-threshold.seconds);
            // 提醒时刻必须严格晚于开考；30 分钟的考试不会在开考瞬间
            // 同时响“开考”和“30 分钟提醒”
            if (at > exam.start)
                addEvent(warningKind(threshold.seconds), i, at);
        }
    }

    // 同一场考试在本批里跨过多档提醒时，只保留最紧急的一档。
    QHash<int, QString> bestWarning;
    for (const RingEvent &event : events) {
        if (!event.kind.startsWith(QLatin1String("warning")))
            continue;
        const QString current = bestWarning.value(event.examIndex);
        if (current.isEmpty() || ringPriority(event.kind) > ringPriority(current))
            bestWarning.insert(event.examIndex, event.kind);
    }

    QVector<RingEvent> filtered;
    filtered.reserve(events.size());
    for (const RingEvent &event : events) {
        if (event.kind.startsWith(QLatin1String("warning"))
            && bestWarning.value(event.examIndex) != event.kind) {
            continue;
        }
        filtered.append(event);
    }

    std::sort(filtered.begin(), filtered.end(),
              [](const RingEvent &a, const RingEvent &b) {
                  if (a.at != b.at)
                      return a.at < b.at;
                  return ringPriority(a.kind) > ringPriority(b.kind);
              });
    return filtered;
}

QString countdownKind(qint64 remainingSeconds)
{
    if (remainingSeconds < kUrgentSeconds)
        return QStringLiteral("urgent");      // <5 分钟：红
    if (remainingSeconds <= kWarningSeconds)
        return QStringLiteral("warning");     // 5~15 分钟：橙
    return QStringLiteral("text_primary");    // >15 分钟：主文字色
}

// 倒计时向上取整到秒：09:45:00.000 起始时显示满额 02:00:00，
// 到 09:45:00.999 仍显示 02:00:00，09:45:01.000 才变 01:59:59。
// 这样定时器晚到几毫秒也不会出现“开考就少一秒”的观感。
qint64 secondsCeil(const QDateTime &from, const QDateTime &to)
{
    if (!from.isValid() || !to.isValid())
        return 0;
    const qint64 ms = from.msecsTo(to);
    return ms <= 0 ? 0 : (ms + 999) / 1000;
}

QString formatHms(qint64 seconds)
{
    if (seconds < 0)
        seconds = 0;                          // 永远不显示负数倒计时
    const qint64 hours = seconds / 3600;
    const qint64 minutes = (seconds % 3600) / 60;
    const qint64 secs = seconds % 60;
    return QStringLiteral("%1:%2:%3")
        .arg(hours, 2, 10, QLatin1Char('0'))
        .arg(minutes, 2, 10, QLatin1Char('0'))
        .arg(secs, 2, 10, QLatin1Char('0'));
}

QString formatCn(qint64 seconds)
{
    if (seconds < 0)
        seconds = 0;
    if (seconds < 60)
        return QStringLiteral("%1秒").arg(seconds);

    const qint64 minutes = seconds / 60;
    const qint64 hours = minutes / 60;
    const qint64 restMinutes = minutes % 60;
    if (hours > 0 && restMinutes > 0)
        return QStringLiteral("%1小时%2分").arg(hours).arg(restMinutes);
    if (hours > 0)
        return QStringLiteral("%1小时").arg(hours);
    return QStringLiteral("%1分").arg(restMinutes);
}

DisplayData buildDisplay(const QVector<Exam> &exams, const QDateTime &now,
                         const QString &examName)
{
    DisplayData data;
    data.examName = examName;
    data.dateText = formatDateCn(now);
    data.clockText = now.toString(QStringLiteral("HH:mm:ss"));
    data.scheduleTitle = QStringLiteral("今日安排");

    // 底部列“今天”的考试：只要和今天有时间交集就算，跨天考试在过了
    // 零点后仍然留在列表里（而不是只剩主倒计时）。
    const QDateTime dayStart(now.date(), QTime(0, 0));
    const QDateTime dayEnd = dayStart.addDays(1);
    QVector<Exam> todayExams;
    for (const Exam &exam : exams) {
        if (exam.start < dayEnd && exam.end > dayStart)
            todayExams.append(exam);
    }
    data.schedule = buildScheduleRows(todayExams, now);

    int currentIndex = -1;
    int nextIndex = -1;
    const State state = getStatus(exams, now, &currentIndex, &nextIndex);

    switch (state) {
    case State::InProgress: {
        const Exam &exam = exams.at(currentIndex);
        const qint64 totalMs = exam.start.msecsTo(exam.end);
        const qint64 elapsedMs = exam.start.msecsTo(now);
        const qint64 remain = secondsCeil(now, exam.end);
        double ratio = (totalMs > 0) ? double(elapsedMs) / double(totalMs) : 1.0;
        ratio = std::clamp(ratio, 0.0, 1.0);

        data.subject = exam.subject;
        data.statusLabel = QStringLiteral("考试进行中");
        data.statusKind = QStringLiteral("normal");
        data.countdownText = formatHms(remain);
        data.countdownKind = countdownKind(remain);
        data.progress = ratio;
        data.progressText = QStringLiteral("已考 %1% · 剩余 %2")
                                .arg(qRound(ratio * 100))
                                .arg(formatCn(remain));
        break;
    }
    case State::BeforeAll:
    case State::BetweenExams: {
        const Exam &exam = exams.at(nextIndex);
        const qint64 remain = secondsCeil(now, exam.start);
        data.subject = exam.subject;
        data.statusLabel = (state == State::BeforeAll)
                               ? QStringLiteral("距第一科开考")
                               : QStringLiteral("距下一科开考");
        data.statusKind = QStringLiteral("gap");
        data.countdownText = formatHms(remain);
        data.countdownKind = QStringLiteral("gap");   // 间隙：蓝
        data.progress = 0.0;                          // 还没开考，进度条留空
        data.progressText = QStringLiteral("本场 %1").arg(formatExamRange(exam));
        break;
    }
    case State::AfterAll: {
        // 空状态：中心改显示北京时间。countdownText 继续保留 "--:--:--"，
        // 只让绘制层按这个标志分支，避免自测/日志/截图比对跟着变。
        data.clockMode = true;
        if (exams.isEmpty()) {
            data.subject = QStringLiteral("今日没有考试安排");
            data.statusLabel = QStringLiteral("请在 exams.json 里配置考试");
            data.statusKind = QStringLiteral("gap");
            data.countdownText = QStringLiteral("--:--:--");
            data.countdownKind = QStringLiteral("gap");
        } else if (!todayExams.isEmpty()) {
            data.subject = QStringLiteral("今日考试已全部结束");
            data.statusLabel = QStringLiteral("本场考试已全部结束");
            data.statusKind = QStringLiteral("gap");
            data.countdownText = QStringLiteral("--:--:--");
            data.countdownKind = QStringLiteral("gap");
            data.progress = 1.0;
            data.progressText = QStringLiteral("今日 %1 场考试全部结束").arg(todayExams.size());
        } else {
            // 今天本来就没考试，后面也没有了（整场考试早已结束）
            data.subject = QStringLiteral("考试已全部结束");
            data.statusLabel = QStringLiteral("今日没有考试安排");
            data.statusKind = QStringLiteral("gap");
            data.countdownText = QStringLiteral("--:--:--");
            data.countdownKind = QStringLiteral("gap");
            data.progressText = QStringLiteral("本场考试已全部结束");
        }
        break;
    }
    }

    return data;
}

int runSelfTest()
{
    // 与 exams.json 一致的五场考试（固定数据，不读文件）
    const QDate day(2026, 6, 7);
    const QVector<Exam> exams = {
        {QStringLiteral("语文"), QDateTime(day, QTime(8, 0)),  QDateTime(day, QTime(8, 45))},
        {QStringLiteral("数学"), QDateTime(day, QTime(9, 0)),  QDateTime(day, QTime(11, 0))},
        {QStringLiteral("英语"), QDateTime(day, QTime(13, 30)), QDateTime(day, QTime(15, 0))},
        {QStringLiteral("物理"), QDateTime(day, QTime(15, 30)), QDateTime(day, QTime(17, 0))},
        {QStringLiteral("化学"), QDateTime(QDate(2026, 6, 8), QTime(9, 0)),
         QDateTime(QDate(2026, 6, 8), QTime(10, 30))},
    };

    struct Case {
        QDateTime now;
        State expected;
        QString expectedSubject;
        QString expectedCountdown;
    };
    const QVector<Case> cases = {
        {QDateTime(day, QTime(7, 30)),  State::BeforeAll,    "语文", "00:30:00"},
        {QDateTime(day, QTime(8, 0)),   State::InProgress,   "语文", "00:45:00"},
        {QDateTime(day, QTime(8, 45)),  State::BetweenExams, "数学", "00:15:00"},
        {QDateTime(day, QTime(9, 30)),  State::InProgress,   "数学", "01:30:00"},
        {QDateTime(day, QTime(23, 0)),  State::BetweenExams, "化学", "10:00:00"},
    };

    int failures = 0;
    int checks = 0;
    // 注意：这个 exe 是 GUI 子系统程序（WIN32_EXECUTABLE），Qt 默认的 qInfo
    // 在 Windows 上不一定写 stderr，所以自测结果直接用 QTextStream 写 stdout。
    QTextStream out(stdout);
    out << "===== scheduler self-test =====\n";
    for (const Case &c : cases) {
        ++checks;
        const DisplayData data = buildDisplay(exams, c.now, QStringLiteral("2026年期末考试"));
        // 注意：中文不能用 QLatin1String 比较（UTF-8 字节会被当成 Latin-1 乱码）
        const bool ok = (getStatus(exams, c.now) == c.expected)
                        && (data.subject == c.expectedSubject)
                        && (data.countdownText == c.expectedCountdown);
        if (!ok)
            ++failures;
        out << (ok ? "OK  " : "FAIL")
            << "  " << c.now.toString(QStringLiteral("yyyy-MM-dd HH:mm"))
            << "  状态=" << stateName(getStatus(exams, c.now)).leftJustified(13)
            << "  科目=" << data.subject.leftJustified(4, QLatin1Char(' '))
            << "  倒计时=" << data.countdownText
            << "  标签=" << data.statusLabel
            << "\n";
    }

    // ---- 铃声事件：首尾相接 / 阈值 / 跨多档 / 时钟回拨 ----
    auto check = [&](bool ok, const QString &label) {
        ++checks;
        if (!ok)
            ++failures;
        out << (ok ? "OK  " : "FAIL") << "  " << label << "\n";
    };
    auto kinds = [](const QVector<RingEvent> &events) {
        QStringList list;
        for (const RingEvent &event : events)
            list << event.kind;
        return list.join(QStringLiteral(","));
    };

    // ---- 倒计时取整：开考 0.5 秒仍应显示满额，不能开考就少一秒 ----
    const DisplayData startHalf =
        buildDisplay(exams, QDateTime(day, QTime(8, 0, 0, 500)), QStringLiteral("取整"));
    check(startHalf.countdownText == QStringLiteral("00:45:00"),
          QStringLiteral("08:00:00.500 倒计时仍为满额 00:45:00"));
    const DisplayData startOne =
        buildDisplay(exams, QDateTime(day, QTime(8, 0, 1, 0)), QStringLiteral("取整"));
    check(startOne.countdownText == QStringLiteral("00:44:59"),
          QStringLiteral("08:00:01.000 倒计时为 00:44:59"));
    const DisplayData endHalf =
        buildDisplay(exams, QDateTime(day, QTime(8, 44, 59, 500)), QStringLiteral("取整"));
    check(endHalf.countdownText == QStringLiteral("00:00:01"),
          QStringLiteral("08:44:59.500 倒计时为 00:00:01"));

    const auto at = [day](int h, int m, int s) {
        return QDateTime(day, QTime(h, m, s));
    };

    const QVector<Exam> adjacent = {
        {QStringLiteral("语文"), at(8, 0, 0),  at(8, 45, 0)},
        {QStringLiteral("数学"), at(8, 45, 0), at(9, 30, 0)},
    };
    check(kinds(detectRingEvents(adjacent, at(8, 44, 59), at(8, 45, 0)))
              == QStringLiteral("end,start"),
          QStringLiteral("首尾相接：08:45:00 结束铃+开考铃都响"));
    check(kinds(detectRingEvents(adjacent, at(8, 45, 0), at(8, 45, 1))).isEmpty(),
          QStringLiteral("首尾相接：下一 tick 不重复响"));

    const QVector<Exam> longExam = {
        {QStringLiteral("语文"), at(8, 0, 0), at(8, 45, 0)},
    };
    check(kinds(detectRingEvents(longExam, at(8, 14, 59), at(8, 15, 0)))
              == QStringLiteral("warning30"),
          QStringLiteral("45 分钟考试：08:15 响 30 分提醒"));
    check(kinds(detectRingEvents(longExam, at(8, 14, 59), at(8, 40, 0)))
              == QStringLiteral("warning5"),
          QStringLiteral("一次跨多档只保留最紧急的 5 分提醒"));

    const QVector<Exam> shortExam = {
        {QStringLiteral("数学"), at(8, 0, 0), at(8, 30, 0)},
    };
    check(kinds(detectRingEvents(shortExam, at(7, 59, 59), at(8, 0, 0)))
              == QStringLiteral("start"),
          QStringLiteral("30 分钟考试：开考瞬间不重复响 30 分提醒"));
    check(kinds(detectRingEvents(shortExam, at(8, 14, 59), at(8, 15, 0)))
              == QStringLiteral("warning15"),
          QStringLiteral("30 分钟考试：08:15 响 15 分提醒"));

    check(detectRingEvents(adjacent, at(8, 45, 0), at(8, 44, 0)).isEmpty(),
          QStringLiteral("时钟回拨：不补铃"));

    // ---- 跨天考试：00:30 仍在进行，日程里显示“次日” ----
    const QVector<Exam> overnight = {
        {QStringLiteral("语文"), at(23, 0, 0), QDateTime(day.addDays(1), QTime(1, 0))},
    };
    const QDateTime midnight = QDateTime(day.addDays(1), QTime(0, 30));
    const DisplayData overnightData = buildDisplay(overnight, midnight, QStringLiteral("跨天"));
    check(getStatus(overnight, midnight) == State::InProgress
              && overnightData.subject == QStringLiteral("语文")
              && !overnightData.schedule.isEmpty()
              && overnightData.schedule.first().timeRange
                     == QStringLiteral("23:00 - 次日 01:00"),
          QStringLiteral("跨天 00:30：仍在考试且今日安排可见"));
    check(getStatus(overnight, QDateTime(day.addDays(1), QTime(1, 0))) == State::AfterAll,
          QStringLiteral("跨天 01:00：正常结束"));

    out << "合计 " << checks << " 个检查，失败 " << failures << " 个\n";
    out.flush();
    return failures;
}

} // namespace scheduler

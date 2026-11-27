#pragma once

#include <QColor>
#include <QString>

// 配色集中管理，字段和 Python 版 exam_clock/theme.py 一一对应。
// 界面代码只引用这里的字段名，不写死色值。
namespace theme {

// 十六进制色值 -> QColor。QColor::fromString 是 Qt 6.6+ 的写法，
// 老的 QColor(const QString&) 在 6.12 里已经不建议用了。
inline QColor hex(const char *value) { return QColor::fromString(value); }

struct Palette {
    QColor bg;                    // 窗口 / 画布背景色
    QColor text_primary;          // 主要文字：考试名称、科目名、倒计时默认色
    QColor text_secondary;        // 次要文字：日期、进度文字、辅助说明
    QColor status_normal;         // 正常状态（绿）：考试进行中
    QColor status_warning;        // 警告状态（橙）：剩余 5~15 分钟
    QColor status_urgent;         // 紧急状态（红）：剩余 <5 分钟、出错提示
    QColor status_gap;            // 间隙状态（蓝）：考试间隙的倒计时
    QColor progress_bg;           // 进度条底槽（兼作区域分隔线）
    QColor progress_fill;         // 进度条已填充部分
    QColor schedule_done;         // 日程行：已结束
    QColor schedule_active_bg;    // 日程行：进行中的高亮底色
    QColor schedule_active_text;  // 日程行：进行中的文字
    QColor exit_hotspot;          // 左下角长按退出圆点：未激活时的颜色
    QColor exit_hotspot_text;     // 圆点上那个图标的颜色
    QColor exit_hold_1;           // 长按第 1 秒（浅红）
    QColor exit_hold_2;           // 长按第 2 秒（中红）
    QColor exit_hold_3;           // 长按第 3 秒（深红，同时退出程序）

    // ---- 1.1.005 主题化新增字段（只能追加在末尾）----
    QColor bg_gradient_end;       // 背景渐变的终点色
    QColor progress_fill_end;     // 进度条 / 倒计时渐变的终点色
    QColor accent_secondary;      // 装饰光晕、第二强调色
};

inline const Palette kLight = {
    .bg = hex("#f5f5f7"),
    .text_primary = hex("#1a1a2e"),
    .text_secondary = hex("#6b7280"),
    .status_normal = hex("#059669"),      // 深翠绿：白底上 3.3:1，远看清楚
    .status_warning = hex("#d97706"),     // 深琥珀：3.1:1（原 #f59e0b 只有 1.97:1）
    .status_urgent = hex("#dc2626"),      // 深红：5.1:1（原 #ef4444 只有 3.46:1）
    .status_gap = hex("#3b82f6"),
    .progress_bg = hex("#d1d5db"),        // 底槽加深，白底上有存在感
    .progress_fill = hex("#10b981"),
    .schedule_done = hex("#6b7280"),      // 已结束行：灰调深，2.33 -> 4.4:1
    .schedule_active_bg = hex("#ecfdf5"),
    .schedule_active_text = hex("#047857"), // 深绿，压在浅绿底上能看清
    .exit_hotspot = hex("#e0e0e3"),
    .exit_hotspot_text = hex("#000000"),
    .exit_hold_1 = hex("#fca5a5"),
    .exit_hold_2 = hex("#ef4444"),
    .exit_hold_3 = hex("#dc2626"),
    .bg_gradient_end = hex("#e8eef7"),
    .progress_fill_end = hex("#059669"),
    .accent_secondary = hex("#60a5fa"),
};

inline const Palette kDark = {
    .bg = hex("#1a1a2e"),
    .text_primary = hex("#ffffff"),
    .text_secondary = hex("#a0a0b0"),
    .status_normal = hex("#4ade80"),
    .status_warning = hex("#fbbf24"),
    .status_urgent = hex("#ef4444"),
    .status_gap = hex("#60a5fa"),
    .progress_bg = hex("#2d2d44"),
    .progress_fill = hex("#4ade80"),
    .schedule_done = hex("#6b7280"),
    .schedule_active_bg = hex("#2d2d44"),
    .schedule_active_text = hex("#4ade80"),
    .exit_hotspot = hex("#2a2a42"),
    .exit_hotspot_text = hex("#000000"),
    .exit_hold_1 = hex("#fca5a5"),
    .exit_hold_2 = hex("#ef4444"),
    .exit_hold_3 = hex("#dc2626"),
    .bg_gradient_end = hex("#111827"),
    .progress_fill_end = hex("#60a5fa"),
    .accent_secondary = hex("#38bdf8"),
};

// 主题 01 · 青植（绿）：清新、生长、校园
inline const Palette kGreen = {
    .bg = hex("#f4fff8"),
    .text_primary = hex("#04281c"),
    .text_secondary = hex("#5c8272"),
    .status_normal = hex("#047857"),
    .status_warning = hex("#d97706"),
    .status_urgent = hex("#dc2626"),
    .status_gap = hex("#0284c7"),
    .progress_bg = QColor(5, 150, 105, 36),
    .progress_fill = hex("#34d399"),
    .schedule_done = hex("#6f8c80"),
    .schedule_active_bg = hex("#d1fae5"),
    .schedule_active_text = hex("#046c4e"),
    .exit_hotspot = hex("#d1fae5"),
    .exit_hotspot_text = hex("#04281c"),
    .exit_hold_1 = hex("#fca5a5"),
    .exit_hold_2 = hex("#ef4444"),
    .exit_hold_3 = hex("#dc2626"),
    .bg_gradient_end = hex("#e6f8ff"),
    .progress_fill_end = hex("#84cc16"),
    .accent_secondary = hex("#67e8f9"),
};

// 主题 02 · 霓虹夜（黑）：电竞、荧光、未来
inline const Palette kBlack = {
    .bg = hex("#06070b"),
    .text_primary = hex("#f4f8fc"),
    .text_secondary = hex("#8d9cb6"),
    .status_normal = hex("#3ff0ad"),
    .status_warning = hex("#fbbf24"),
    .status_urgent = hex("#ff4d6d"),
    .status_gap = hex("#38bdf8"),
    .progress_bg = QColor(255, 255, 255, 26),
    .progress_fill = hex("#5ef1c2"),
    .schedule_done = hex("#74809a"),
    .schedule_active_bg = QColor(62, 224, 240, 23),
    .schedule_active_text = hex("#7df3ce"),
    .exit_hotspot = hex("#141827"),
    .exit_hotspot_text = hex("#f4f8fc"),
    .exit_hold_1 = hex("#fca5a5"),
    .exit_hold_2 = hex("#ef4444"),
    .exit_hold_3 = hex("#dc2626"),
    .bg_gradient_end = hex("#0b0d17"),
    .progress_fill_end = hex("#3ee0f0"),
    .accent_secondary = hex("#8b5cf6"),
};

// 主题 03 · 晴空（蓝）：明快、通透、少年感
inline const Palette kBlue = {
    .bg = hex("#f2f8ff"),
    .text_primary = hex("#08243d"),
    .text_secondary = hex("#57799e"),
    .status_normal = hex("#0b63f6"),      // 蓝主题的“进行中”是蓝，不是绿
    .status_warning = hex("#d97706"),
    .status_urgent = hex("#dc2626"),
    .status_gap = hex("#0891b2"),
    .progress_bg = QColor(37, 99, 235, 33),
    .progress_fill = hex("#2563eb"),
    .schedule_done = hex("#5f7a92"),
    .schedule_active_bg = QColor(219, 235, 255, 230),
    .schedule_active_text = hex("#1246c9"),
    .exit_hotspot = hex("#dbeafe"),
    .exit_hotspot_text = hex("#08243d"),
    .exit_hold_1 = hex("#fca5a5"),
    .exit_hold_2 = hex("#ef4444"),
    .exit_hold_3 = hex("#dc2626"),
    .bg_gradient_end = hex("#f3f6ff"),
    .progress_fill_end = hex("#22d3ee"),
    .accent_secondary = hex("#67e8f9"),
};

// 非法值 / 空值统一回落到 "light"；大小写不敏感。
inline QString normalizeKey(const QString &name)
{
    const QString n = name.trimmed().toLower();
    if (n == QLatin1String("dark") || n == QLatin1String("black")
        || n == QLatin1String("green") || n == QLatin1String("blue")
        || n == QLatin1String("light"))
        return n;
    return QStringLiteral("light");
}

inline const Palette &get(const QString &name)
{
    const QString n = normalizeKey(name);
    if (n == QLatin1String("dark"))  return kDark;
    if (n == QLatin1String("green")) return kGreen;
    if (n == QLatin1String("black")) return kBlack;
    if (n == QLatin1String("blue"))  return kBlue;
    return kLight;
}

inline QString displayName(const QString &name)
{
    const QString n = normalizeKey(name);
    if (n == QLatin1String("dark"))  return QStringLiteral("深色");
    if (n == QLatin1String("green")) return QStringLiteral("青植·绿");
    if (n == QLatin1String("black")) return QStringLiteral("霓虹夜·黑");
    if (n == QLatin1String("blue"))  return QStringLiteral("晴空·蓝");
    return QStringLiteral("浅色");
}

inline bool isDark(const Palette &palette)
{
    return palette.bg.lightness() < 128;
}

} // namespace theme

# -*- coding: utf-8 -*-
"""
考试时钟 · 状态判断

职责：给定「当前时间」和「考试列表」，判断处于四种状态中的哪一种，
并直接产出 ui.render() 需要的那份显示数据。
本模块不碰界面、不读文件，纯计算，方便单独跑自测。
"""

from datetime import datetime, timedelta
from enum import Enum

from exam_data import Exam      # 只借用它的结构定义，状态判断本身不关心数据来自哪里

# 中文星期：datetime.weekday() 返回 0=星期一 ... 6=星期日
WEEKDAY_CN = "一二三四五六日"

# 剩余多久算「快结束了」/「马上结束」
WARNING_SECONDS = 15 * 60
URGENT_SECONDS = 5 * 60


class State(Enum):
    """四种考试状态。"""

    BEFORE_ALL = "before_all"          # 今日考试还没开始
    IN_PROGRESS = "in_progress"        # 正在考试
    BETWEEN_EXAMS = "between_exams"    # 两场考试之间的间隙
    AFTER_ALL = "after_all"            # 今日考试全部结束


# ============================================================================
# 一、状态判断
# ============================================================================

def get_status(exams, now):
    """
    判断当前状态，返回 (状态, 当前考试, 下一场考试)。

    判定顺序：
      1. now 落在某个 [start, end) 区间内 -> IN_PROGRESS
         （now 正好等于 start 算刚开始；正好等于 end 算已结束，
           会落到下面的分支，所以不会出现负数倒计时）
      2. 否则找第一场 start > now 的考试：
         - 找到，且 now 早于第一场 -> BEFORE_ALL
         - 找到 -> BETWEEN_EXAMS
         - 没找到 -> AFTER_ALL
    exams 必须已按 start 升序（exam_data.parse_exams 保证）。
    """
    current = None
    for exam in exams:
        if exam.start <= now < exam.end:
            current = exam
            break

    if current is not None:
        # 正在考试时，下一场 = 之后第一场（正好是最后一场时就没有下一场）
        nxt = next((e for e in exams if e.start > now), None)
        return State.IN_PROGRESS, current, nxt

    nxt = next((e for e in exams if e.start > now), None)
    if nxt is None:
        return State.AFTER_ALL, None, None
    if now < exams[0].start:
        return State.BEFORE_ALL, None, nxt
    return State.BETWEEN_EXAMS, None, nxt


def countdown_kind(remaining_seconds):
    """
    剩余秒数 -> 倒计时颜色语义（ui.COLOR_FIELD 里认识的语义名）：
        > 15 分钟   -> text_primary（主题的主要文字色：浅色主题是深色字，深色主题是白字）
        5 ~ 15 分钟 -> warning     （橙）
        < 5 分钟    -> urgent      （红，第 4 步再补闪烁）
    注意这里不要返回 "normal"：ui.COLOR_FIELD 里的 "normal" 指向 status_normal（绿色），
    那是「考试进行中」这个标签的颜色，不是倒计时的颜色。
    """
    if remaining_seconds < URGENT_SECONDS:
        return "urgent"
    if remaining_seconds <= WARNING_SECONDS:
        return "warning"
    return "text_primary"


def get_state_snapshot(exams, now):
    """
    返回 (状态, 当前考试, 剩余秒数) 三元组，供 main 在相邻两次刷新之间做比较。

    剩余秒数的含义随状态而变：
        进行中   -> 距本场结束还有多少秒
        开考前 / 间隙 -> 距下一场开考还有多少秒
        全部结束 -> None
    """
    state, current, nxt = get_status(exams, now)
    if state is State.IN_PROGRESS:
        return state, current, int((current.end - now).total_seconds())
    if state in (State.BEFORE_ALL, State.BETWEEN_EXAMS):
        return state, nxt, int((nxt.start - now).total_seconds())
    return state, None, None


def detect_events(prev_state, prev_exam, prev_remaining_sec,
                  curr_state, curr_exam, curr_remaining_sec):
    """
    比较相邻两次刷新的状态，返回这一次需要响铃的事件列表，
    元素是 "start" / "end" / "warning"。

    界面每秒刷新一次，而铃声「只在切换那一瞬间响一次」，靠的就是这个比较：
    只有状态真的发生跳变的那一次 tick 才会返回事件；之后状态不再变化，
    比较结果永远是「没变化」，所以不会因为每秒刷新而重复响。

    prev_state 传 None 表示程序刚启动，这一次不触发任何铃声
    （否则开机时正好在考试中，会莫名其妙响一嗓子）。
    """
    if prev_state is None:
        return []

    events = []
    was_running = prev_state is State.IN_PROGRESS
    is_running = curr_state is State.IN_PROGRESS

    if not was_running and is_running:
        events.append("start")              # 考试开始
    elif was_running and not is_running:
        events.append("end")                # 考试结束
    elif was_running and is_running:
        # 同一场考试进行中：剩余时间第一次跌破 5 分钟
        if (prev_remaining_sec is not None and curr_remaining_sec is not None
                and prev_remaining_sec > URGENT_SECONDS >= curr_remaining_sec):
            events.append("warning")

    return events


# ============================================================================
# 二、时间格式化
# ============================================================================

def format_hms(delta):
    """
    时间差 -> "01:24:33"。
    小时按总小时数算，所以跨天的间隔会显示成 "15:23:45" 这样。
    负数一律按 0 处理，保证界面上永远不会出现负倒计时。
    """
    if delta < timedelta(0):
        delta = timedelta(0)
    total = int(delta.total_seconds())
    hours, rest = divmod(total, 3600)
    minutes, seconds = divmod(rest, 60)
    return f"{hours:02d}:{minutes:02d}:{seconds:02d}"


def format_cn(delta):
    """时间差 -> 口语化的 "1小时24分" / "18分" / "35秒"。"""
    if delta < timedelta(0):
        delta = timedelta(0)
    total = int(delta.total_seconds())
    if total < 60:
        return f"{total}秒"
    minutes = total // 60
    hours, minutes = divmod(minutes, 60)
    if hours and minutes:
        return f"{hours}小时{minutes}分"
    if hours:
        return f"{hours}小时"
    return f"{minutes}分"


def format_date_cn(moment):
    """datetime -> "2026-06-07 星期日"。"""
    return f"{moment:%Y-%m-%d} 星期{WEEKDAY_CN[moment.weekday()]}"


# ============================================================================
# 三、产出界面数据
# ============================================================================

def _schedule_rows(today_exams, now):
    """
    底部「今日安排」的每一行。
    行状态：已结束 done / 进行中 now / 未开始 todo。
    """
    rows = []
    for exam in today_exams:
        if exam.end <= now:
            state, icon, countdown = "done", "✓", "已结束"
        elif exam.start <= now:
            state, icon, countdown = "now", "▶", "剩余 " + format_cn(exam.end - now)
        else:
            state, icon, countdown = "todo", "○", "距开考 " + format_cn(exam.start - now)
        rows.append({
            "icon": icon,
            "subject": exam.subject,
            "time_range": f"{exam.start:%H:%M} - {exam.end:%H:%M}",
            "countdown": countdown,
            "state": state,
        })
    return rows


def build_display(exams, now, exam_name):
    """
    组装 ui.render() 需要的完整数据结构（字段名与第 1 步的演示数据完全一致）。

    跨天处理：
      - 主倒计时用 HH:MM:SS，跨天时显示成 "15:23:45" 这种总时长
      - 底部日程只列「今天」的考试（按 start 的日期过滤）
    """
    state, current, nxt = get_status(exams, now)
    today_exams = [e for e in exams if e.start.date() == now.date()]

    data = {
        "exam_name": exam_name,
        "error_text": None,                     # 由 main.py 按读取结果决定是否填
        "date_text": format_date_cn(now),
        "clock_text": now.strftime("%H:%M:%S"),

        # 下面这些按状态覆盖，先给一套安全的默认值
        "subject": "—",
        "status_label": "",
        "status_kind": "normal",
        "countdown_text": "--:--:--",
        "countdown_kind": "gap",
        "progress": 0.0,
        "progress_kind": "progress_fill",
        "progress_text": "",

        "schedule_title": "今日安排",
        "schedule": _schedule_rows(today_exams, now),
    }

    if state is State.IN_PROGRESS:
        total = current.end - current.start
        elapsed = now - current.start
        remain = current.end - now
        ratio = (elapsed / total) if total.total_seconds() > 0 else 1.0
        ratio = min(1.0, max(0.0, ratio))
        data.update(
            subject=current.subject,
            status_label="考试进行中",
            status_kind="normal",
            countdown_text=format_hms(remain),
            countdown_kind=countdown_kind(remain.total_seconds()),
            progress=ratio,
            progress_text=f"已考 {round(ratio * 100)}% · 剩余 {format_cn(remain)}",
        )

    elif state in (State.BEFORE_ALL, State.BETWEEN_EXAMS):
        remain = nxt.start - now
        data.update(
            subject=nxt.subject,
            status_label="距第一科开考" if state is State.BEFORE_ALL else "距下一科开考",
            status_kind="gap",
            countdown_text=format_hms(remain),
            countdown_kind="gap",               # 间隙状态：蓝色
            progress=0.0,                       # 还没开考，进度条留空
            progress_text=f"本场 {nxt.start:%H:%M} - {nxt.end:%H:%M}",
        )

    else:   # AFTER_ALL
        # 提醒：按当前判定规则，「全部结束」就意味着已经没有 start > now 的考试，
        # 所以正常情况下这里不会再出现「下一场」。下面保留一个防御性分支，
        # 万一以后把规则改成「只看今天」，预告下一场的逻辑也能直接用。
        later = next((e for e in exams if e.start > now), None)
        if later is not None:                   # 防御性分支，正常不会走到
            data.update(
                subject="今日考试已全部结束" if today_exams else "今日没有考试安排",
                status_label=f"下一场：{later.start:%m-%d} "
                             f"星期{WEEKDAY_CN[later.start.weekday()]} "
                             f"{later.start:%H:%M} {later.subject}",
                status_kind="gap",
                countdown_text=format_hms(later.start - now),
                countdown_kind="gap",
                progress=1.0 if today_exams else 0.0,
                progress_text=(f"今日 {len(today_exams)} 场考试全部结束" if today_exams
                               else f"下一场 {later.start:%m-%d} {later.start:%H:%M} {later.subject}"),
            )
        elif today_exams:
            # 今天有考试，而且全部考完了
            data.update(
                subject="今日考试已全部结束",
                status_label="本场考试已全部结束",
                status_kind="gap",
                countdown_text="--:--:--",
                countdown_kind="gap",
                progress=1.0,
                progress_text=f"今日 {len(today_exams)} 场考试全部结束",
            )
        else:
            # 今天本来就没有安排考试，后面也没有了（例如整场考试早已结束）
            data.update(
                subject="考试已全部结束",
                status_label="今日没有考试安排",
                status_kind="gap",
                countdown_text="--:--:--",
                countdown_kind="gap",
                progress=0.0,
                progress_text="本场考试已全部结束" if exams else "请在 exams.json 里配置考试",
            )

    return data


# ============================================================================
# 四、自测：固定数据 + 固定时间，不读文件
# ============================================================================

def _self_test():
    exams = [
        # 与 exams.json 保持一致：语文 08:00-08:45
        Exam("语文", datetime(2026, 6, 7, 8, 0), datetime(2026, 6, 7, 8, 45)),
        Exam("数学", datetime(2026, 6, 7, 9, 0), datetime(2026, 6, 7, 11, 0)),
        Exam("英语", datetime(2026, 6, 7, 13, 30), datetime(2026, 6, 7, 15, 0)),
        Exam("物理", datetime(2026, 6, 7, 15, 30), datetime(2026, 6, 7, 17, 0)),
        Exam("化学", datetime(2026, 6, 8, 9, 0), datetime(2026, 6, 8, 10, 30)),
    ]

    cases = [
        ("开考前（全部考试都没开始）", datetime(2026, 6, 7, 7, 30), State.BEFORE_ALL),
        ("语文刚开始（正好 8:00，等于 start）", datetime(2026, 6, 7, 8, 0), State.IN_PROGRESS),
        ("语文刚结束（正好 8:45，等于 end）", datetime(2026, 6, 7, 8, 45), State.BETWEEN_EXAMS),
        ("数学进行中（9:30）", datetime(2026, 6, 7, 9, 30), State.IN_PROGRESS),
        ("数学刚结束（正好 11:00，等于 end）", datetime(2026, 6, 7, 11, 0), State.BETWEEN_EXAMS),
        ("午休间隙（12:00，下一科英语）", datetime(2026, 6, 7, 12, 0), State.BETWEEN_EXAMS),
        ("英语刚开始（正好 13:30，等于 start）", datetime(2026, 6, 7, 13, 30), State.IN_PROGRESS),
        ("晚上 23:00（下一科是 6/8 化学，跨天）", datetime(2026, 6, 7, 23, 0), State.BETWEEN_EXAMS),
        ("全部考完（6/9 12:00）", datetime(2026, 6, 9, 12, 0), State.AFTER_ALL),
    ]

    line = "-" * 150
    print("=" * 150)
    print("考试时钟 · scheduler 自测（固定时间，不读文件）")
    print("=" * 150)
    header = (f"{'':5}{'场景':<32} | {'now':<16} | {'期望状态':<14} | {'实际状态':<14} | "
              f"{'科目':<6} | {'状态标签':<12} | 倒计时")
    print(header)
    print(line)

    failed = 0
    for desc, now, expected in cases:
        state, _current, _nxt = get_status(exams, now)
        data = build_display(exams, now, "2026年期末考试")
        ok = state is expected
        failed += 0 if ok else 1
        print(f"{'OK' if ok else 'FAIL':<5}{desc:<32} | {now:%Y-%m-%d %H:%M}  | "
              f"{expected.name:<14} | {state.name:<14} | {data['subject']:<6} | "
              f"{data['status_label']:<12} | {data['countdown_text']}")

    print(line)
    print("底部日程（6/7 12:00 —— 只列当天 4 场，6/8 的化学不出现）：")
    for row in build_display(exams, datetime(2026, 6, 7, 12, 0), "x")["schedule"]:
        print(f"      {row['icon']} {row['subject']:<4}{row['time_range']:<16}"
              f"{row['countdown']:<12}state={row['state']}")

    print("底部日程（6/8 08:00 —— 当天只有化学一场）：")
    for row in build_display(exams, datetime(2026, 6, 8, 8, 0), "x")["schedule"]:
        print(f"      {row['icon']} {row['subject']:<4}{row['time_range']:<16}"
              f"{row['countdown']:<12}state={row['state']}")

    print(line)
    print(f"合计 {len(cases)} 个场景，失败 {failed} 个")
    print("说明：你给的场景 1「08:30 -> BEFORE_ALL」与场景 2、3 是矛盾的 —— "
          "语文是 08:00-08:45，08:30 必然落在语文考试区间内（应当是 IN_PROGRESS）。")
    print("      这里按场景 2、3 的口径保留语文 08:00-08:45，"
          "BEFORE_ALL 改用「07:30 开考前」来验证。")


if __name__ == "__main__":
    # 直接跑本文件即可自测：python scheduler.py
    _self_test()

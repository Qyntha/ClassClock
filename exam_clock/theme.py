# -*- coding: utf-8 -*-
"""
考试时钟 · 配色主题（集中管理）

整个程序里所有颜色都从这里的 THEMES 取，其它模块不出现任何硬编码色值。
主题由 exams.json 顶层的 "theme" 字段决定，启动时读一次，运行中不再切换。

字段用途说明：
    bg                   窗口 / 画布背景色
    text_primary         主要文字：考试名称、科目名、倒计时默认色、未开始日程行
    text_secondary       次要文字：日期、进度文字、辅助说明
    status_normal        正常状态（绿）：考试进行中、状态正常
    status_warning       警告状态（橙）：剩余 5~15 分钟
    status_urgent        紧急状态（红）：剩余 <5 分钟、读取出错提示
    status_gap           间隙状态（蓝）：考试间隙的倒计时
    progress_bg          进度条底槽（同时用作区域分隔线，颜色足够淡）
    progress_fill        进度条已填充部分
    schedule_done        日程行：已结束（灰）
    schedule_active_bg   日程行：进行中的高亮底色
    schedule_active_text 日程行：进行中的文字
    exit_hotspot         左下角长按退出圆点：未激活时的颜色（贴近背景，几乎看不见）
    exit_hotspot_text    长按退出圆点上的 "x" 文字色
    exit_hold_1          长按第 1 秒：浅红
    exit_hold_2          长按第 2 秒：中红
    exit_hold_3          长按第 3 秒：深红（同一时刻退出程序）
"""

THEMES = {
    # ------------------------------------------------------------ 浅灰白主题
    "light": {
        "bg": "#f5f5f7",
        "text_primary": "#1a1a2e",
        "text_secondary": "#6b7280",
        "status_normal": "#10b981",
        "status_warning": "#f59e0b",
        "status_urgent": "#ef4444",
        "status_gap": "#3b82f6",
        "progress_bg": "#e5e7eb",
        "progress_fill": "#10b981",
        "schedule_done": "#9ca3af",
        "schedule_active_bg": "#ecfdf5",
        "schedule_active_text": "#10b981",
        # ---- 左下角长按退出圆点 ----
        "exit_hotspot": "#e0e0e3",        # 比背景 #f5f5f7 深一档，平时几乎看不见
        "exit_hotspot_text": "#000000",   # 圆点上的 x
        "exit_hold_1": "#fca5a5",         # 长按 1 秒：浅红
        "exit_hold_2": "#ef4444",         # 长按 2 秒：中红
        "exit_hold_3": "#dc2626",         # 长按 3 秒：深红
    },
    # ------------------------------------------------------------ 深色主题
    "dark": {
        "bg": "#1a1a2e",
        "text_primary": "#ffffff",
        "text_secondary": "#a0a0b0",
        "status_normal": "#4ade80",
        "status_warning": "#fbbf24",
        "status_urgent": "#ef4444",
        "status_gap": "#60a5fa",
        "progress_bg": "#2d2d44",
        "progress_fill": "#4ade80",
        "schedule_done": "#6b7280",
        "schedule_active_bg": "#2d2d44",
        "schedule_active_text": "#4ade80",
        # ---- 左下角长按退出圆点 ----
        "exit_hotspot": "#2a2a42",        # 比背景 #1a1a2e 亮一档，平时几乎看不见
        "exit_hotspot_text": "#000000",   # 圆点上的 x
        "exit_hold_1": "#fca5a5",         # 长按 1 秒：浅红
        "exit_hold_2": "#ef4444",         # 长按 2 秒：中红
        "exit_hold_3": "#dc2626",         # 长按 3 秒：深红
    },
}

# 默认主题：exams.json 里 theme 字段缺失或值非法时使用
DEFAULT_THEME = "light"


def resolve_theme_name(name):
    """
    把 exams.json 里读到的任意值规范化成一个合法主题名。
    合法值（"light" / "dark"，自动去空格、忽略大小写）原样返回；
    缺失、拼错、甚至类型不对（数字、数组等）一律返回默认主题名。
    """
    if isinstance(name, str):
        name = name.strip().lower()
        if name in THEMES:
            return name
    return DEFAULT_THEME


def get_theme(name):
    """
    按名称取配色字典；名称缺失或非法时回落到默认主题（浅灰白）。
    """
    return THEMES[resolve_theme_name(name)]

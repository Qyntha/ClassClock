# -*- coding: utf-8 -*-
"""
考试时钟 · 界面绘制层

职责：把一份「显示数据」渲染成 1920×1080 的全屏画面。
本模块不含任何硬编码色值，颜色一律通过 self.color(语义名) 从 theme 字典取。

render(data) 需要的数据结构：
    {
        "exam_name":      "2026年期末考试",        # 顶部条左侧
        "error_text":     None / "无法读取 exams.json",  # 非空时在时钟左侧红色提示
        "date_text":      "2026-06-07 星期日",     # 顶部条左侧（星期几）
        "clock_text":     "09:35:27",             # 顶部条右侧 HH:MM:SS

        "subject":        "数学",                 # 中部：当前/下一科科目名
        "status_label":   "考试进行中",
        "status_kind":    "normal",               # 语义颜色名，见 COLOR_FIELD
        "countdown_text": "01:24:33",
        # 倒计时颜色语义，由 scheduler.countdown_kind() 给出：
        # text_primary（>15 分钟）/ warning（5~15 分钟）/ urgent（<5 分钟）/ gap（间隙）
        "countdown_kind": "text_primary",

        "progress":       0.35,                   # 0.0 ~ 1.0
        "progress_kind":  "progress_fill",        # 可选，默认 progress_fill
        "progress_text":  "已考 35% · 剩余 1小时24分",

        "schedule_title": "今日安排",
        "schedule": [
            {"icon": "✓", "subject": "语文", "time_range": "08:00 - 08:45",
             "countdown": "已结束", "state": "done"},   # done / now / todo
        ],
    }
"""

import sys
import tkinter as tk

# ============================================================================
# 一、布局常量（全部按 1920×1080 设计稿书写）
# ============================================================================

DESIGN_W, DESIGN_H = 1920, 1080

# 预览模式下的整体缩放比（变成 1280×720 的普通窗口）
PREVIEW_SCALE = 2 / 3

# 三段式纵向分界
TOP_BAR_H = 108                     # 顶部条 10%
MAIN_TOP, MAIN_BOTTOM = 108, 756    # 中部主区域 60%
BOTTOM_TOP = 756                    # 底部日程条 30%

# 字体：用「负数字号」表示像素大小，避免 Windows 系统缩放把布局撑变形
FONT_FAMILY = "Microsoft YaHei"   # 中文界面字体
FONT_NUM = "Consolas"             # 数字等宽字体：时钟/倒计时跳秒时不左右抖动

# ---- 左下角「长按 3 秒退出」热区（触摸一体机没有键盘，靠这个退出）----
# 圆心：距左边 30px + 半径 12px = 42；距底边 30px + 半径 12px = 42
HOTSPOT_X = 42
HOTSPOT_Y = DESIGN_H - 42
HOTSPOT_IDLE = -1          # 未按下
HOTSPOT_HOLD_SECONDS = 3   # 长按满 3 秒退出
HIT_RADIUS = 48            # 命中半径：比圆点大得多，手指按不准也能摸到

# 长按状态 -> 圆点半径（设计稿像素）
#   -1 未激活 24px / 0 手指刚按下 28px / 1、2 逐秒变大 / 3 满 3 秒 36px
HOTSPOT_RADIUS = {HOTSPOT_IDLE: 12, 0: 14, 1: 15, 2: 16, 3: 18}
# 长按状态 -> 颜色语义名（未激活和刚按下都用「贴近背景」的那个色）
HOTSPOT_COLOR_KIND = {HOTSPOT_IDLE: "exit_hotspot", 0: "exit_hotspot",
                      1: "exit_hold_1", 2: "exit_hold_2", 3: "exit_hold_3"}

# ---- 右下角「打开编辑器」小按钮（和左下角退出圆点一样低调）----
EDIT_BTN_X = DESIGN_W - 42
EDIT_BTN_Y = DESIGN_H - 42
EDIT_BTN_RADIUS = 12        # 平时直径 24px，按下时放大一点给触摸反馈

# ============================================================================
# 二、语义颜色名 -> theme 字典字段
#     整个 UI 只有这一处做颜色映射，界面代码里写的是「语义」而不是色值。
# ============================================================================

COLOR_FIELD = {
    "bg": "bg",                             # 画布背景
    "text_primary": "text_primary",         # 科目名、倒计时默认色、未开始日程
    "text_secondary": "text_secondary",     # 日期、进度文字、辅助说明
    "divider": "progress_bg",               # 区域分隔线（借用底槽色，足够淡）
    "progress_bg": "progress_bg",           # 进度条底槽
    "progress_fill": "progress_fill",       # 进度条填充
    "normal": "status_normal",              # 正常状态（绿）
    "warning": "status_warning",            # 警告状态（橙）
    "urgent": "status_urgent",              # 紧急状态（红）
    "gap": "status_gap",                    # 间隙状态（蓝）
    "done": "schedule_done",                # 日程：已结束
    "active_text": "schedule_active_text",  # 日程：进行中文字
    "active_bg": "schedule_active_bg",      # 日程：进行中底色
    "exit_hotspot": "exit_hotspot",            # 退出圆点：未激活
    "exit_hotspot_text": "exit_hotspot_text",  # 退出圆点上的 x
    "exit_hold_1": "exit_hold_1",              # 长按第 1 秒
    "exit_hold_2": "exit_hold_2",              # 长按第 2 秒
    "exit_hold_3": "exit_hold_3",              # 长按第 3 秒
}


def rounded_rect(canvas, x0, y0, x1, y1, r, fill):
    """
    在画布上画一个「实心圆角矩形」，返回组成它的元素 id 列表。
    做法：4 个圆角 + 2 个矩形精确拼合（比平滑多边形更规整，长条不会弯曲）。
    """
    r = max(0.0, min(r, (x1 - x0) / 2.0, (y1 - y0) / 2.0))
    if r < 1:   # 太扁 / 太窄就不做圆角
        return [canvas.create_rectangle(x0, y0, x1, y1, fill=fill, outline="")]
    d = r * 2
    return [
        canvas.create_oval(x0, y0, x0 + d, y0 + d, fill=fill, outline=""),
        canvas.create_oval(x1 - d, y0, x1, y0 + d, fill=fill, outline=""),
        canvas.create_oval(x0, y1 - d, x0 + d, y1, fill=fill, outline=""),
        canvas.create_oval(x1 - d, y1 - d, x1, y1, fill=fill, outline=""),
        canvas.create_rectangle(x0 + r, y0, x1 - r, y1, fill=fill, outline=""),
        canvas.create_rectangle(x0, y0 + r, x1, y1 - r, fill=fill, outline=""),
    ]


# ============================================================================
# 三、界面类
# ============================================================================

class ExamClockUI:
    def __init__(self, root: tk.Tk, theme: dict, preview: bool = False):
        """
        root    : Tk 主窗口
        theme   : theme.get_theme() 返回的配色字典
        preview : True 时用普通窗口 + 2/3 缩放预览，方便开发机调试
        """
        self.root = root
        self.theme = theme
        self.preview = preview
        self.scale = PREVIEW_SCALE if preview else 1.0

        # 保存需要动态改动的画布元素 id（第 2、4 步刷新时只改这些元素）
        self.items = {}

        # ---- 长按退出用到的状态 ----
        self._hold_stage = HOTSPOT_IDLE   # -1 未按下；0 已按下；1/2/3 长按第几秒
        self._hold_after_id = None        # 长按计时链的 after id，松手时要取消
        self.hotspot_items = []           # 圆点 + x 两个画布元素，重画前先删掉

        # ---- Esc 连按计数用到的状态 ----
        self._esc_count = 0
        self._esc_reset_id = None         # 1 秒后把计数清零的 after id

        # ---- 右下角编辑按钮 ----
        # 由 main.py 赋值成「打开编辑器」的回调；为 None 时这个按钮根本不画出来
        self.on_edit = None
        self._edit_pressed = False
        self.edit_items = []              # 圆点 + 图标两个画布元素
        self._unknown_colors = set()      # 只对「拼错的语义名」警告一次

        self._setup_window()
        # 用 Canvas 而不是 grid/pack，是为了让 1920×1080 的坐标完全可控
        self.canvas = tk.Canvas(
            root, width=self.S(DESIGN_W), height=self.S(DESIGN_H),
            bg=self.color("bg"), highlightthickness=0, bd=0,
        )
        self.canvas.pack(fill="both", expand=True)

        # 触摸一体机上手指按下 / 抬起，Tk 都会当成 <ButtonPress-1> / <ButtonRelease-1>
        self.canvas.bind("<ButtonPress-1>", self._on_press)
        self.canvas.bind("<ButtonRelease-1>", self._on_release)
        root.bind("<Escape>", self.on_escape)
        root.bind("<F11>", self.toggle_fullscreen)

    # ------------------------------------------------------------ 基础工具
    def S(self, v):
        """设计稿尺寸 -> 实际像素尺寸（预览模式下自动缩放）。"""
        return int(round(v * self.scale))

    def color(self, kind):
        """
        语义颜色名 -> 当前主题的具体色值。
        语义名写错时不要默默顶一个错颜色上去（这种错误在界面上很难看出来），
        所以这里打一次控制台警告，方便排查。
        """
        field = COLOR_FIELD.get(kind)
        if field is None:
            if kind not in self._unknown_colors:
                self._unknown_colors.add(kind)
                print(f"[考试时钟] 未知的颜色语义 {kind!r}，已回落到主要文字色", file=sys.stderr)
            field = "text_primary"
        return self.theme.get(field) or self.theme["text_primary"]

    def _font(self, size, bold=False):
        """中文界面字体。"""
        return (FONT_FAMILY, -self.S(size), "bold" if bold else "normal")

    def _num_font(self, size, bold=False):
        """数字字体（等宽）。"""
        return (FONT_NUM, -self.S(size), "bold" if bold else "normal")

    # ---------------------------------------------------------------- 窗口
    def _setup_window(self):
        self.root.title("考试时钟")
        self.root.configure(bg=self.color("bg"))
        if self.preview:
            # 预览：普通窗口。只指定位置不指定尺寸，让窗口自适应画布，
            # 避免标题栏把底部日程行裁掉。
            self.root.geometry("+60+60")
            self.root.resizable(False, False)
        else:
            # 正式：无边框全屏。-fullscreen 在 Windows 上就是无边框铺满屏幕，
            # 比 overrideredirect 更稳（不会被任务栏或其他窗口干扰）。
            self.root.attributes("-fullscreen", True)
            self.root.geometry(f"{DESIGN_W}x{DESIGN_H}+0+0")   # 兜底，锁定 1920×1080
            self.root.resizable(False, False)

    def on_escape(self, _event=None):
        """
        Esc 键兜底（有键盘的场景）：
            连按 3 次（每次间隔不超过 1 秒）-> 直接退出程序；
            只按 1 次 -> 仍然只是退出全屏，保持原有行为。
        计数用 root.after() 在 1 秒后自动清零，不用 time.sleep。
        """
        self._esc_count += 1

        # 每次按下都重置「1 秒冷却」：这段时间内没有下一次按键，计数就自动归零
        if self._esc_reset_id is not None:
            self.root.after_cancel(self._esc_reset_id)
        self._esc_reset_id = self.root.after(1000, self._reset_esc_count)

        if self._esc_count >= 3:
            self._exit_app()
            return

        # 只有第 1 次按 Esc 才退出全屏。第 2 次如果又切一次全屏，
        # 画面会在全屏/窗口之间来回跳，连按的手感反而像卡住了。
        if self._esc_count == 1 and not self.preview and self.root.attributes("-fullscreen"):
            self.root.attributes("-fullscreen", False)

    def _reset_esc_count(self):
        """1 秒内没有新的 Esc 按下，连按计数清零。"""
        self._esc_reset_id = None
        self._esc_count = 0

    def _exit_app(self):
        """退出程序：先撤掉所有定时器（避免窗口销毁后回调再被触发），再关窗。"""
        for attr in ("_hold_after_id", "_esc_reset_id"):
            after_id = getattr(self, attr)
            if after_id is not None:
                try:
                    self.root.after_cancel(after_id)
                except Exception:
                    pass
                setattr(self, attr, None)
        self.root.destroy()

    # -------------------------------------------------------- 长按退出热区
    def _on_press(self, event):
        """
        手指按下：
            左下角圆点   -> 开始长按（满 3 秒退出程序）
            右下角小按钮 -> 先记一笔，等抬手指时再打开编辑器
            按在别处     -> 忽略
        """
        if self.on_edit is not None and self._hit(event, EDIT_BTN_X, EDIT_BTN_Y):
            self._edit_pressed = True
            self._draw_edit_button()        # 按下立刻变蓝，手指能确认摸到了
            return
        if self._hit(event, HOTSPOT_X, HOTSPOT_Y):
            self._start_hold()

    def _on_release(self, event):
        """手指抬起：取消长按；编辑按钮要「按下和抬起都在这颗按钮上」才算点击。"""
        if self._edit_pressed:
            self._edit_pressed = False
            self._draw_edit_button()
            if self._hit(event, EDIT_BTN_X, EDIT_BTN_Y) and callable(self.on_edit):
                self.on_edit()
            return
        if self._hold_stage != HOTSPOT_IDLE:
            self._cancel_hold()

    def _hit(self, event, cx_design, cy_design):
        """事件坐标是否落在某个小圆按钮的命中范围内（命中半径比圆点大得多）。"""
        cx, cy = self.S(cx_design), self.S(cy_design)
        hit_r = self.S(HIT_RADIUS)
        return (event.x - cx) ** 2 + (event.y - cy) ** 2 <= hit_r ** 2

    def _start_hold(self):
        """
        开始长按：先进入「已按下」状态（圆点立刻放大一点，让手指知道摸到了），
        之后交给 _advance_hold 每秒推进一格。
        """
        self._hold_stage = 0
        self._draw_hotspot()
        self._hold_after_id = self.root.after(1000, self._advance_hold)

    def _advance_hold(self):
        """
        长按计时链：每秒走一格，圆点变红变大；满 3 秒直接退出程序。

        这里用 after 链式调用而不是 time.sleep：
        每格只做「改一下圆点 + 再约下一次」两件事，两次回调之间主线程是空闲的，
        界面照常刷新、时钟照常走秒，长按期间不会有任何卡顿。
        """
        self._hold_after_id = None
        self._hold_stage += 1
        self._draw_hotspot()

        if self._hold_stage >= HOTSPOT_HOLD_SECONDS:
            # 先把深红色真正刷到屏幕上再关窗口，否则退出太快会看不到最后那格反馈
            self.canvas.update_idletasks()
            self._exit_app()
            return

        self._hold_after_id = self.root.after(1000, self._advance_hold)

    def _cancel_hold(self):
        """松手：取消还没触发的 after 回调，状态和外观都回到未按下。"""
        if self._hold_after_id is not None:
            self.root.after_cancel(self._hold_after_id)
            self._hold_after_id = None
        self._hold_stage = HOTSPOT_IDLE
        self._draw_hotspot()

    def toggle_fullscreen(self, _event=None):
        """F11：在全屏与窗口之间切换。"""
        is_full = bool(self.root.attributes("-fullscreen"))
        self.root.attributes("-fullscreen", not is_full)

    # ---------------------------------------------------------------- 重绘
    def render(self, data):
        """按数据 data 重绘整个界面（第 2 步起会每秒调用一次）。"""
        c = self.canvas
        c.delete("all")
        self.items.clear()

        # 背景铺底
        c.create_rectangle(0, 0, self.S(DESIGN_W), self.S(DESIGN_H),
                           fill=self.color("bg"), outline="")

        self._draw_topbar(data)        # 顶部条 10%
        self._draw_main(data)          # 中部主区域 60%
        self._draw_schedule(data)      # 底部日程条 30%
        self._draw_hotspot()           # 左下角长按退出圆点（最后画，保证在最上层）
        self._draw_edit_button()       # 右下角编辑按钮

    # ------------------------------------------------------ 右下角编辑按钮
    def _draw_edit_button(self):
        """
        画右下角的「打开编辑器」小按钮。
        和左下角退出圆点一样低调：平时几乎融进背景，按下时才亮起来；
        每次重绘都按当前状态重画，所以不会被每秒刷新冲掉。
        """
        if self.on_edit is None:
            return
        c = self.canvas
        for item in self.edit_items:
            c.delete(item)

        radius = EDIT_BTN_RADIUS + (3 if self._edit_pressed else 0)
        r = self.S(radius)
        cx, cy = self.S(EDIT_BTN_X), self.S(EDIT_BTN_Y)
        fill = self.color("gap") if self._edit_pressed else self.color("exit_hotspot")
        self.edit_items = [
            c.create_oval(cx - r, cy - r, cx + r, cy + r, fill=fill, outline=""),
            c.create_text(cx, cy, text="✎", fill=self.color("exit_hotspot_text"),
                          font=self._font(14, bold=True)),
        ]

    # ------------------------------------------------------ 左下角退出圆点
    def _draw_hotspot(self):
        """
        画左下角的长按退出圆点。

        重绘一次就要调用一次：时钟每秒整屏重画时，圆点会按当前长按状态重画，
        所以按下的红色反馈不会被每秒刷新冲掉。
        """
        c = self.canvas
        for item in self.hotspot_items:      # 先删掉上一次画的两个元素
            c.delete(item)

        radius = HOTSPOT_RADIUS.get(self._hold_stage, 12)   # 设计稿半径
        r = self.S(radius)                                  # 实际像素半径
        cx, cy = self.S(HOTSPOT_X), self.S(HOTSPOT_Y)
        color = self.color(HOTSPOT_COLOR_KIND.get(self._hold_stage, "exit_hotspot"))

        self.hotspot_items = [
            c.create_oval(cx - r, cy - r, cx + r, cy + r, fill=color, outline=""),
            c.create_text(cx, cy, text="x", fill=self.color("exit_hotspot_text"),
                          # 字号按设计稿半径算，不能再用已缩放的 r，否则预览模式下会被缩两次
                          font=self._font(int(radius * 1.1), bold=True)),
        ]

    # ------------------------------------------------------------ 顶部条
    def _draw_topbar(self, d):
        c = self.canvas
        y = self.S(TOP_BAR_H) // 2      # 纵向居中于 108px 高的条内

        # 右：当前时间 HH:MM:SS（第 2 步改为实时刷新）
        clock_id = c.create_text(
            self.S(DESIGN_W - 60), y, text=d["clock_text"], anchor="e",
            font=self._num_font(48, bold=True), fill=self.color("text_primary"),
        )
        self.items["clock"] = clock_id

        # 右（时钟左边）：读取出错提示，用紧急色，值班老师一眼能看到
        error_text = d.get("error_text")
        if error_text:
            self.items["error"] = c.create_text(
                c.bbox(clock_id)[0] - self.S(40), y, text="⚠ " + error_text, anchor="e",
                font=self._font(36, bold=True), fill=self.color("urgent"),
            )

        # 左：考试名称（48px，主文字色）
        name_id = c.create_text(
            self.S(60), y, text=d["exam_name"], anchor="w",
            font=self._font(48, bold=True), fill=self.color("text_primary"),
        )
        self.items["exam_name"] = name_id

        # 左：日期（星期几）紧跟在考试名称右边，用次要色区分
        self.items["date"] = c.create_text(
            c.bbox(name_id)[2] + self.S(40), y, text=d["date_text"], anchor="w",
            font=self._font(48), fill=self.color("text_secondary"),
        )

        # 顶部分隔线
        c.create_line(0, self.S(TOP_BAR_H), self.S(DESIGN_W), self.S(TOP_BAR_H),
                      fill=self.color("divider"), width=max(1, self.S(2)))

    # ------------------------------------------------------------ 中部主区域
    def _draw_main(self, d):
        c = self.canvas
        cx = self.S(DESIGN_W / 2)       # 水平中线

        # 科目名：100px
        self.items["subject"] = c.create_text(
            cx, self.S(200), text=d["subject"], anchor="center",
            font=self._font(100, bold=True), fill=self.color("text_primary"),
        )

        # 状态标签：48px，颜色由 status_kind 决定
        self.items["status"] = c.create_text(
            cx, self.S(320), text=d["status_label"], anchor="center",
            font=self._font(48, bold=True),
            fill=self.color(d.get("status_kind", "normal")),
        )

        # 倒计时：180px，全屏最醒目的元素
        # 颜色由 countdown_kind 决定：主要文字色 / 橙 / 红闪 / 蓝
        self.items["countdown"] = c.create_text(
            cx, self.S(480), text=d["countdown_text"], anchor="center",
            font=self._num_font(180, bold=True),
            fill=self.color(d.get("countdown_kind", "normal")),
        )

        # 进度条：宽 60% 屏宽，高 30px，圆角
        bar_x0 = cx - self.S(DESIGN_W * 0.30)
        bar_x1 = cx + self.S(DESIGN_W * 0.30)
        bar_y0, bar_y1 = self.S(640), self.S(670)
        bar_r = self.S(15)
        rounded_rect(c, bar_x0, bar_y0, bar_x1, bar_y1, bar_r, self.color("progress_bg"))

        fill_w = (bar_x1 - bar_x0) * max(0.0, min(1.0, d.get("progress", 0.0)))
        fill_color = self.color(d.get("progress_kind", "progress_fill"))
        if fill_w >= 2 * bar_r:
            bar_ids = rounded_rect(c, bar_x0, bar_y0, bar_x0 + fill_w, bar_y1, bar_r, fill_color)
        else:
            bar_ids = [c.create_rectangle(bar_x0, bar_y0, bar_x0 + fill_w, bar_y1,
                                          fill=fill_color, outline="")]
        self.items["bar_fill"] = bar_ids

        # 进度文字：32px
        self.items["progress_text"] = c.create_text(
            cx, self.S(706), text=d.get("progress_text", ""), anchor="center",
            font=self._font(32), fill=self.color("text_secondary"),
        )

    # ------------------------------------------------------------ 底部日程条
    def _draw_schedule(self, d):
        c = self.canvas

        # 与主区域之间的分隔线
        c.create_line(0, self.S(BOTTOM_TOP), self.S(DESIGN_W), self.S(BOTTOM_TOP),
                      fill=self.color("divider"), width=max(1, self.S(2)))

        # 标题「今日安排」：36px
        self.items["schedule_title"] = c.create_text(
            self.S(80), self.S(796), text=d.get("schedule_title", "今日安排"), anchor="w",
            font=self._font(36, bold=True), fill=self.color("text_secondary"),
        )

        rows = d.get("schedule") or []
        if not rows:
            self.items["schedule_empty"] = c.create_text(
                self.S(DESIGN_W / 2), self.S(940), text="今日没有考试安排",
                font=self._font(40), fill=self.color("text_secondary"),
            )
            return

        # 行高自适应：最多 62px，行数多时自动压缩，整体在区域内垂直居中
        top, bottom = self.S(830), self.S(1070)
        step = min(self.S(62), (bottom - top) / len(rows))
        start_y = (top + bottom) / 2 - step * len(rows) / 2 + step / 2
        for i, row in enumerate(rows):
            self._draw_schedule_row(row, start_y + i * step, step)

    def _draw_schedule_row(self, row, y, step):
        """画一行日程：状态图标 + 科目 + 时间段 + 倒计时（40px）。"""
        c = self.canvas
        state = row.get("state", "todo")
        is_now = (state == "now")

        # 三种状态：已结束灰 / 进行中高亮 / 未开始正常色
        if state == "done":
            icon_color = main_color = time_color = self.color("done")
        elif is_now:
            icon_color = main_color = time_color = self.color("active_text")
            # 进行中的行加一条高亮底色，远看更醒目
            rounded_rect(c, self.S(120), y - step / 2 + self.S(6),
                         self.S(1800), y + step / 2 - self.S(6),
                         self.S(16), self.color("active_bg"))
        else:
            # 未开始：整行文字用主要文字色，只把状态图标压暗一档，避免图标抢戏
            icon_color = self.color("text_secondary")
            main_color = time_color = self.color("text_primary")

        c.create_text(self.S(180), y, text=row["icon"], anchor="center",
                      font=self._font(40), fill=icon_color)
        c.create_text(self.S(240), y, text=row["subject"], anchor="w",
                      font=self._font(40, bold=is_now), fill=main_color)
        c.create_text(self.S(760), y, text=row["time_range"], anchor="w",
                      font=self._font(40), fill=time_color)
        c.create_text(self.S(1740), y, text=row["countdown"], anchor="e",
                      font=self._font(40, bold=is_now), fill=main_color)

# -*- coding: utf-8 -*-
"""
考试时钟 · 图形化考试时间编辑器

使用场景：教室触摸一体机没有物理键盘，虚拟键盘在全屏下也唤不出来。
所以这里所有输入都尽量靠「点击」完成：
    - 时间用下拉列表选（06:00~23:00，每 15 分钟一档，只能选不能打字）
    - 科目用常用科目按钮选
    - 日期用左右箭头 + 日历面板跳转
只有「自定义科目」这一条兜底路径需要打字。

定位：考试当天临时改时间用的轻量工具，不是全年考试排期系统。
排整学期的考试直接在 exams.json 里写更快。

对外只暴露一个函数：
    open_editor(parent, exams_file, on_saved)

注意：编辑器是**非模态**窗口（不调用 grab_set），
所以编辑期间主界面的时钟、倒计时、状态全都在正常走。
"""

import calendar
import datetime
import json
import tkinter as tk
from tkinter import messagebox, simpledialog, ttk

import exam_data
from theme import get_theme

# ---------------------------------------------------------------------------
# 常量
# ---------------------------------------------------------------------------

FONT_FAMILY = "Microsoft YaHei"

EDITOR_W, EDITOR_H = 1200, 800      # 编辑器窗口尺寸
ROW_H = 88                          # 列表行高（触摸要求 >= 80px）
PAGE_ROWS = 5                       # 一页显示几行，超出的用翻页按钮

# 列布局：(x, 宽度)。表头和每一行共用同一套坐标，保证纵向对齐
COL_SUBJECT = (10, 280)
COL_START = (300, 200)
COL_END = (510, 200)
COL_DELETE = (720, 140)
CANVAS_W = 1000                     # 列表区宽度，右侧给翻页按钮留位置

# 常用科目（点击直接填入）
SUBJECTS = ["语文", "数学", "英语", "物理", "化学", "生物",
            "历史", "地理", "政治", "体育", "音乐", "美术"]

# 时间下拉选项：06:00 ~ 23:00，每 15 分钟一个值（到 23:00 为止，不含 23:15）
TIME_OPTIONS = [f"{mins // 60:02d}:{mins % 60:02d}"
                for mins in range(6 * 60, 23 * 60 + 1, 15)]

WEEKDAY_CN = "一二三四五六日"


def px_font(size, bold=False):
    """像素字号（负数），跟主界面保持一致，避免系统缩放影响布局。"""
    return (FONT_FAMILY, -size, "bold" if bold else "normal")


def open_editor(parent, exams_file, on_saved=None):
    """
    打开编辑器（对外唯一入口）。

    parent     : 主窗口（Tk 根窗口）
    exams_file : exams.json 的完整路径
    on_saved   : 保存成功后的回调，main.py 用它立刻刷新主界面

    已经开着的话不重复开，只把已有窗口提到最前。
    """
    existing = getattr(parent, "_exam_editor", None)
    if existing is not None:
        try:
            if existing.winfo_exists():
                existing.lift()
                existing.focus_force()
                return existing
        except Exception:
            pass            # 窗口已被销毁，按「没开着」处理

    editor = ExamEditor(parent, exams_file, on_saved)
    parent._exam_editor = editor
    return editor


class ExamEditor:
    def __init__(self, parent, exams_file, on_saved=None):
        self.parent = parent
        self.exams_file = exams_file
        self.on_saved = on_saved

        # 读原文件：exam_name / theme / ringtone 这些字段保存时要原样保留
        self.config, self.load_error = exam_data.read_config(exams_file)
        if self.config is None:
            self.config = {}
        self.theme = get_theme(self.config.get("theme"))

        # 内存模型，按日期分组：
        # {"2026-06-07": [{"subject": "数学", "start": "09:00", "end": "11:00"}, ...]}
        # 切日期时各天的改动都留着，保存时再合并
        self.days = {}
        self.skipped = 0            # 原文件里格式不对、解析不了的条数
        self._load_model()

        self.page = 0               # 当前页码（0 开始）
        self.current_date = self._pick_default_date()
        self._panel = None          # 当前打开的科目面板 / 日历面板（同一时间只留一个）

        self._build_window()
        self._build_ui()
        self._show_date(self.current_date)

    # ------------------------------------------------------------------ 数据
    def _load_model(self):
        """把原文件里的考试读进内存模型（按日期分组、按时间排序）。"""
        raw = self.config.get("exams")
        raw_count = len(raw) if isinstance(raw, list) else 0

        exams = exam_data.parse_exams(self.config)
        # parse_exams 会跳过格式不对的条目，这里记下数量，好在界面上提醒用户
        self.skipped = max(0, raw_count - len(exams))

        for exam in exams:
            key = f"{exam.start:%Y-%m-%d}"
            self.days.setdefault(key, []).append({
                "subject": exam.subject,
                "start": f"{exam.start:%H:%M}",
                "end": f"{exam.end:%H:%M}",
            })
        for rows in self.days.values():
            rows.sort(key=lambda row: row["start"])

    def _pick_default_date(self):
        """默认显示今天；今天没考试就跳到最近一个有考试的日期。"""
        today = datetime.date.today()
        if f"{today:%Y-%m-%d}" in self.days:
            return today
        dates = sorted(datetime.date.fromisoformat(key) for key in self.days)
        if not dates:
            return today
        past = [d for d in dates if d <= today]
        return past[-1] if past else dates[0]

    def _rows(self):
        """当前日期下的所有行（没有就新建一个空列表）。"""
        return self.days.setdefault(f"{self.current_date:%Y-%m-%d}", [])

    # ------------------------------------------------------------------ 窗口
    def _build_window(self):
        t = self.theme
        self.win = tk.Toplevel(self.parent)
        self.win.title("编辑考试安排")
        self.win.configure(bg=t["bg"])

        # 居中显示在主窗口上
        self.parent.update_idletasks()
        px, py = self.parent.winfo_rootx(), self.parent.winfo_rooty()
        pw, ph = self.parent.winfo_width(), self.parent.winfo_height()
        x = px + max(0, (pw - EDITOR_W) // 2)
        y = py + max(0, (ph - EDITOR_H) // 2)
        self.win.geometry(f"{EDITOR_W}x{EDITOR_H}+{x}+{y}")
        self.win.resizable(False, False)

        # transient：让编辑器浮在全屏主界面之上。
        # 关键：这里**不要**用 grab_set()。模态抓取会把键盘鼠标全吞掉，
        # 主界面（比如左下角长按退出）会失去响应；非模态则两边都能正常操作，
        # 主界面的时钟和倒计时也照常在走。
        self.win.transient(self.parent)
        self.win.protocol("WM_DELETE_WINDOW", self._close)
        self.win.bind("<Escape>", lambda _e: self._close())

    # ----------------------------------------------------- 固定像素尺寸按钮
    def _touch_button(self, parent, text, command, width, height,
                      bg, fg, size=20, bold=False):
        """
        创建一个「固定像素尺寸」的按钮。
        tk.Button 的 width/height 是按字符数算的，做不出精确到像素的触摸目标，
        所以外面套一个固定尺寸的 Frame 并关掉 pack 传播。
        返回按钮对象，按钮上挂 .holder（那个 Frame），布局时摆 holder 即可。
        """
        holder = tk.Frame(parent, width=width, height=height, bg=bg)
        holder.pack_propagate(False)
        btn = tk.Button(
            holder, text=text, command=command,
            bg=bg, fg=fg, activebackground=fg, activeforeground=bg,
            relief="flat", bd=0, highlightthickness=0, cursor="hand2",
            font=px_font(size, bold),
        )
        btn.pack(fill="both", expand=True)
        btn.holder = holder
        return btn

    # ------------------------------------------------------------------ 界面
    def _build_ui(self):
        self._setup_ttk_style()
        self._build_title_bar()
        self._build_date_bar()
        self._build_table_header()
        self._build_rows_area()
        self._build_bottom_bar()

    def _setup_ttk_style(self):
        """
        让 ttk.Combobox 也跟着主题配色。
        必须切到 clam 主题：Windows 默认的 vista 主题下，
        combobox 的 fieldbackground / arrowcolor 这些样式改了不生效。
        主界面用的全是 tk 原生控件，不受影响。
        """
        t = self.theme
        style = ttk.Style(self.win)
        try:
            style.theme_use("clam")
        except Exception:
            pass
        style.configure(
            "Editor.TCombobox",
            fieldbackground=t["bg"], background=t["progress_bg"],
            foreground=t["text_primary"], arrowcolor=t["text_primary"],
            selectbackground=t["bg"], selectforeground=t["text_primary"],
            bordercolor=t["progress_bg"], padding=(10, 12),
            font=px_font(20),
        )
        style.map("Editor.TCombobox",
                  fieldbackground=[("readonly", t["bg"])],
                  foreground=[("readonly", t["text_primary"])])
        # 下拉列表里的字号也要大，触摸时才好点
        self.win.option_add("*TCombobox*Listbox.font", px_font(20))
        self.win.option_add("*TCombobox*Listbox.background", t["bg"])
        self.win.option_add("*TCombobox*Listbox.foreground", t["text_primary"])
        self.win.option_add("*TCombobox*Listbox.selectBackground", t["status_gap"])

    def _build_title_bar(self):
        t = self.theme
        bar = tk.Frame(self.win, bg=t["bg"], height=96)
        bar.pack(fill="x", side="top")
        bar.pack_propagate(False)

        tk.Label(bar, text="编辑考试安排", bg=t["bg"], fg=t["text_primary"],
                 font=px_font(30, bold=True)).pack(side="left", padx=24)

        # 右上角大「关闭」按钮
        self.btn_close = self._touch_button(bar, "关闭", self._close, 130, 80,
                                            t["progress_bg"], t["text_primary"], size=22)
        self.btn_close.holder.pack(side="right", padx=24, pady=8)

    def _build_date_bar(self):
        t = self.theme
        bar = tk.Frame(self.win, bg=t["bg"], height=92)
        bar.pack(fill="x", side="top")
        bar.pack_propagate(False)

        self.btn_prev_day = self._touch_button(bar, "◀", lambda: self._shift_date(-1),
                                               80, 80, t["progress_bg"],
                                               t["text_primary"], size=26)
        self.btn_prev_day.holder.pack(side="left", padx=(24, 0), pady=6)

        # 中间的日期文字本身就是按钮，点开日历面板
        self.btn_date = self._touch_button(bar, "", self._open_calendar, 440, 80,
                                           t["bg"], t["text_primary"], size=26, bold=True)
        self.btn_date.holder.pack(side="left", padx=12, pady=6)

        self.btn_next_day = self._touch_button(bar, "▶", lambda: self._shift_date(1),
                                               80, 80, t["progress_bg"],
                                               t["text_primary"], size=26)
        self.btn_next_day.holder.pack(side="left", pady=6)

    def _build_table_header(self):
        t = self.theme
        bar = tk.Frame(self.win, bg=t["bg"], height=44)
        bar.pack(fill="x", side="top")
        bar.pack_propagate(False)
        for (x, w), text in zip((COL_SUBJECT, COL_START, COL_END, COL_DELETE),
                                ("科目", "开始时间", "结束时间", "操作")):
            tk.Label(bar, text=text, bg=t["bg"], fg=t["text_secondary"],
                     font=px_font(20), anchor="w").place(x=x + 10, y=6, width=w, height=30)

    def _build_rows_area(self):
        t = self.theme
        area = tk.Frame(self.win, bg=t["bg"], height=ROW_H * PAGE_ROWS)
        area.pack(fill="x", side="top")
        area.pack_propagate(False)

        # 左：行列表
        self.canvas = tk.Canvas(area, bg=t["bg"], width=CANVAS_W,
                                height=ROW_H * PAGE_ROWS, highlightthickness=0, bd=0)
        self.canvas.pack(side="left", fill="y")
        self.rows_frame = tk.Frame(self.canvas, bg=t["bg"])
        self.canvas.create_window((0, 0), window=self.rows_frame, anchor="nw")

        # 右：翻页按钮。触摸屏没有滚轮，用大按钮翻页代替滚动
        side = tk.Frame(area, bg=t["bg"])
        side.pack(side="left", fill="y", padx=(16, 0))
        self.btn_page_up = self._touch_button(side, "▲\n上一页", lambda: self._turn_page(-1),
                                              110, 100, t["progress_bg"],
                                              t["text_primary"], size=18)
        self.btn_page_up.holder.pack(pady=(60, 10))
        self.lbl_page = tk.Label(side, text="1/1", bg=t["bg"], fg=t["text_secondary"],
                                 font=px_font(20))
        self.lbl_page.pack(pady=6)
        self.btn_page_down = self._touch_button(side, "▼\n下一页", lambda: self._turn_page(1),
                                                110, 100, t["progress_bg"],
                                                t["text_primary"], size=18)
        self.btn_page_down.holder.pack(pady=10)

    def _build_bottom_bar(self):
        t = self.theme
        bar = tk.Frame(self.win, bg=t["bg"], height=112)
        bar.pack(fill="x", side="bottom")
        bar.pack_propagate(False)

        self.btn_add = self._touch_button(bar, "+ 添加一场考试", self._add_row,
                                          300, 80, t["status_gap"], t["bg"],
                                          size=22, bold=True)
        self.btn_add.holder.pack(side="left", padx=24, pady=16)

        self.btn_save = self._touch_button(bar, "保存", self._save, 180, 80,
                                           t["status_normal"], t["bg"],
                                           size=24, bold=True)
        self.btn_save.holder.pack(side="right", padx=(12, 24), pady=16)

        self.btn_cancel = self._touch_button(bar, "取消", self._close, 180, 80,
                                             t["progress_bg"], t["text_primary"], size=24)
        self.btn_cancel.holder.pack(side="right", padx=12, pady=16)

        # 状态提示：原文件读不出来 / 原文件里有坏数据时在这里提醒
        self.lbl_hint = tk.Label(bar, text="", bg=t["bg"], fg=t["status_warning"],
                                 font=px_font(17), anchor="w", justify="left")
        self.lbl_hint.pack(side="left", padx=12)

        if self.load_error:
            # 原文件都读不出来（比如被别的程序占用），这时保存会把
            # exam_name / theme / ringtone 全部冲掉，所以直接禁用保存，只让看
            self.btn_save.configure(state="disabled",
                                    bg=t["progress_bg"], fg=t["text_secondary"],
                                    disabledforeground=t["text_secondary"])
            self.lbl_hint.configure(
                text=f"无法读取 exams.json（{self.load_error}）\n"
                     f"为避免覆盖原文件，保存已禁用",
                fg=t["status_urgent"])
        elif self.skipped:
            self.lbl_hint.configure(
                text=f"注意：原文件有 {self.skipped} 条数据格式不正确，\n保存后这些条目会丢失")

    # ------------------------------------------------------------------ 列表
    def _show_date(self, date):
        """切换当前编辑的日期并重画列表。"""
        self.current_date = date
        self.page = 0
        self.btn_date.configure(text=f"{date:%Y-%m-%d} 星期{WEEKDAY_CN[date.weekday()]}")
        self._refresh_rows()

    def _shift_date(self, delta):
        self._show_date(self.current_date + datetime.timedelta(days=delta))

    def _refresh_rows(self):
        """重建当前页的行。"""
        t = self.theme
        for child in self.rows_frame.winfo_children():
            child.destroy()

        rows = self._rows()
        pages = max(1, (len(rows) + PAGE_ROWS - 1) // PAGE_ROWS)
        self.page = min(max(0, self.page), pages - 1)
        self.lbl_page.configure(text=f"{self.page + 1}/{pages}")

        visible = rows[self.page * PAGE_ROWS:(self.page + 1) * PAGE_ROWS]
        if not visible:
            tk.Label(self.rows_frame,
                     text="这一天还没有考试安排，点左下角「+ 添加一场考试」",
                     bg=t["bg"], fg=t["text_secondary"], font=px_font(20),
                     height=2).pack(anchor="w", padx=16, pady=30)
        for index, row in enumerate(visible):
            self._build_row(self.rows_frame, row, index)

    def _build_row(self, parent, row, index):
        """画一整行：科目按钮 + 两个时间下拉 + 删除按钮。"""
        t = self.theme
        # 隔行浅底色，一眼能分清哪一行对应哪一场考试
        row_bg = t["progress_bg"] if index % 2 else t["bg"]
        cell_bg = t["bg"] if index % 2 else t["progress_bg"]     # 按钮用反色，跟行底色区分

        line = tk.Frame(parent, bg=row_bg, height=ROW_H, width=CANVAS_W)
        line.pack(fill="x", side="top")
        line.pack_propagate(False)
        row["_line"] = line

        # ---- 科目：按钮，点开常用科目面板 ----
        btn_subject = self._touch_button(line, row["subject"] or "未命名",
                                         lambda r=row: self._pick_subject(r),
                                         COL_SUBJECT[1], 68, cell_bg,
                                         t["text_primary"], size=22, bold=True)
        btn_subject.holder.place(x=COL_SUBJECT[0], y=(ROW_H - 68) // 2)
        row["_btn_subject"] = btn_subject

        # ---- 开始 / 结束时间：下拉列表，只能选不能打字 ----
        row["_cb_start"] = self._make_time_box(line, row, "start", COL_START)
        row["_cb_end"] = self._make_time_box(line, row, "end", COL_END)

        # ---- 操作：删除 ----
        btn_del = self._touch_button(line, "删除", lambda r=row: self._delete_row(r),
                                     COL_DELETE[1], 68, t["status_urgent"], t["bg"], size=22)
        btn_del.holder.place(x=COL_DELETE[0], y=(ROW_H - 68) // 2)
        row["_btn_delete"] = btn_del

    def _make_time_box(self, parent, row, key, column):
        """一个时间下拉框。值只能从 TIME_OPTIONS 里选，不能手打。"""
        values = list(TIME_OPTIONS)
        if row[key] not in values:
            values.append(row[key])          # 原数据里有非 15 分钟整数倍的时刻，保留它
            values.sort()
        box = ttk.Combobox(parent, values=values, state="readonly",
                           style="Editor.TCombobox", font=px_font(20))
        box.set(row[key])
        box.place(x=column[0], y=(ROW_H - 62) // 2, width=column[1], height=62)
        # 选完立刻写回内存模型，保存时读的就是模型里的值
        box.bind("<<ComboboxSelected>>",
                 lambda _e, r=row, k=key, b=box: r.__setitem__(k, b.get()))
        return box

    def _add_row(self):
        """新增一场考试，默认 08:00 - 09:00。"""
        rows = self._rows()
        new_row = {"subject": "语文", "start": "08:00", "end": "09:00"}
        rows.append(new_row)
        rows.sort(key=lambda r: r["start"])
        # 翻到新行所在的页，别让用户找不到刚加的那场
        self.page = rows.index(new_row) // PAGE_ROWS
        self._refresh_rows()

    def _delete_row(self, row):
        rows = self._rows()
        if row in rows:
            rows.remove(row)
        self._refresh_rows()

    def _turn_page(self, delta):
        self.page += delta
        self._refresh_rows()

    # ------------------------------------------------------------ 科目面板
    def _pick_subject(self, row):
        """弹出常用科目面板，点一下直接填入并关闭。"""
        t = self.theme
        if self._reuse_panel():
            return self._panel
        panel = tk.Toplevel(self.win)
        panel.title("选择科目")
        panel.configure(bg=t["bg"])
        panel.transient(self.win)
        panel.resizable(False, False)

        tk.Label(panel, text="选择科目", bg=t["bg"], fg=t["text_primary"],
                 font=px_font(24, bold=True)).pack(pady=(16, 8))

        grid = tk.Frame(panel, bg=t["bg"])
        grid.pack(padx=20, pady=8)
        for index, name in enumerate(SUBJECTS):
            btn = self._touch_button(
                grid, name,
                lambda n=name: (self._set_subject(row, n), panel.destroy()),
                140, 76, t["progress_bg"], t["text_primary"], size=22)
            btn.holder.grid(row=index // 4, column=index % 4, padx=8, pady=8)

        # 兜底：面板里没有的科目，才需要弹输入框打字
        btn_custom = self._touch_button(panel, "自定义…",
                                        lambda: self._pick_custom(row, panel),
                                        300, 70, t["status_gap"], t["bg"], size=20)
        btn_custom.holder.pack(pady=(8, 18))

        self._center_on(panel, 680, 400)
        panel.grab_set()            # 这个小面板可以模态，主界面的 after() 不受影响
        panel.focus_force()
        self._panel = panel
        return panel

    def _pick_custom(self, row, panel):
        """自定义科目：兜底方案，触摸屏上需要借虚拟键盘。"""
        name = simpledialog.askstring("自定义科目", "请输入科目名称：", parent=panel)
        if name and name.strip():
            self._set_subject(row, name.strip())
            panel.destroy()

    def _set_subject(self, row, name):
        row["subject"] = name
        row["_btn_subject"].configure(text=name)

    # ------------------------------------------------------------ 日历面板
    def _open_calendar(self):
        """点日期文字弹出的小日历，可以直接跳到某一天。"""
        t = self.theme
        if self._reuse_panel():
            return self._panel
        panel = tk.Toplevel(self.win)
        panel.title("选择日期")
        panel.configure(bg=t["bg"])
        panel.transient(self.win)
        panel.resizable(False, False)

        state = {"year": self.current_date.year, "month": self.current_date.month}
        head = tk.Frame(panel, bg=t["bg"])
        head.pack(fill="x", padx=20, pady=(14, 6))

        lbl_month = tk.Label(head, text="", bg=t["bg"], fg=t["text_primary"],
                             font=px_font(24, bold=True))
        btn_prev = self._touch_button(head, "◀", lambda: shift_month(-1), 70, 70,
                                      t["progress_bg"], t["text_primary"], size=22)
        btn_next = self._touch_button(head, "▶", lambda: shift_month(1), 70, 70,
                                      t["progress_bg"], t["text_primary"], size=22)
        # 摆放顺序：◀ 在左、▶ 在右、月份文字在中间撑开
        btn_prev.holder.pack(side="left")
        btn_next.holder.pack(side="right")
        lbl_month.pack(side="left", expand=True)

        grid = tk.Frame(panel, bg=t["bg"])
        grid.pack(padx=20, pady=(0, 16))

        def shift_month(delta):
            month = state["month"] + delta
            year = state["year"] + (month - 1) // 12
            state.update(year=year, month=(month - 1) % 12 + 1)
            render()

        def render():
            for child in grid.winfo_children():
                child.destroy()
            lbl_month.configure(text=f"{state['year']}年{state['month']}月")
            for col, name in enumerate(WEEKDAY_CN):
                tk.Label(grid, text=name, bg=t["bg"], fg=t["text_secondary"],
                         font=px_font(18)).grid(row=0, column=col, padx=2, pady=2)
            # calendar.monthcalendar 是「周一开头」，正好和上面的表头对应
            for r, week in enumerate(calendar.monthcalendar(state["year"], state["month"]),
                                     start=1):
                for c, day in enumerate(week):
                    if not day:
                        continue
                    date = datetime.date(state["year"], state["month"], day)
                    is_current = (date == self.current_date)
                    btn = self._touch_button(
                        grid, str(day),
                        lambda d=date: (panel.destroy(), self._show_date(d)),
                        74, 62,
                        t["status_gap"] if is_current else t["progress_bg"],
                        t["bg"] if is_current else t["text_primary"],
                        size=20)
                    btn.holder.grid(row=r, column=c, padx=2, pady=2)

        render()
        self._center_on(panel, 640, 560)
        panel.grab_set()
        panel.focus_force()
        self._panel = panel
        return panel

    def _reuse_panel(self):
        """已经开着面板了就直接把它提到前面，别叠出好几个。"""
        if self._panel is not None:
            try:
                if self._panel.winfo_exists():
                    self._panel.lift()
                    return True
            except Exception:
                pass
            self._panel = None
        return False

    # ------------------------------------------------------------------ 保存
    def _collect(self):
        """把所有日期的行合并成待写入的列表，顺便做校验。"""
        entries, problems = [], []
        for date_key in sorted(self.days):
            for row in self.days[date_key]:
                subject = (row.get("subject") or "").strip()
                start_text, end_text = row.get("start"), row.get("end")
                if not subject:
                    problems.append(f"{date_key}：有一场考试没有科目名")
                    continue
                if not start_text or not end_text or end_text <= start_text:
                    problems.append(f"{date_key} {subject}：结束时间必须晚于开始时间")
                    continue
                entries.append({
                    "subject": subject,
                    "start": f"{date_key} {start_text}",
                    "end": f"{date_key} {end_text}",
                })
        entries.sort(key=lambda item: item["start"])     # 按开始时间升序
        return entries, problems

    def _save(self):
        if self.load_error:
            return              # 原文件读不出来时，保存按钮本来就是禁用的

        entries, problems = self._collect()
        if problems:
            messagebox.showerror("无法保存",
                                 "请先修正下面这几处：\n\n" + "\n".join(problems[:6]),
                                 parent=self.win)
            return

        # 保留 exam_name / theme / ringtone 等原有字段，只替换 exams
        out = dict(self.config)
        out["exams"] = entries

        try:
            with open(self.exams_file, "w", encoding="utf-8") as f:
                json.dump(out, f, ensure_ascii=False, indent=2)
        except Exception as exc:            # 文件被占用、没权限、路径不对……
            messagebox.showerror("保存失败",
                                 f"写入 exams.json 失败，改动没有保存：\n\n{exc}",
                                 parent=self.win)
            return                        # 不关窗口，让用户能重试

        # 保存成功：先回调（主界面立刻刷新），再关掉编辑器
        if callable(self.on_saved):
            try:
                self.on_saved()
            except Exception as exc:
                print(f"[考试时钟] 保存后的刷新回调出错：{exc}")
        self._close()

    # ------------------------------------------------------------------ 其他
    def _center_on(self, window, width, height):
        """把小面板居中显示在编辑器窗口上。"""
        self.win.update_idletasks()
        x = self.win.winfo_rootx() + max(0, (self.win.winfo_width() - width) // 2)
        y = self.win.winfo_rooty() + max(0, (self.win.winfo_height() - height) // 2)
        window.geometry(f"{width}x{height}+{x}+{y}")

    def _close(self):
        try:
            self.win.destroy()
        finally:
            if getattr(self.parent, "_exam_editor", None) is self:
                self.parent._exam_editor = None

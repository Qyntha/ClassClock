# -*- coding: utf-8 -*-
"""
考试时钟 · 程序入口

职责（保持很薄，只做「读数据 -> 选主题 -> 交给界面」）：
    exam_data.py  读 exams.json，解析考试列表
    scheduler.py  判断当前状态，产出界面显示数据
    theme.py      配色字典
    ui.py         画 1920×1080 全屏画面

运行：python main.py             # 无边框全屏（教室大屏）
      python main.py --preview   # 1280×720 窗口预览（开发机调试）
退出：Esc（连按 3 次）或左下角长按 3 秒；F11 切换全屏
"""

import datetime
import os
import sys
import tkinter as tk

import exam_data
import exam_editor
import ringtone
import scheduler
from theme import get_theme, resolve_theme_name
from ui import ExamClockUI

# ---------------------------------------------------------------------------
# 路径与运行模式
# ---------------------------------------------------------------------------

# 始终按「本文件所在目录」去找 exams.json，
# 这样双击运行 / 从别的目录用命令行启动都能正确找到文件
HERE = os.path.dirname(os.path.abspath(__file__))
EXAMS_FILE = os.path.join(HERE, "exams.json")

# 预览模式：主窗口用普通窗口 + 2/3 缩放，方便开发机调试
PREVIEW_MODE = ("--preview" in sys.argv) or (os.environ.get("EXAM_CLOCK_PREVIEW") == "1")


# ---------------------------------------------------------------------------
# 窗口与刷新循环
# ---------------------------------------------------------------------------

def enable_dpi_awareness():
    """Windows 高 DPI 屏下让文字清晰（必须在创建窗口前调用，失败也不影响运行）。"""
    try:
        from ctypes import windll
        windll.shcore.SetProcessDpiAwareness(1)
    except Exception:
        pass


def start_clock(root, ui, clock_state, exam_name, player_box=None):
    """
    秒级刷新循环。

    每一秒做一件事：取当前时间 -> 让 scheduler 重新判断状态、算好倒计时 /
    进度 / 日程 -> 整屏重绘。所以「考试开始」「考试结束」「进入下一场」
    都是到点自动切换的，不需要额外的定时任务。

    同时比较相邻两次的状态，在「考试开始 / 考试结束 / 剩余 5 分钟」这三个
    跳变点上响一次铃声。

    clock_state 是一个可变字典 {"exams": [...], "error_text": ...}：
    主循环每次都从它里面取当前考试列表，所以编辑器保存之后只要改这个字典，
    主界面下一秒就是新的安排，不用重启程序。

    player_box 同样是可变字典 {"player": RingtonePlayer 或 None}：
    铃声后端初始化要 2~3 秒（pygame 打开音频设备），所以 main.py 是先让窗口
    亮起来、再把播放器填进去；这里每秒现取一次，不用重启刷新循环。

    返回 refresh()：调用它立刻重算并重绘一次（编辑器保存回调用它马上刷新）。

    用 root.after(ms, callback) 把下一次刷新交回 Tk 的事件循环，而不是 time.sleep：
    sleep 会把主线程堵死，界面不重绘也不响应，窗口还会被系统判定为「未响应」。
    """
    # 上一次的状态快照：(状态, 当前考试, 剩余秒数)。None 表示程序刚启动
    prev_snapshot = None
    after_id = None                 # 下一次刷新的 after id，退出时要撤掉

    def refresh():
        """重算一次并重绘，必要时响铃。只做一次，不负责排下一次。"""
        nonlocal prev_snapshot
        now = datetime.datetime.now()
        exams = clock_state["exams"]

        # 1) 判断状态 -> 组装显示数据 -> 重绘
        data = scheduler.build_display(exams, now, exam_name)
        data["error_text"] = clock_state["error_text"]   # 读取失败时顶部会显示红色提示
        ui.render(data)

        # 2) 和上一次比一比，看看状态有没有跳变
        curr_snapshot = scheduler.get_state_snapshot(exams, now)
        prev_state, prev_exam, prev_remain = prev_snapshot or (None, None, None)
        curr_state, curr_exam, curr_remain = curr_snapshot
        events = scheduler.detect_events(prev_state, prev_exam, prev_remain,
                                         curr_state, curr_exam, curr_remain)
        player = (player_box or {}).get("player")       # 可能还没初始化好
        for kind in events:
            # play() 在后台线程里放音，这里不会阻塞；放不出来只会打警告
            if player is not None and player.play(kind):
                print(f"[考试时钟] {now:%H:%M:%S} 响铃：{kind}")
        prev_snapshot = curr_snapshot

    def tick():
        nonlocal after_id
        refresh()
        # 把下次刷新对齐到「下一个整秒」：
        # 固定写 1000ms 会随重绘耗时慢慢累积偏差，跑几小时后时钟会明显落后。
        delay = 1000 - datetime.datetime.now().microsecond // 1000
        after_id = root.after(max(50, delay), tick)

    def cancel_on_destroy(event):
        """窗口被销毁时撤掉还没触发的定时器，否则退出时 Tcl 会报
        'invalid command name ...tick'（无害，但会污染控制台输出）。"""
        nonlocal after_id
        if event.widget is root and after_id is not None:
            try:
                root.after_cancel(after_id)
            except Exception:
                pass
            after_id = None

    root.bind("<Destroy>", cancel_on_destroy)
    refresh()   # 立即先画一次，避免窗口出现后空白 1 秒
    tick()      # 从下一秒开始进入定时循环
    return refresh


# ---------------------------------------------------------------------------
# 启动
# ---------------------------------------------------------------------------

def main():
    enable_dpi_awareness()

    # --- 1. 读 exams.json ---------------------------------------------------
    # 只读一次文件：配置（考试名称、主题）和考试列表都从这份数据里取
    config, err = exam_data.read_config(EXAMS_FILE)
    if err:
        # 详细原因只打到控制台，屏幕上只显示一句简短提示，避免长文本占屏
        print(f"[考试时钟] 读取 exams.json 失败：{err}", file=sys.stderr)
        config = {}
        exams = []
        error_text = exam_data.LOAD_ERROR_TEXT       # "无法读取 exams.json"
    else:
        # 单条数据有问题只会跳过那一条，其余照常显示（警告打在控制台）
        exams = exam_data.parse_exams(config)
        error_text = None
        print(f"[考试时钟] 读到 {len(exams)} 场考试")

    # --- 2. 取主题（缺失/非法 -> resolve_theme_name 回落到 light）------------
    theme_name = config.get("theme")
    theme_key = resolve_theme_name(theme_name)
    theme = get_theme(theme_key)
    print(f"[考试时钟] 主题字段 {theme_name!r} -> 使用 {theme_key} 主题")

    # --- 3. 建窗口，进入秒级刷新 ---------------------------------------------
    exam_name = config.get("exam_name") or "考试时钟"

    # 当前状态放在可变容器里：主循环每秒读它，编辑器保存后回调里更新它
    clock_state = {"exams": exams, "error_text": error_text}
    # 铃声播放器先占位，等窗口显示出来再真正初始化（见下面的 init_ringtone）
    player_box = {"player": None}

    root = tk.Tk()
    ui = ExamClockUI(root, theme, preview=PREVIEW_MODE)
    refresh = start_clock(root, ui, clock_state, exam_name, player_box)

    # --- 5. 右下角编辑按钮：点一下打开编辑器 ---------------------------------
    def on_saved():
        """编辑器保存成功后的回调：重新读文件、更新考试列表、立刻刷新主界面。"""
        new_config, new_err = exam_data.read_config(EXAMS_FILE)
        if new_err:
            print(f"[考试时钟] 保存后重新读取 exams.json 失败：{new_err}", file=sys.stderr)
            return
        clock_state["exams"] = exam_data.parse_exams(new_config)
        clock_state["error_text"] = None
        print(f"[考试时钟] 安排已更新，现在共 {len(clock_state['exams'])} 场考试")
        refresh()           # 不等下一秒，立刻重画

    ui.on_edit = lambda: exam_editor.open_editor(root, EXAMS_FILE, on_saved)

    # --- 5. 铃声初始化（放到窗口显示之后）------------------------------------
    def init_ringtone():
        """
        为什么不把它放在建窗口之前：实测 pygame.mixer.init() 要 1.7~2.7 秒
        （打开音频设备），放在前面会让大屏在启动后黑屏两三秒。
        这里延后 60ms 执行，先让 Tk 把窗口画出来，老师看到画面几乎没有延迟。
        铃声配置缺失、文件不存在都只警告，不影响程序运行。
        """
        player_box["player"] = ringtone.RingtonePlayer(config.get("ringtone"))
        print(f"[考试时钟] 铃声：{player_box['player'].describe()}")

    root.after(60, init_ringtone)

    root.mainloop()


if __name__ == "__main__":
    main()

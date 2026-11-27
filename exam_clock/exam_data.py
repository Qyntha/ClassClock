# -*- coding: utf-8 -*-
"""
考试时钟 · 考试数据读取

职责：把 exams.json 里的 exams 数组解析成 Exam 对象列表。
设计原则：数据有问题时只影响有问题的那一条，绝不让程序崩溃。
"""

import json
import sys
from dataclasses import dataclass
from datetime import datetime

# JSON 里的时间必须严格写成 "2026-06-07 09:00"
TIME_FORMAT = "%Y-%m-%d %H:%M"

# 整个文件读不出来时，交给界面显示的提示文案
LOAD_ERROR_TEXT = "无法读取 exams.json"


@dataclass
class Exam:
    """一场考试。"""

    subject: str        # 科目名，如 "数学"
    start: datetime     # 开考时间
    end: datetime       # 结束时间

    def __str__(self):
        return f"{self.subject}({self.start:%m-%d %H:%M}~{self.end:%H:%M})"


def read_config(path):
    """
    读取 JSON 文件，返回 (原始配置字典, 错误信息)；两者必有一个为 None。
    文件不存在、没权限、JSON 语法错、顶层不是对象，都在这里兜住。
    """
    try:
        # utf-8-sig：兼容记事本另存为 UTF-8 时写在文件开头的 BOM，
        # 用普通 utf-8 读会被 BOM 顶掉第一个字符，导致 json 解析失败
        with open(path, "r", encoding="utf-8-sig") as f:
            config = json.load(f)
    except Exception as exc:                    # noqa: BLE001 —— 这里就是要兜住一切
        return None, f"{type(exc).__name__}: {exc}"
    if not isinstance(config, dict):
        return None, "顶层结构必须是 JSON 对象"
    return config, None


def parse_exams(config):
    """
    从配置字典里解析考试列表。

    - 单条解析失败（缺字段、时间格式不对、结束早于开始）：跳过该条，
      把警告打到控制台，其余条目照常解析
    - 返回按 start 升序排好的列表（后面的状态判断依赖这个顺序）
    """
    raw_list = config.get("exams")
    if not isinstance(raw_list, list):
        print("[考试时钟] exams.json 里没有 exams 数组，按「没有考试」处理", file=sys.stderr)
        return []

    exams = []
    for index, raw in enumerate(raw_list):
        try:
            subject = str(raw["subject"]).strip()
            start = datetime.strptime(str(raw["start"]).strip(), TIME_FORMAT)
            end = datetime.strptime(str(raw["end"]).strip(), TIME_FORMAT)
            if not subject:
                raise ValueError("subject 是空的")
            if end <= start:
                raise ValueError(f"结束时间 {end:%H:%M} 不晚于开始时间 {start:%H:%M}")
        except Exception as exc:                # noqa: BLE001 —— 单条出错只跳过这一条
            print(f"[考试时钟] exams.json 第 {index + 1} 条数据有问题，已跳过：{exc}",
                  file=sys.stderr)
            continue
        exams.append(Exam(subject, start, end))

    exams.sort(key=lambda exam: exam.start)
    return exams


def load(path):
    """
    读文件并解析，返回 (list[Exam], 错误信息)。

    整个文件读不了 -> ([], LOAD_ERROR_TEXT)
    单条数据有问题 -> 跳过该条，错误信息仍为 None（文件本身是好的）
    """
    config, err = read_config(path)
    if config is None:
        return [], LOAD_ERROR_TEXT
    return parse_exams(config), None

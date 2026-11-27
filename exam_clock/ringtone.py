# -*- coding: utf-8 -*-
"""
考试时钟 · 铃声播放

播放后端优先级：
    1. pygame.mixer —— 支持 wav / mp3 / ogg，还能控制音量
    2. winsound     —— Windows 自带，但只认 wav
    3. 都不可用     —— 静默跳过，只在控制台留一句警告

所有播放都在后台线程里进行，主循环（每秒刷新界面）永远不会被播放动作阻塞。
铃声文件缺失、格式不支持、没装后端，统统只警告不崩溃。
"""

import os
import sys
import threading

# 别让 pygame 在控制台打印那句 "Hello from the pygame community"
os.environ.setdefault("PYGAME_HIDE_SUPPORT_PROMPT", "1")

# 三种铃声场景
KINDS = ("start", "end", "warning")


class RingtonePlayer:
    def __init__(self, ringtone_config=None):
        """
        ringtone_config: exams.json 里的 "ringtone" 字典，
                         形如 {"start": "C:/...wav", "end": "...", "warning": "..."}
        """
        self.paths = {}        # 场景 -> 可用的文件路径
        self.sounds = {}       # 场景 -> 预先加载好的 pygame.Sound 对象
        self.backend = None    # "pygame" / "winsound" / None
        self._init_backend()
        self._load_paths(ringtone_config)

    # ------------------------------------------------------------ 初始化
    def _init_backend(self):
        """挑一个可用的播放后端。"""
        errors = []

        # 1) 首选 pygame：格式支持最全
        try:
            import pygame
            pygame.mixer.init()
            self.backend = "pygame"
            return
        except Exception as exc:
            errors.append(f"pygame: {exc}")

        # 2) 回落 winsound：Windows 自带，只支持 wav
        try:
            import winsound                      # noqa: F401 —— 只用来探测是否可用
            self.backend = "winsound"
            return
        except Exception as exc:
            errors.append(f"winsound: {exc}")

        # 3) 都不行：静默跳过
        self.backend = None
        print("[考试时钟] 没有可用的铃声后端，本次运行不会响铃（" +
              "；".join(errors) + "）", file=sys.stderr)

    def _load_paths(self, config):
        """检查配置里的每个铃声文件，能用的记下来。"""
        if not isinstance(config, dict) or not config:
            print("[考试时钟] exams.json 里没有 ringtone 配置，本次运行不会响铃",
                  file=sys.stderr)
            return

        for kind in KINDS:
            raw = config.get(kind)
            if not raw:
                print(f"[考试时钟] ringtone.{kind} 没有配置，这个场景不会响铃",
                      file=sys.stderr)
                continue

            # JSON 里习惯写正斜杠，normpath 统一成当前系统的写法
            path = os.path.normpath(str(raw))
            if not os.path.exists(path):
                # 路径不对就跳过这个场景，其他场景照常
                print(f"[考试时钟] 铃声文件不存在，ringtone.{kind} 已跳过：{path}",
                      file=sys.stderr)
                continue

            self.paths[kind] = path

            # pygame 后端预先加载成 Sound：第一次响铃时不用现读文件，
            # 也不会因为文件格式问题在响铃那一刻才炸
            if self.backend == "pygame":
                try:
                    import pygame
                    self.sounds[kind] = pygame.mixer.Sound(path)
                except Exception as exc:
                    print(f"[考试时钟] 铃声加载失败（格式可能不支持），"
                          f"ringtone.{kind} 已跳过：{path} -> {exc}", file=sys.stderr)
                    self.paths.pop(kind, None)

    # ------------------------------------------------------------ 播放
    def play(self, kind):
        """
        播放指定场景的铃声（"start" / "end" / "warning"）。
        返回是否真的触发了播放；任何异常都只打警告，不影响界面。
        """
        path = self.paths.get(kind)
        if not path or self.backend is None:
            return False        # 这个场景没配铃声 / 没有后端：静默跳过

        # 丢到后台线程里播：主循环继续跑，界面不会卡
        threading.Thread(target=self._play_in_thread, args=(kind, path),
                         daemon=True).start()
        return True

    def _play_in_thread(self, kind, path):
        """后台线程里真正发声的地方。"""
        try:
            if self.backend == "pygame":
                import pygame
                sound = self.sounds.get(kind)
                if sound is None:               # 理论上不会走到，兜底
                    sound = pygame.mixer.Sound(path)
                    self.sounds[kind] = sound
                sound.play()
            else:
                import winsound
                # SND_ASYNC：立刻返回，不阻塞这个线程
                winsound.PlaySound(path, winsound.SND_FILENAME | winsound.SND_ASYNC)
        except Exception as exc:                # noqa: BLE001 —— 放不出声也不能让程序挂
            print(f"[考试时钟] 铃声播放失败：{path} -> {exc}", file=sys.stderr)

    # ------------------------------------------------------------ 状态描述
    def describe(self):
        """给启动日志用的一句话描述。"""
        if self.backend is None:
            return "无可用后端"
        return (f"后端 {self.backend}，已就绪 {len(self.paths)} 个铃声"
                f"（{', '.join(sorted(self.paths)) or '无'}）")

<div align="center">

# 考试时钟 ExamClock

**给教室大屏用的考试倒计时 —— 全屏显示、自动响铃、可暂停可延时**

[![Stars](https://img.shields.io/github/stars/Qyntha/ClassClock?style=flat-square&label=Stars&color=blue)](https://github.com/Qyntha/ClassClock/stargazers)
[![Release](https://img.shields.io/github/v/release/Qyntha/ClassClock?style=flat-square&label=%E6%AD%A3%E5%BC%8F%E7%89%88&color=green)](https://github.com/Qyntha/ClassClock/releases)
[![Downloads](https://img.shields.io/github/downloads/Qyntha/ClassClock/total?style=flat-square&label=%E4%B8%8B%E8%BD%BD%E9%87%8F&color=orange)](https://github.com/Qyntha/ClassClock/releases)
[![License](https://img.shields.io/github/license/Qyntha/ClassClock?style=flat-square&label=License&color=blue)](LICENSE)
[![Windows](https://img.shields.io/badge/Windows-10%20%2F%2011-0078D6?style=flat-square)](https://github.com/Qyntha/ClassClock/releases)

<img src="theme_mockups/theme_01_green.png" width="900" alt="界面设计稿 · 青植（绿）">

<sub>界面设计稿 · 青植（绿）。另外两套主题见 [theme_mockups](theme_mockups)：霓虹夜（黑）、晴空（蓝）。</sub>

</div>

> [!WARNING]
> 使用前请先点工具栏最左侧的「编辑考试安排」，把 `exams.json` 里的示例考试换成真实安排。
> 否则开考、倒计时、铃声都会按示例数据（2026-06-07）触发。

教室大屏用的考试时钟。读取 `exams.json`，每秒判断考试状态，全屏展示考试名称、科目、倒计时、进度和当天日程；
在开考、剩 30 / 15 / 5 分钟、结束时播放铃声。附带图形化编辑器和 Windows 安装包。

## 功能

- 全屏时钟：考试名称 / 日期 / 实时时钟 / 科目 / 状态 / 倒计时 / 进度条 / 今日安排
- 状态机：未开考、进行中、场次间隙、全部结束，跨天考试（`23:00 - 次日 01:00`）也支持
- 五种铃声：开考、30 分钟、15 分钟、5 分钟、结束，可逐个试听与停用
- 五套主题：浅色、深色、青植（绿）、霓虹夜（黑）、晴空（蓝），运行时可切换
- 考试编辑：图形化增删场次、日期选择、跨天结束
- 暂停 / 延时：暂停冻结剩余时间并顺延；延时可按 1/2/5/10/50 分钟或自定义延长本场
- 诊断：`exams.json` 读取失败给出 E101~E108 错误码与自查报告，日志按 1 MB 轮转

## 目录结构

```
exam_clock_qt/        C++ / Qt 6 正式版（Windows）
  mainwindow.cpp        主窗口绘制：顶栏、中部、日程条
  scheduler.cpp         状态机、倒计时、铃声事件检测
  examdata.cpp          exams.json 读写、错误码、日志
  theme.h               全部配色（唯一颜色来源）
  exameditor.cpp        考试安排编辑器
  historydialog.cpp     历史版本面板
  packaging/            NSIS 安装包脚本与位图
  tools/bump_version.ps1  版本号递增
HandoverDocument/     交接文档（功能说明 / UI 设计规范）
theme_mockups/        主题设计稿与生成脚本
```

## 构建（Windows / MSVC / Qt 6）

需要 Visual Studio 2022、Qt 6.6+（MSVC 64 位）、CMake 3.21+。

```bat
cd exam_clock_qt
cmake -S . -B build-msvc -DCMAKE_PREFIX_PATH=E:/Qt/6.12.0/msvc2022_64
cmake --build build-msvc --config Release
```

运行前把 Qt 的 `bin` 加进 `PATH`：

```bat
set PATH=E:\Qt\6.12.0\msvc2022_64\bin;%PATH%
build-msvc\Release\exam_clock_qt.exe
```

自检（不启动界面，输出 14 项状态机检查，退出码 = 失败数）：

```bat
build-msvc\Release\exam_clock_qt.exe --selftest
```

打包安装包需要 NSIS 3.x：

```bat
cmake --build build-msvc --config Release
copy build-msvc\Release\exam_clock_qt.exe packaging\app\
copy exams.json packaging\app\
copy Sounds\* packaging\app\Sounds\
makensis packaging\installer.nsi
```

## 数据文件

`exams.json` 与 exe 放在同一目录（也支持当前工作目录）。格式：

```json
{
  "exam_name": "2026年期末考试",
  "theme": "green",
  "ringtone": { "start": "Sounds/开始答题-1.5s响铃.wav", "disabled": [] },
  "exams": [
    { "subject": "语文", "start": "2026-06-07 09:00", "end": "2026-06-07 11:00" }
  ]
}
```

`theme` 可选 `light` / `dark` / `green` / `black` / `blue`，非法值回落 `light`。

## 下载

安装包见 [Releases](../../releases) 页，文件名 `ExamClock_Setup_x.y.zzz.exe`
（本地打包出来是中文名 `考试时钟_Setup_x.y.zzz.exe`，内容相同），按当前用户安装，
不需要管理员权限，重装与卸载默认保留 `exams.json`。

## 文档

- `HandoverDocument/Main_dsh.md` —— 功能、构建、安装包、踩坑记录
- `HandoverDocument/UI_wkb.md` —— 版式坐标、配色规范、各状态的视觉规则

## 许可证

Copyright (C) 2026 Xiangsi Software

本程序是自由软件：你可以依据自由软件基金会发布的 **GNU 通用公共许可证第 3 版**（或你选择的任何更新版本）
的条款重新分发和/或修改它。许可证全文见 [LICENSE](LICENSE)。

本程序基于「有用」的期望分发，但不提供任何担保，甚至不包含适销性或特定用途适用性的默示担保，
详见 GNU 通用公共许可证。

你应该已随本程序收到一份 GNU 通用公共许可证；如果没有，见 <https://www.gnu.org/licenses/>。

SPDX-License-Identifier: `GPL-3.0-or-later`

**关于分发**：Releases 里的安装包（含 exe 与 `Sounds/` 铃声）与本源码仓库一一对应，
符合 GPLv3 关于「随二进制提供对应源程序」的要求。程序动态链接 Qt（LGPLv3 / GPLv3 双许可），
动态链接方式符合 Qt 的许可条件。

**二次开发**：如果你修改后分发（包括发布安装包），需要同样以 GPLv3 开放源程序。

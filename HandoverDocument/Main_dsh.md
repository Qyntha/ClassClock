# 考试时钟（ExamClock）交接文档

> 给接手的 AI / 开发者：先读这份文档，再读代码。
> 最后更新：2026-11-28，版本 **1.1.010**。
>
> 配套文档：UI / 主题设计部分见同目录 `UI_wkb.md`（由 UI 设计方维护，功能与构建仍以本文为准）。
> 注：本文原为 `exam_clock_qt/HANDOVER.md`，2026-11-22 移入 `HandoverDocument/` 并改名。

---

## 0. 一句话

教室大屏用的考试时钟：读取 `exams.json`，每秒判断考试状态，全屏展示科目、倒计时、
进度和当天日程，开考 / 30 / 15 / 5 分钟 / 结束时播放铃声；带图形化编辑器和 NSIS 安装包。

两套实现：

| 目录 | 技术 | 状态 |
|---|---|---|
| `exam_clock/` | Python + Tkinter | 最早的完整原型（布局参照物）。**2026-11-28 起不再随仓库发布**，仅本机保留 |
| `exam_clock_qt/` | C++ / Qt 6.12 / MSVC 2022 | **正式版**，下文全部指它 |

---

## 1. 目录结构（exam_clock_qt/）

```
main.cpp             入口：高DPI、--selftest / --now / --inputlog / --screenshot / --history-screenshot / --paused / --timesync-test
mainwindow.h/.cpp    主窗口：QWidget 自绘、顶部按钮栏、对齐整秒、按考试事件触发铃声、暂停/延时、网络授时时间轴
examdata.h/.cpp      读 exams.json、错误码 E101~E108/E201、诊断报告、日志轮转、路径解析
scheduler.h/.cpp     状态机 + buildDisplay()、倒计时/进度格式化、铃声事件检测、--selftest
timesync.h/.cpp      HTTPS Date 网络授时 + QElapsedTimer 单调时间轴，偏差 5 秒内线性追平
theme.h              light / dark / green / black / blue 五套调色板（界面颜色唯一来源）
ringtone.h/.cpp      PlaySound 播放，5 种铃声 + 停用集合 + 停止播放
exameditor.h/.cpp    编辑考试安排对话框（名称/日期/表格/跨天/保存）
ringtonedialog.h/.cpp 「更多铃声设置」对话框（5 行 + 试听/停用 + 浏览）
historydialog.h/.cpp 「历史版本」模态面板，C++ 常量数组 + QScrollArea + QLabel
version.txt          版本号唯一来源（1.1.010）
version.h.in         CMake 生成 version.h
app.rc.in            exe 图标 + VERSIONINFO（版本资源）
assets/              社徽 logo.png / logo_256.png / app.ico
Sounds/              15 个自制铃声 wav（打包进安装包，装到程序目录 Sounds\）
exams.json           示例/当前使用的考试数据
packaging/           installer.nsi、app/（打包暂存目录）、欢迎页位图、app.ico
dist/                考试时钟_Setup_1.1.010.exe（最近一次打包）、Setup_1.1.009.exe 等（回退用）
                     安装包已随 1.1.010 重打
tools/bump_version.ps1  版本号递增脚本
build-msvc/          VS 2022 生成目录
PreviewPicture/      离屏预览图（历史面板、主题/工具栏、暂停/延时态截图，不参与打包）
```

---

## 2. exams.json 数据格式

```json
{
  "exam_name": "2026年期末考试",
  "theme": "light",
  "ringtone": {
    "start":     "Sounds/开始答题-1.5s响铃.wav",
    "warning30": "Sounds/还有30分钟-有嘟声.wav",
    "warning15": "Sounds/还有15分钟-有嘟声.wav",
    "warning5":  "Sounds/还有5分钟-有嘟声.wav",
    "end":       "Sounds/考试结束-完整-1.5s响铃.wav",
    "disabled":  ["warning15"]
  },
  "exams": [
    {"subject": "数学", "start": "2026-06-07 09:00", "end": "2026-06-07 11:00"}
  ]
}
```

- 时间格式固定 `yyyy-MM-dd HH:mm`；单条错误（缺字段/格式错/end<=start）跳过并记 E108。
- `theme` 认 `"light"` / `"dark"` / `"green"` / `"black"` / `"blue"` 五个值，
  大小写不敏感；其它值（含缺失）回落 `light`。顶部主题下拉切换后立即写回此字段。
- 铃声路径可以是**相对路径**，按 `exams.json` 所在目录解析（便于随安装目录移动）。
- 旧字段 `"warning"` 自动当作 `warning5`（向后兼容）。
- `disabled` 里列出的种类即使有路径也不播放。

**查找顺序**（`examdata::examPathCandidates`）：

1. exe 同目录 `exams.json`
2. 当前工作目录
3. 源码目录（仅开发用）

**保存规则**（编辑器）：只替换 `exams` 和 `ringtone`，并写回当前 `exam_name`/`theme`
（编辑器不提供主题下拉，但会保留打开时的主题值），其它未知字段保留；用 `QSaveFile`
原子写；按 start 升序；重装/卸载默认保留 `exams.json`。
顶部主题下拉用 `examdata::saveThemeName()` 只改 `theme` 一个字段，不碰考试和铃声。

---

## 3. 状态机（scheduler）

- 每次 tick 扫描全部考试，**不要求 `exams` 已按 start 排序**：
  - 当前：第一个满足 `start <= now < end` 的考试；没有则无当前考试。
  - 下一场：所有 `start > now` 中最早的一场；没有则为 AFTER_ALL。
  - `now` 早于所有考试 start -> BEFORE_ALL；否则 BETWEEN_EXAMS。
- 左闭右开：`now == start` 算刚开始；`now == end` 算已结束。
- 倒计时永远不为负（格式化里再兜底）。
- 跨天：主倒计时显示总小时（如 `10:00:00`）；底部“今日安排”列出与当天有交集的考试
  （`start < 次日 00:00` 且 `end > 当天 00:00`），跨天时间显示 `23:00 - 次日 01:00`。
- 编辑器支持“结束日：当天/次日”，保存校验 `end > start`、时长不超过 24 小时；
  按开始时间排序后不允许重叠（首尾相接允许）。
- 倒计时颜色：>15 分钟主文字色 / 5~15 橙 / <5 红 / 间隙蓝。
- AfterAll 三个分支设置 `DisplayData::clockMode = true`，只影响绘制层中心显示北京时间；
  `countdownText` 仍保留 `--:--:--`，自测、日志、截图比对不受影响。
- `--selftest` 共 14 项检查：基础状态、首尾相接、下一 tick 不重复、45 分钟 warning30、
  跨多档只留 warning5、30 分钟开考不误响 warning30、30 分钟 warning15、时钟回拨、
  跨天 00:30/01:00 等；退出码=失败数。

典型输出：`BEFORE_ALL 语文 00:30:00`、`IN_PROGRESS 语文 00:45:00`、
`BETWEEN_EXAMS 数学 00:15:00`、`IN_PROGRESS 数学 01:30:00`、`BETWEEN_EXAMS 化学 10:00:00`。

---

## 4. 主界面

- 最大化窗口（`showMaximized`），保留系统标题栏；标题 `考试时钟  v1.1.010`。
- 顶部一条 42px 按钮栏，左侧从左到右：`编辑考试安排`（Ctrl+E）、主题下拉、`历史版本`、
  `文件诊断`；右侧是暂停组 + 延时：暂停时先出现「已暂停 00:03:42」胶囊，再是固定 92px 的
  「暂停」/「继续」按钮，最右是固定 76px 的 `延时` 按钮。主题下拉是 `QComboBox`，
  5 项：浅色 / 深色 / 青植·绿 / 霓虹夜·黑 / 晴空·蓝；选择后立即重绘并写回 `exams.json`
  的 `theme`。按钮用 QPushButton 实现，**不是 QMenuBar**（原因见第 11 节）。
- 主体用 QPainter 按 1920×1080 设计稿绘制：
  - 顶部条：考试名称 / 日期+星期 / 实时时钟（48px）；空间不够时自动省略考试名称，
    错误提示最多占左侧区域的一半，不会压住时钟
  - 中部：科目 100px、状态 48px、倒计时 180px（Consolas）、进度条 60% 宽 30px 高、
    进度文字 32px
  - 空状态（`scheduler::State::AfterAll` 三个分支，含“今天考完、进度条满格”）：
    中心改显示北京时间 `HH:mm:ss`，180px、`progress_fill → progress_fill_end` 渐变，
    y=505；下面 y=645 一行 32px「北京时间」+ 字距 10 + 两侧各 110px 渐隐短线；
    进度条、端点光点、`progressText` 整段不画。`DisplayData::clockMode` 只影响绘制，
    `countdownText` 仍是 `--:--:--`，自测/日志不变。
  - 底部：今日安排 40px，行高自适应，done/now/todo 三种配色；长科目/长时间按列宽省略
- 缩放：`scale = min(width/1920, (height-42)/1080)`；非 16:9 时内容整体居中，背景铺满，
  不再全部挤在左上角。
- 每秒 `QTimer` 刷新，每次用 singleShot 对齐到下一个整秒，不累积漂移。
- 时间轴：`m_timeSync.now()` 是唯一时间源；它用 `QElapsedTimer` 单调递增，启动时通过
  HTTPS `Date` 头校正一次，之后即使 Windows 系统时间被手动/NTP 改动也不会回跳或快进。
  倒计时用向上取整，08:00:00.500 仍显示 `00:45:00`，不会“开考少一秒”。详见 6.4。
- 暂停/继续：`m_paused` / `m_pausedAt` / `m_pausedAccumMs` 只存在运行期，不写 `exams.json`。
  有效时间轴 `effectiveNow = realNow - 累计暂停时长`；`buildDisplay()` 和
  `detectRingEvents()` 都用它。暂停时状态胶囊变橙「考试已暂停」、倒计时 68% 透明度、
  进度条 50% 且隐藏端点光点、进度文字改「已暂停 hh:mm:ss · 恢复后自动顺延」；
  右上角时钟仍显示真实时间。只有 `State::InProgress` 时按钮可用。
  暂停/恢复各写一条 `exam_clock_qt.log`。
- 延时：最右「延时」按钮打开右上浮层（560 宽，top 52），快捷 +1/+2/+5/+10/+30 分、
  自定义 1~60 分；延时只改当前场的 `end` 并写回 `exams.json`，多次累加，撤销恢复本次运行
  开始前的 `end`；与下一场重叠只提示。详见 6.3。
- 读取失败时顶部显示 `无法读取 exams.json（E1xx）`；启动首次致命错误会弹诊断框。

---

## 5. 铃声（用户特别强调）

**五种铃声**：`start` 开考、`warning30`、`warning15`、`warning5`、`end` 结束。

- 播放：Windows `PlaySoundW(..., SND_FILENAME|SND_ASYNC|SND_NODEFAULT)`，**只支持 wav**；
  CMake 链接 `winmm`。
- 触发：每次 tick 调 `scheduler::detectRingEvents(exams, 上一 tick, 当前 tick)`，
  **按每场考试独立判断**，不再依赖全局状态跳变：
  - 区间跨过 `exam.start` 响 start，跨过 `exam.end` 响 end；
  - 30/15/5 分钟按 `end - 阈值` 计算，阈值必须落在本 tick 的 `(from, to]` 内；
  - 首尾相接的两场（A.end == B.start）也会先响 A 的结束、再响 B 的开考；
  - 程序启动第一帧只建基线不响；时钟回拨不补铃；
  - 睡眠/卡死超过 30 秒不补旧铃，普通 1~3 秒卡顿会补响；
  - 多个事件进队列，优先级 `end > start > warning5 > warning15 > warning30`，
    最多 4 个，间隔约 700ms；同一场同一 tick 跨多档只保留最紧急的一档。
- 被 `disabled` 停用的种类不播放。
- **编辑器**：
  - 铃声区两行：开考铃声、结束铃声（路径 + 浏览…）
  - 「提醒铃声：`更多铃声设置…`」按钮打开 `ringtonedialog`
  - 「更多铃声设置」窗口五行：开考/30分钟/15分钟/5分钟/结束，每行
    **路径框 + 试听 + 停用/启用 + 浏览…**；停用后路径变灰、保留内容、按钮文字变「启用」，
    该铃声不播放。浏览只收 `.wav`，默认从程序 `Sounds\` 目录打开。
  - 「试听」只验证并播放当前路径，不受停用状态影响；底部「停止试听」和关闭窗口都会停止。
  - 手输/粘贴的路径在点「确定」时统一回写，再按“启用且非空必须是本机存在的 .wav”校验。
  - 保存时把停用项写进 `ringtone.disabled` 数组。
- `Sounds/` 里是用户提供的 15 个自制铃声（开始答题/还有30/15/5分钟/考试结束的多种变体）。

---

## 6. 主题（1.1.005 扩展，1.1.006 起空状态也用主题色）

- `theme.h` 的 `kLight` / `kDark` / `kGreen` / `kBlack` / `kBlue` 是唯一颜色来源；
  界面代码只引用 Palette 字段，不写死色值。
- 浅色主题为教室远距离可读性专门调过：`status_normal 059669`、`status_warning d97706`、
  `status_urgent dc2626`、`schedule_done 6b7280`、`schedule_active_text 047857`、
  `progress_bg d1d5db`。
- 深色主题保持最初配色（`1a1a2e` 背景等）。
- 1.1.005 按 `UI_wkb.md` 新增三套（`theme_mockups/` 有视觉稿）：
  - `green` 青植：`f4fff8` 底，翠绿 `047857`，背景渐变到 `e6f8ff`，
    进度条 `34d399 → 84cc16`，青色柔光。
  - `black` 霓虹夜：`06070b` 底，荧光绿 `3ff0ad`，紫 `8b5cf6` 作为第二强调色，
    进度条 `5ef1c2 → 3ee0f0`，上半部 64px 网格 + 三团径向辉光。
  - `blue` 晴空：`f2f8ff` 底，`0b63f6` 作为“进行中”状态色（蓝主题里不是绿），
    进度条 `2563eb → 22d3ee`，蓝白渐变 + 右下双圆环 + 点阵柔光。
- Palette 末尾新增三个字段（只追加，保证旧字段顺序不变）：
  `bg_gradient_end`（背景渐变终点）、`progress_fill_end`（进度/倒计时渐变终点）、
  `accent_secondary`（第二强调色/光晕）。
- 新增的 6 个视觉元素（版式坐标未动）：
  1. 顶部条下沿 3px 两端透明渐变线（`drawGradientRule`）；
  2. 状态文字外圆角胶囊 + 左侧状态色圆点（`drawMain`）；
  3. 倒计时渐变文字，深色主题叠两层柔光；
  4. 进度条渐变填充 + 端点 22px 光点 + 30px 外圈柔光；
  5. “今日安排”左侧 8×34 渐变竖条；
  6. 底部分区玻璃带 + 渐变分隔线（`drawSchedule`）。
- 背景由 `drawBackdrop()` 铺满整窗：`light` / `dark` 保持原平铺底色，不加新装饰；
  `green` / `black` / `blue` 才走渐变、三团光雾/辉光和网格/圆环。玻璃带只覆盖日程区，
  不挡工具栏。
- 工具栏样式由 `applyToolBarStyle()` 按当前主题重刷：按钮/下拉用 `status_gap` 底、
  `bg` 字；工具栏透明，让背景渐变透上来。
- 主题切换入口只在主窗口顶部；编辑器里**没有**主题下拉（本轮范围）。
  选择后先即时重绘，再 `saveThemeName()` 原子写回 `exams.json`；写失败只提示，
  主题仍在本轮运行生效；`exams.json` 不存在时提示“主题只在本次运行生效”。

---

## 6.1 历史版本面板（1.1.007）

- 顶部按钮栏顺序固定为「编辑考试安排 → 主题下拉 → 历史版本 → 文件诊断」，
  `buildToolBar()` 里 `historyButton` 插在 `m_themeCombo` 之后；工具栏高度仍 42。
- 点击「历史版本」打开 `HistoryDialog` 模态框（无遮罩）：
  1160×800 居中、圆角 26、内边距 44；标题 38px、副标 20px；右上 44px 圆形关闭按钮（×）；
  列表用 `QScrollArea`，条目用 `QLabel` + 布局拼装（不用整段富文本）。
- 版式：左列版本号宽 126 右对齐（21px Consolas）；时间线在 x=150；节点 14px；
  正文自 186 起；日期 20px，当前版本带「当前」胶囊；要点 24px、固定 37px 行高；
  底栏 1px 分隔线 +「本地记录 · 只读 · 当前版本 vX」+ 关闭按钮。
- 数据：`historydialog.cpp` 的 `const QVector<VersionNote> kVersions`，C++ 常量数组，
  不解析 md/json。当前版本用 `version.h` 的 `APP_VERSION_STRING` 比对并置顶高亮；
  若数组里找不到当前版本，自动补一条合成记录。
- 升版本号时要在 `kVersions` 顶部补一条对应记录，否则会出现版本号与面板断层。
- 预览：`--history-screenshot <png> --theme green` 可离屏渲染面板；
  预览图统一放 `exam_clock_qt/PreviewPicture/`，不要放源码根目录。

---

## 6.2 暂停 / 继续（1.1.008）

- 暂停按钮在「延时」左侧，固定宽 92px；文字随状态变化「暂停」/「继续」，
  暂停时底色 `status_warning`，非暂停时 `status_gap`。
- 左侧胶囊只在暂停时显示：高 30、圆角 999、warning 12% 底 + 34% 描边；
  「已暂停」13px 加粗，时间 15px Consolas（`00:03:42`，定长不抖）。
- 大屏联动：状态胶囊橙色 + 两根竖条图标；倒计时只降透明度到 68%，不改变色相；
  进度条整体 50% 且不画端点光点；进度文字 y=706 改为橙色加粗
  「已暂停 00:03:42 · 恢复后自动顺延」；右上角时钟照常走真实时间。
- 时间轴：`effectiveNow(realNow)` 减去累计暂停时长；暂停期间它冻结，恢复后继续。
  好处是倒计时、进度、日程状态、30/15/5 铃声全部共用一条时间轴，不会出现补跳/负数。
- 只有 `State::InProgress` 时按钮可用；`BeforeAll` / `BetweenExams` / `AfterAll` 置灰。
- 暂停/恢复各写一条 `exam_clock_qt.log`（含真实时间和累计暂停秒数）。
- **符号字符已全部改为几何绘制**（1.1.011）：`ScheduleRow` 不再带 `icon` 字段，
  底部日程行的标记由 `MainWindow::drawScheduleMark()` 按 `state` 画：
  `done` 折线对勾（笔宽 4.5、圆头）、`now` 实心圆 r=8 + r=15 半透明光环（alpha 48）、
  `todo` 空心圆 r=9（笔宽 3.5）。按钮文字也不再带图标前缀。
  这样换字体、换机器都不会出现方框或缺字。
- 预览：`--screenshot <png> --theme green --now "2026-11-10 21:45" --paused`
  可渲染暂停态；`--now` 只接受 `yyyy-MM-dd HH:mm`，不要带秒。

---

## 6.3 延时（1.1.009）

- 工具栏最右 `延时` 按钮（固定 76px），暂停按钮因此左移一位；只有 `State::InProgress`
  可用，其它状态置灰并显示 tooltip。
- 点击弹出 `QFrame` 浮层，父级是主窗口、不是模态对话框：`right:12px; top:52px; width:560px`，
  圆角 20、不透明底、投影；面板打开时倒计时照常走。点面板外或 Esc 关闭。
- 面板内容：标题「延长本场考试」；副标 `科目 · 开始 - 原结束 → 新结束`；快捷
  `+1/+2/+5/+10/+30 分`；自定义 `1~60` 分 + 确定；底栏「已延时 N 分 · 结束时间 HH:mm」+
  「撤销延时」。累计上限 120 分钟，超限快捷块置灰。
- 逻辑：`applyExtension()` 把当前场 `end` 后移 N 分钟，`m_originalEnds` 记录第一次延时前的
  `end`；`undoExtension()` 用该值全部还原。`m_exams` 更新后 `buildDisplay()` /
  `detectRingEvents()` 自动按新 `end` 算倒计时、进度和铃声。
- 持久化：延时是真实时间变更，`saveExamEnd()` 按 `subject + start` 定位 JSON 条目、只改
  `end`，QSaveFile 原子写；写失败弹提示。暂停不写文件。
- 铃声不重响：`m_rungKeys` 以 `examIndex:kind` 记录已经入队的提醒；延时后旧提醒即使又落回
  未来也不重复。`loadData()` 清空 `m_originalEnds` / `m_rungKeys`。
- 与下一场重叠只提示（`延时后将与下一场「数学 12:30」重叠` / `距下一场仅剩 N 分钟`），
  不自动修改下一场。
- 进度文字在延时 >0 时追加 `· 已延时 N 分`；进度条分母随新 `end` 变大，百分比回落是正常的。
- 跨天允许：`saveExamEnd()` 不做 24 小时编辑校验；结束时间可推过 00:00。
- 预览：`--screenshot PreviewPicture\extend_green.png --theme green --now "2026-11-10 21:44" --extend`
  （`--extend` 内存加 6 分钟并打开面板，不写文件）。
- 日志：真实延时/撤销各写一条 `exam_clock_qt.log`，含科目、开始时间、旧/新 end、累计分钟。

## 6.4 网络授时与时间精度（1.1.010）

> 用户报告过“时钟偶尔一次跳 2 秒、和实际时间对不齐”。根因有两类：
> 1) 每秒重复 `setStyleSheet()` / 对隐藏的延时面板 `adjustSize()`，低配机事件循环被拖慢，
>    singleShot 对齐会漏拍；
> 2) `QDateTime::secsTo()` 截断毫秒，开考 0.5 秒时倒计时会少 1 秒。
> 修复方式如下，后续不要退回 `QDateTime::currentDateTime()` 直接算倒计时。

- **唯一时间源**：`TimeSync::now()`。内部 `QElapsedTimer` 单调递增，基准只在启动/周期
  授时时校正；Windows 系统时钟被 NTP 或手动调整，不会让大屏回跳/快进。
- **授时方式**：`QNetworkAccessManager` 对 `https://www.baidu.com/`、`https://www.qq.com/`、
  `https://www.microsoft.com/` 发 `HEAD`，取响应头 `Date`（`Qt::RFC2822Date`；GMT 先归一化
  成 `+0000`）。NTP UDP 123 在不少考场网络被屏蔽，HTTPS 穿代理更稳。
- **精度**：`Date` 只有整秒，取 `+500ms` 作为该秒中点；**不加 RTT/2**（主线程首次渲染的
  卡顿会被算进 RTT，曾导致一次快进 2~3 秒）。单次误差 <1 秒 + 单程网络。
- **平滑**：同步偏差不直接 `setBase` 跳过去，而是在 5 秒内线性追平（`kSlewMs`），
  大屏不会出现“秒数突然跳 1~2 秒”。
- **调度**：30 分钟周期同步；全部服务器失败 10 分钟重试；单请求 10 秒超时；失败不影响
  本地单调时间轴，只写日志。启动时异步，不阻塞窗口。
- **调试**：`--timesync-test <txt>` 单独跑一次授时，输出 `OK/FAIL`、服务器、偏差、RTT。
- **日志**：成功/失败写 `exam_clock_qt.log`（`网络授时成功/失败`），含偏差和 RTT。
- **时间显示**：`tick()` 用 `m_timeSync.now()`；右上角时钟与倒计时共用这条轴。暂停时
  `effectiveNow = m_timeSync.now() - 累计暂停`；`scheduleNextTick()` 用
  `m_timeSync.now().time().msec()` 对齐整秒。
- **倒计时取整**：`scheduler.cpp` 的 `secondsCeil()`；进度用毫秒算 ratio。自测含
  08:00:00.500 / 08:00:01.000 / 08:44:59.500 三个用例。

---

## 7. 版本号（用户特别强调，必须遵守）

- **唯一来源**：`exam_clock_qt/version.txt`，当前内容 `1.1.010`。
- 流转：CMake 读取 → 生成 `version.h`（窗口标题、诊断报告「版本」行、历史面板当前版本）
  + `app.rc`（exe 属性版本，`FILEVERSION 1,1,10,0`）
  + NSIS 直接读 `version.txt`（安装包文件名、控制面板 DisplayVersion）。
- 规则（用户定）：
  - 每次小改动：**第三位 +1**（1.0.001 → 1.0.002 …）
  - 累计 10 次小改动：**提醒用户**，确认后第二位 +1、第三位归 000（1.0.010 → 1.1.000）
  - 重大调整：第一位 +1，后两位归零（1.1.000 → 2.0.000）
- 工具：`tools/bump_version.ps1`
  ```
  .\tools\bump_version.ps1          # 小改动 +1
  .\tools\bump_version.ps1 -Minor   # 升 minor，patch=000
  .\tools\bump_version.ps1 -Major   # 升 major
  ```
  patch 到 10 时会打印黄色提醒（不自动升 minor）。
  **脚本必须保存为 UTF-8 with BOM**，否则 PowerShell 5.1 读中文会乱码报语法错。
- 当前 1.1.010 已包含：问题 2（手输铃声路径）、问题 3（铃声事件检测/跨天/对齐整秒）、
  日志轮转、铃声试听、界面文字省略与内容居中、1.1.005 的三套新主题与顶部主题下拉、
  1.1.006 的空状态北京时间（中心时钟 + 标签，去掉空状态进度条/说明文字）、
  1.1.007 的「历史版本」模态面板、1.1.008 的暂停/继续与有效时间轴冻结、
  1.1.009 的延时面板/结束时间后移/撤销/写回 exams.json/铃声去重，
  以及 1.1.010 的网络授时、单调时间轴、倒计时向上取整与每秒样式重建修复。
  **下一次有代码改动先升到 1.1.011，再改代码。**

---

## 8. 安装包（用户特别强调）

**`dist/考试时钟_Setup_1.1.010.exe`**（约 25.2 MB，含 Sounds；NSIS 3.08）

> 2026-11-24 已按 1.1.010 重新打包；payload exe 的 ProductVersion/FileVersion 均为
> 1.1.010，安装包内示例 `exams.json` 含 5 场考试。安装包资源版本与源码版本一致。
>
> **2026-11-28 又重打了一次（仅换配置，exe 未变）**：原包里的 `exams.json` 是开发机配置，
> 五个铃声写成了 `D:/he.9/...` 绝对路径，别人装到别的电脑上**一个铃声都不会响**。
> 已把它换成相对路径的示例配置（`Sounds/*.wav`，2026-06-07 三场）后重新 `makensis`，
> 产物 25,220,271 字节，GitHub Release `v1.1.010` 的附件已同步替换。
> 教训：`copy exams.json packaging\app\` 之前先确认里面没有本机绝对路径。

- 按当前用户安装：`%LOCALAPPDATA%\Programs\ExamClock`，**不需要管理员**。
- 安装选项页（nsDialogs 自定义页，替换了早期“连弹 4 个框”）：
  - 三个复选框：创建桌面快捷方式 / 添加到开始菜单 / 固定到任务栏
  - 检测到旧版本时显示两个单选：
    - **卸载旧版本后安装（推荐，考试安排会保留）**
    - **保留旧版本，共存安装**
- 共存安装：装到 `%LOCALAPPDATA%\Programs\ExamClock-1.1.010`，
  卸载键 `...\Uninstall\ExamClock-1.1.010`，快捷方式名 `考试时钟 1.1.010`。
- 静默安装（/S）：检测到旧版默认**共存**，不弹窗、不擅自卸载。
- 重装/升级**不覆盖**已有 `exams.json`；卸载默认保留（弹窗询问，静默保留）。
- 卸载信息写在 HKCU Uninstall 下，控制面板可卸载；`install_info.ini` 记录共存版自己的
  快捷方式名/键。
- 任务栏固定是 best-effort：先用 ShellExecute `taskbarpin` verb，再往
  `%APPDATA%\...\User Pinned\TaskBar` 拷快捷方式；Win11 常被拦截，会提示手动固定。
- 安装包图标/欢迎页：社徽 `app.ico` + `welcome.bmp`/`header.bmp`（由 logo 生成）。
- **重要修改**：卸载旧版的动作已从「选项页离开时」移到「安装 Section 开始」，
  避免用户在目录页返回/取消时旧版被提前卸掉（曾实测出这个问题）。
- 打包步骤：
  ```
  cmake --build build-msvc --config Release
  copy build-msvc\Release\exam_clock_qt.exe packaging\app\
  copy exams.json packaging\app\
  copy Sounds\* packaging\app\Sounds\
  "E:\Program Files (x86)\NSIS\makensis.exe" packaging\installer.nsi
  ```
  `installer.nsi` 必须 **UTF-8 with BOM**。
- 实测结论（2026-11-14，三项均通过）：
  - 旧版→卸载旧版：原地升级，exams.json 保留
  - 旧版→共存：两份并存、两条卸载项、两个快捷方式
  - 全新安装：47 文件、Sounds 15 个、默认铃声指向 Sounds

---

## 9. 错误码 / 诊断 / 输入日志

**错误码**（`examdata.h` 的 `examcode`）：

| 码 | 含义 |
|---|---|
| E101 | 找不到 exams.json（所有候选路径都不存在） |
| E102 | 路径存在但不是文件 |
| E103 | 打不开（权限/占用） |
| E104 | JSON 语法错（带行列号） |
| E105 | 顶层不是对象 |
| E106 | 缺少 exams 数组 |
| E107 | 没有有效考试（警告级） |
| E108 | 有若干条被跳过（警告级） |
| E201 | 保存失败 |

- 启动时 E101~E106 会弹「文件诊断」对话框（含查找路径、同名可疑文件如 `exams.json.txt`、
  排查建议）；警告级只显示在顶部。
- 每次加载写入 exe 同目录 `exam_clock_qt.log`（追加）；超过 1 MB 轮转为 `.1`/`.2`，
  只保留 2 个历史文件，写不了退 `%TEMP%`。输入诊断日志同样按 1 MB 轮转。
- 顶部「文件诊断」按钮可随时查看完整报告。

**输入诊断（排查“幽灵点触”）**：`--inputlog`

- 窗口标题加「（输入诊断）」，把本窗口收到的鼠标按下/抬起/双击/移动（限流）、滚轮、
  触摸事件、窗口激活/失活写入 exe 同目录 `exam_clock_input.log`，带毫秒时间、
  窗口内坐标、屏幕坐标、设备名+类型（鼠标/触摸屏/手写笔…）。
- 判断：幽灵点触期间日志为空 → 输入没经过本程序；出现“触摸屏”设备且 x≈0 →
  是触摸设备/驱动在发点，程序只是被动记录。
- 结论：本程序无全局钩子、无 SendInput、无触摸注入、不置顶、不常驻；
  早期版本 `E:\Program Files (x86)\考试时钟` 已被用户卸载。

**主题/历史面板截图（无交互桌面也可用）**

- `--screenshot <png> [--theme green] [--now "..."] [--paused] [--extend]`：创建主窗口并
  `grab()` 成 PNG，不开事件循环；按 1920×1122（1080 设计稿 + 42px 工具栏）渲染后退出；
  `--paused` 固定模拟暂停 222 秒，`--extend` 内存加 6 分钟并打开延时面板（不写文件）。
- `--history-screenshot <png> [--theme green]`：只创建历史版本面板并 `grab()`。
- 预览图统一放在 `exam_clock_qt/PreviewPicture/`，不要放源码根目录。
- 例：`exam_clock_qt.exe --screenshot PreviewPicture\green.png --theme green --now "2026-11-10 21:42"`；
  暂停态：`--screenshot PreviewPicture\pause_green.png --theme green --now "2026-11-10 21:45" --paused`；
  延时态：`--screenshot PreviewPicture\extend_green.png --theme green --now "2026-11-10 21:44" --extend`。
  注意 `--now` 只接受 `yyyy-MM-dd HH:mm`，带秒会解析失败并回落到真实时间。
- `--timesync-test <txt>`：只跑一次 HTTPS Date 授时，输出服务器、偏差、RTT；不创建窗口，
  适合验证考场网络是否放行 443。

---

## 10. 构建环境与命令

- VS2022：`D:\he.9\vs202201`
- Qt 6.12.0 MSVC：`E:\Qt\6.12.0\msvc2022_64`（CMake 最低要求 6.6，`QColor::fromString` 需要）
- CMake：`D:\he.9\vs202201\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe`
- NSIS 3.08：`E:\Program Files (x86)\NSIS\makensis.exe`
- 在 Developer Command Prompt for VS 2022 中：
  ```
  cd /d D:\he.9\code_file\ExamTimer\exam_clock_qt
  cmake -S . -B build-msvc -DCMAKE_PREFIX_PATH=E:/Qt/6.12.0/msvc2022_64
  cmake --build build-msvc --config Release
  set PATH=E:\Qt\6.12.0\msvc2022_64\bin;%PATH%
  build-msvc\Release\exam_clock_qt.exe
  ```

---

## 11. 踩过的坑（别再踩）

1. **QMenuBar::setStyleSheet 在本机 Qt 6.12 会卡死**（最小复现也卡，CPU 0%）。
   顶部入口因此改为 QPushButton 工具条。不要再改回 QMenuBar。
2. **QComboBox 也不能套完整样式表**：给 `QComboBox#themeCombo QAbstractItemView`
   或 `::drop-down` 写 QSS，会在窗口创建阶段卡死（表现是进程存活、无窗口、无输入日志）。
   现在只对 `QComboBox` 本体写 background/color，保留原生下拉箭头；要改下拉项风格，
   用调色板或自绘 QMenu，别碰 `QAbstractItemView`。
3. **NSIS 脚本必须 UTF-8 with BOM**，否则 `Bad text encoding`。
4. **.rc 文件中文需要 `#pragma code_page(65001)`**；`VERSIONINFO` 资源 ID 必须是 `1`。
5. **PowerShell 5.1 读无 BOM 的 .ps1 中文会乱码**（bump_version.ps1 已转 BOM）。
6. **QSaveFile 提交前必须关掉其它读句柄**（否则 Windows 报共享冲突）。
7. **相对铃声路径**要按 exams.json 目录解析，不能依赖工作目录。
8. **本机当前很慢**：新窗口首次显示可能要 5~6 秒，自动化测试要等够，
   否则会误判为“卡死”（旧 exe 同现象）。
9. 旧安装包的卸载器会在 TEMP 留下 `exams.json`，属设计行为。
10. 浅色/深色主题保持原平铺底色和原装饰；只有绿/黑/蓝三套走渐变 + 光雾 + 网格，
   避免主题化把原有两套也染成蓝/紫。

---

## 12. 已知遗留 / 待办

> 2026-11-28 整理：已解决的条目直接删掉，只留还没做完的。

**待人工验证（功能已实现，但没在真实交互桌面/真机跑过）**

- **安装包实装**：11-28 重打的 1.1.010 只做过 `makensis` 成功 + 体积比对，没有真装一次。
  建议装到一个空用户，确认 3 场示例考试可见、五个铃声能响（重点：铃声是相对路径，
  装在 `%LOCALAPPDATA%` 下要能按 `exams.json` 目录找到 `Sounds\`）、主题/暂停/延时入口正常。
- **静默安装与卸载**：`/S` 安装、卸载后的快捷方式清理、共存版的卸载键，本轮都没自动化验证。
- **投影验收**：1.1.005–1.1.010 只做过 `--screenshot` 离屏渲染，没在真实投影/教室大屏上看过。
  重点看深色主题白字是否发糊、绿/蓝主题的浅色底在低亮度投影上是否发灰。
- **网络授时长跑**：单次实测通过（baidu，偏差 <1.1 秒）。尚未在同一网络连续跑数小时，
  确认 30 分钟周期同步不会造成可见跳秒（当前用 5 秒线性追平，理论上不该跳）。
- **暂停/恢复**：只有离屏渲染。建议人工暂停 1 分钟再恢复，确认倒计时冻结/继续、无补跳，
  且 `exam_clock_qt.log` 里有暂停和恢复两条记录。
- **延时**：同上。人工 +1 分钟 → 撤销 → 重启各一次，确认 `saveExamEnd()` 真的写回
  `exams.json`、撤销后能恢复、延时后铃声按新 `end` 计算且不重响。
- **「更多铃声设置」窗口**：自动化点击在本机测试环境驱动不了（窗口层级/焦点问题），
  代码与截图都有，建议人工点一次确认试听/停用/浏览。
- **任务栏自动固定**：受 Win11 限制，只能 best-effort，失败会提示手动固定。

**已知限制**

- **Releases 附件名必须是 ASCII**：中文会被直接剥掉（`考试时钟_Setup_1.1.010.exe`
  上传后变成 `_Setup_1.1.010.exe`）。本地 `dist/` 保持中文名没问题，上传时改名即可。
- **Python 原型已移出仓库**：`exam_clock/` 只在本地保留（已写进 `.gitignore`），
  仓库只有 Qt 版。它停在早期原型，主题、暂停、延时、历史版本、网络授时都没有，
  别拿它当功能对照。
- **仓库体积 ~48 MB**：其中 32 MB 是 `Sounds/` 的 wav。以后再往里加音频要注意，
  超过 100 MB 单个文件 GitHub 会直接拒绝，届时得上 Git LFS。
- **示例考试日期**：安装包里的示例是 2026-06-07 三场，正式使用前要用编辑器改成真实安排。


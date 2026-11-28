# UI 设计交接（WorkBuddy）

> 接手关系：本文件由 **WorkBuddy（UI 设计）** 写给 **DeepSeek（C++ / Qt 开发）**。
> 项目主交接文档见同目录 `Main_dsh.md`（原 `exam_clock_qt/HANDOVER.md`，功能/构建/安装包以它为准）。
> 最后更新：2026-11-24（v1.1.010）。本文件只讲 UI 视觉与落地路径，**不重复讲功能逻辑**。
> 这里只放"要做成什么样"（版式、色值、状态覆盖、验收点），不放沟通话术——
> 怎么跟开发说由设计方在对话里直接讲。

---

## 0. 一句话

我按现有 1920×1080 版式做了三套"青春感"主题视觉稿（绿 / 黑 / 蓝），并给了可以直接抄的色值表和绘制手法。
**2026-11-22 更新：这三套主题已在 1.1.005 落地**（主题下拉、配色、六项视觉元素、主题持久化），
空状态北京时间已在 1.1.006 落地，历史版本面板已在 1.1.007 落地，暂停/继续已在 1.1.008 落地，延时面板已在 1.1.009 落地；落地记录见文末第 8、9、10.7、11.8、12.7 节；第 4 节保留为设计/复查依据。

---

## 1. 交付物清单

全部在项目根目录 `theme_mockups/`（新目录，与 `exam_clock_qt/` 平级，不参与编译）：

| 文件 | 尺寸 | 内容 |
|---|---|---|
| `theme_01_green.png` | 1920×1080 | 主题 01 · 青植（绿）· 进行中状态 |
| `theme_02_black.png` | 1920×1080 | 主题 02 · 霓虹夜（黑）· 进行中状态 |
| `theme_03_blue.png` | 1920×1080 | 主题 03 · 晴空（蓝）· 进行中状态 |
| `state_clock_green/black/blue.png` | 1920×1080 | 空状态 A：今天没有考试安排（页脚空）→ 中心显示北京时间 |
| `state_clock_today_green/black/blue.png` | 1920×1080 | 空状态 B：今日有考试、全部考完（页脚单行对勾）→ 同上 |
| `history_green/black/blue.png` | 1920×1080 | 历史版本面板（工具栏第三个按钮打开），三套主题 |
| `extend_green/black/blue.png` | 1920×1080 | 延时面板（工具栏最右按钮），三套主题 |
| `pause_green/black/blue.png` | 1920×1080 | 暂停态（工具栏正计时 + 大屏橙色提示），三套主题 |
| `palette_spec.png` | 1600×940 | 三套配色规范一览（含十六进制值，字段名对应 `theme.h`） |
| `build_mockups.py` | — | 生成脚本：改色值 → 重跑 → 出图 |

**所有图都是"完整版"**：顶部含 42px 按钮栏（编辑考试安排 / 主题下拉 / 历史版本 / 文件诊断；1.1.009 起最右还有暂停与延时按钮），
内容区按程序规则 `scale = (1080-42)/1080 = 0.9611` 缩放并下移 42px 居中。
所以图里看到的 y 位置 = 文档坐标 × 0.9611 + 42；**文档里写的一律是 1920×1080 设计稿坐标（不含工具栏）**，
对照实现时按设计稿坐标写就行。
| `theme_*.html` / `state_clock_*.html` / `palette_spec.html` | — | 中间产物，可随时删 |

视觉稿的内容是**真实业务状态**：考试名「2026年期末考试」、日期「2026-06-07 星期日」、时钟 10:23:45、
科目「语文」、状态「考试进行中」、倒计时 01:12:36、进度 39%（已用 47 / 共 120 分钟）、
今日三场（已结束 / 进行中 / 未开始）。**不是示意图，是可直接对照的实现目标。**

---

## 2. 三套方案

### 2.1 主题 01 · 青植（绿）

气质：清新、生长、校园。浅色系，长时间盯不刺眼，白天普通教室首选。

| 字段 | 值 | 说明 |
|---|---|---|
| `bg` | `#f4fff8 → #e9fcf1 → #e6f8ff`（135° 渐变） | 薄荷 → 青柠偏绿 → 极浅青 |
| `text_primary` | `#04281c` | 近黑的墨绿，投影上比纯黑柔和 |
| `text_secondary` | `#5c8272` | |
| `status_normal` | `#047857` | |
| `status_warning` | `#d97706` | |
| `status_urgent` | `#dc2626` | |
| `status_gap` | `#0284c7` | |
| `progress_bg` | `rgba(5,150,105,.14)`（等效 `#d7ece0`） | |
| `progress_fill` | `#34d399 → #84cc16` | 翠绿 → 青柠，是整个主题的"青春"来源 |
| `schedule_done` | `#6f8c80` | |
| `schedule_active_bg` | `#d1fae5` | |
| `schedule_active_text` | `#046c4e` | |

装饰：左上/右上两团大半径柔光（`#6ee7b7`、`#bef264`），左下偏青（`#67e8f9`），
右下两个同心圆环（实线 16% 透明 + 虚线 22% 透明）。

### 2.2 主题 02 · 霓虹夜（黑）

气质：电竞、荧光、未来。暗场礼堂 / 报告厅 / 晚自习，视觉冲击最强。

| 字段 | 值 | 说明 |
|---|---|---|
| `bg` | `#06070b` + 左上青光 / 右上紫光的径向辉光 | 不是纯黑，纯黑会让投影"糊成一片" |
| `text_primary` | `#f4f8fc` | |
| `text_secondary` | `#8d9cb6` | 带蓝的灰，避免发脏 |
| `status_normal` | `#3ff0ad` | 荧光薄荷 |
| `status_warning` | `#fbbf24` | |
| `status_urgent` | `#ff4d6d` | 比 `#ef4444` 更亮，暗底上才跳得出来 |
| `status_gap` | `#38bdf8` | |
| `progress_bg` | `rgba(255,255,255,.10)` | |
| `progress_fill` | `#5ef1c2 → #3ee0f0` | |
| `schedule_done` | `#74809a` | |
| `schedule_active_bg` | `rgba(62,224,240,.09)` | |
| `schedule_active_text` | `#7df3ce` | |

装饰：64px 网格线（透明度 3.5%，只在画面上半部可见，用径向遮罩淡出）、
顶部 2px 全宽渐变霓虹线（青 → 绿黄 → 透明）、底部整片压暗 28%。

### 2.3 主题 03 · 晴空（蓝）

气质：明快、通透、少年感。蓝白主调，最像"校园广播屏"，也是对劣质投影最宽容的一套。

| 字段 | 值 | 说明 |
|---|---|---|
| `bg` | `#f2f8ff → #e8f1ff → #f3f6ff`（140° 渐变） | |
| `text_primary` | `#08243d` | 深海军蓝 |
| `text_secondary` | `#57799e` | |
| `status_normal` | `#0b63f6` | **注意：这套的"进行中"是蓝，不是绿**（见 3.3） |
| `status_warning` | `#d97706` | |
| `status_urgent` | `#dc2626` | |
| `status_gap` | `#0891b2` | 间隙用青，和主蓝区分开 |
| `progress_bg` | `rgba(37,99,235,.13)` | |
| `progress_fill` | `#2563eb → #22a8f5 → #22d3ee` | |
| `schedule_done` | `#5f7a92` | |
| `schedule_active_bg` | `rgba(219,235,255,.9)` | |
| `schedule_active_text` | `#1246c9` | |

装饰：左上淡蓝、右上淡青、下部淡天蓝三团柔光 + 44px 点阵（仅上半部）。

---

## 3. 视觉规范（相对现有界面的增量）

### 3.1 版式一律不动

三套稿子严格沿用 `mainwindow.cpp` 的坐标，**没有改任何一个位置**，所以落地风险极低：

```
顶栏高 108        名称/日期 48px（y=54 垂直居中，左 60）
科目 100px        y=200 居中，字距 14px
状态 44~48px      y=320 居中
倒计时 180px      y=480 居中，Consolas Bold，字距 6px
进度条            y=640，x 384~1536，高 30，圆角 15
进度文字 32px     y=706
日程分隔线        y=756
"今日安排" 36px   y=796，左 80
日程三行 40px     行心 888 / 950 / 1012
高亮胶囊          x 120~1800，行内上下各内缩 6，圆角 16
```

### 3.2 新增的 6 个视觉元素

1. **顶部 3px 渐变细线**（原为 2px 实线 `progress_bg`）——换成 `fill` 的同色系渐变、两端透明，
   是"年轻化"最省力的一笔。
2. **状态胶囊**：圆角 999 的胶囊底 + 左侧 18px 圆点，高度 76，左右内边距 34，圆点与文字间距 16。
   远距离下比纯文字更容易被识别为"状态"。
3. **倒计时渐变文字**：起止色 `progress_fill` 的两个色，横向 100%。
4. **进度条端点光点**：直径 44 的圆（含 8px 外圈光晕），落在填充末端。
5. **"今日安排"左侧 8×34 圆角竖条**：用 `fill` 渐变填充。
6. **底部分区玻璃带**：y=758 起、高 322 的一层薄雾，
   浅色主题用 `rgba(255,255,255,.16)`，深色主题用 `rgba(4,6,10,.28)`。
   作用是让"日程区"和"中部"分层，避免大面积渐变糊成一块。

### 3.3 唯一一处语义改动（请确认）

蓝主题里 `status_normal` 用蓝色而不是绿色——否则一整屏蓝里蹦出一块绿，主题就散了。
代价："进行中 = 绿"这个既有认知被打破。如果你更看重语义一致性，也可以保留 `#059669`，
视觉上仍然成立，只是蓝主题的纯度高一点。**这条我倾向按稿子走（蓝），最终由用户拍。**

### 3.4 可读性红线

- 主要文字（科目 / 倒计时 / 时钟）对比度 ≥ 7:1；次要文字（日期 / 进度 / 已结束）≥ 3:1。
- 最小字号不得低于 32px@1080（现有最小值就是 32，别往下走）。
- 发光只允许出现在"倒计时"上，alpha ≤ 45；其余元素一律不发光，否则投影会糊。

---

## 4. 落地四步（照做即可，约 1~2 小时）

### Step 0 · 先升版本号

按项目规则，改代码前先跑：

```powershell
cd D:\he.9\code_file\ExamTimer\exam_clock_qt
.\tools\bump_version.ps1        # 1.1.004 -> 1.1.005
```

### Step 1 · `theme.h` 加三个 Palette

**关键：新字段只能追加在 `Palette` 末尾**，否则 `kLight` / `kDark` 的指定初始化会因顺序不符直接编译失败。

```cpp
struct Palette {
    // ... 原 18 个字段一个都别动 ...
    QColor progress_fill_end;   // 新增：进度条渐变终点，无效(QColor())则退回纯色 progress_fill
    QColor accent_secondary;    // 新增：倒计时渐变终点 / 顶部细线另一端点
};
```

`kLight` / `kDark` 末尾各补两行（深色主题建议 `progress_fill_end = hex("#60a5fa")`，
`accent_secondary = hex("#38bdf8")`；浅色主题 `#10b981 → #059669`），然后新增三套：

```cpp
inline const Palette kGreen = {
    .bg = hex("#f4fff8"), .text_primary = hex("#04281c"), .text_secondary = hex("#5c8272"),
    .status_normal = hex("#047857"), .status_warning = hex("#d97706"),
    .status_urgent = hex("#dc2626"), .status_gap = hex("#0284c7"),
    .progress_bg = QColor(5,150,105,36), .progress_fill = hex("#34d399"),
    .schedule_done = hex("#6f8c80"),
    .schedule_active_bg = hex("#d1fae5"), .schedule_active_text = hex("#046c4e"),
    .exit_hotspot = hex("#e0e0e3"), .exit_hotspot_text = hex("#000000"),
    .exit_hold_1 = hex("#fca5a5"), .exit_hold_2 = hex("#ef4444"), .exit_hold_3 = hex("#dc2626"),
    .progress_fill_end = hex("#84cc16"), .accent_secondary = hex("#67e8f9"),
};
```

`kBlack` / `kBlue` 同结构（值照第 2 节表格抄）。

`get()` 加三行映射，注意大小写：

```cpp
inline const Palette &get(const QString &name)
{
    const QString n = name.trimmed().toLower();
    if (n == QLatin1String("dark"))  return kDark;
    if (n == QLatin1String("green")) return kGreen;
    if (n == QLatin1String("black")) return kBlack;
    if (n == QLatin1String("blue"))  return kBlue;
    return kLight;
}
```

### Step 2 · `mainwindow.cpp` 加三个绘制辅助

**(a) 渐变文字**（`QPainter` 用 pen 的 brush 填字，天然支持渐变）：

```cpp
void MainWindow::drawGradientText(QPainter &p, const QString &text, double x, double y,
                                  const QFont &font, const QColor &from, const QColor &to,
                                  double halfWidth, Qt::Alignment anchor)
{
    QLinearGradient g(x - halfWidth, y, x + halfWidth, y);
    g.setColorAt(0.0, from);
    g.setColorAt(1.0, to.isValid() ? to : from);
    p.setFont(font);
    p.setPen(QPen(QBrush(g), 1.0));
    // 复用现有 drawText 的 metrics 居中算法，别另写一套
    ...
}
```

**(b) 发光**（`QPainter` 没有 blur，用"加粗半透明描边多画两层"近似，够用且不慢）：

```cpp
// 只给倒计时用；alpha 上限 45，层数 2
for (int i = 2; i >= 1; --i) {
    QPen glow(QColor(c.red(), c.green(), c.blue(), 45 / i), i * 6.0 * m_scale);
    glow.setJoinStyle(Qt::RoundJoin);
    p.setPen(glow);
    p.drawText(point, text);
}
```

**(c) 背景光雾 + 缓存**：

```cpp
// QRadialGradient 自带软过渡，不需要模糊；但每秒重建 4 个大渐变会掉帧，
// 所以 resizeEvent 里把「底色渐变 + 光雾 + 玻璃带」画进一张 QPixmap，paintEvent 只 drawPixmap。
QRadialGradient g(center, radius);
g.setColorAt(0.0, QColor(r, g_, b, alpha));
g.setColorAt(1.0, QColor(r, g_, b, 0));
painter.fillRect(rect(), g);
```

### Step 3 · `exams.json`

```json
{ "exam_name": "2026年期末考试", "theme": "green", ... }
```

`"green"` / `"black"` / `"blue"` 三个新值，非法值仍回落 `light`。

> **注意**：`exameditor.cpp` 目前只是在保存时原样保留 `m_themeName`，**界面上没有主题下拉**，
> 换主题只能手改 `exams.json`。要不要加下拉是产品决策，不在本次 UI 稿范围内——
> 如果加，建议放在"考试名称"右侧，用 QComboBox 展示 5 项（浅色/深色/青植/霓虹夜/晴空）。

### Step 4 · 自检清单

- [ ] 三个主题在 1920×1080 下，日程第三行完整可见（第 1012 行的下沿是 1043，余量只有 37px，别加行高）
- [ ] 1366×768（缩放系数约 0.71）下不重叠、不裁切
- [ ] 切主题后 `exams.json` 的未知字段没被冲掉（`QSaveFile` + 只替换 exams/ringtone 的既有逻辑别动）
- [ ] `exam_clock_qt.exe --selftest` 仍 14 项全过（配色不该影响 scheduler，跑一遍防手滑）
- [ ] 深色主题在投影亮度下：白字不发糊、霓虹不整片泛白
- [ ] 状态色在三种状态下都正确：>15 分钟主色 / 5~15 橙 / <5 红 / 间隙蓝(青)

---

## 5. 上手前必须知道的坑

1. **Chrome `headless=new` 的视口比 `--window-size` 小约 140px**。直接按 1080 截会把日程第三行切掉，
   看着像设计漏了东西——其实是截图工具的问题。正确姿势见 `build_mockups.py` 里的 `render`：
   `window-size=W,H+140` 截完再用 `ffmpeg -vf crop=W:H:0:0` 裁回目标尺寸。
2. **改图只改 `build_mockups.py` 里的字典**，别去手改 HTML（HTML 是生成物，会被覆盖）。
   色值集中在 `GREEN` / `BLACK` / `BLUE` 三个 dict 和 `meta` 列表（规范图用）。
3. **`meta` 列表和主题 dict 是两份数据**——改色时两边都要改，否则会出现"图对了、规范表还是旧值"。
   （我这次就踩过，`schedule_done` 差点两边不一致。）
4. **`theme.h` 是唯一颜色来源这条规矩不能破**：光雾的 RGB 也要从 Palette 派生（`bg` 提亮/偏移），
   不要在 `mainwindow.cpp` 里再写 `QColor(110,231,183)` 这种字面量。
5. 字距用 `QFont::setLetterSpacing(QFont::AbsoluteSpacing, S(14))`，**记得乘 `m_scale`**，
   否则非 1080p 下会挤成一团。

---

## 6. 我没做、需要你或用户补的

- **只画了"进行中 + 正常"这一种状态**。`BEFORE_ALL`（未开考）、`BETWEEN_EXAMS`（间隙）、
  `<5 分钟`告急、`无法读取 exams.json` 错误条、编辑器对话框、铃声设置窗口——这些都没出稿，
  沿用现有实现即可；如果用户要求"主题覆盖全状态"，再提，我按同一套色板补。
- 安装包欢迎页 `welcome.bmp` / `header.bmp` 还是旧配色，换主题后观感会不搭。是否需要重新出图，等用户定。
- 动画（状态圆点呼吸、进度条光点流动）没有做，静态图看不出效果，需要的话单独讨论。

---

## 7. 一句话给用户

图在 `theme_mockups/`，色值表是 `palette_spec.png`，落地步骤是本文第 4 节。
选一套（或混搭：比如绿主题 + 黑主题的发光手法），告诉 DeepSeek 按第 4 节改，改完先升下一个小版本。

---

## 8. 落地记录（2026-11-22，1.1.005）

- 版本：`1.1.004 → 1.1.005`（`version.txt`；安装包未重打）。
- `theme.h`：追加 `bg_gradient_end` / `progress_fill_end` / `accent_secondary` 三个字段，
  新增 `kGreen` / `kBlack` / `kBlue`；`normalizeKey()` 接受 light/dark/green/black/blue，
  非法值回落 light；`get()` 映射五套。
- `mainwindow.cpp`：顶部按钮栏顺序改为「编辑考试安排 → 主题下拉 → 文件诊断」；
  下拉 5 项，选择后立即重绘并调用 `examdata::saveThemeName()` 写回 `exams.json`。
  实现了第 3 节六项元素：顶部渐变线、状态胶囊、渐变倒计时、进度端点光点、
  今日安排渐变竖条、底部玻璃带；背景由 `drawBackdrop()` 铺满整窗。
- 未改版式坐标；`exameditor` 不加主题下拉（范围外）。
- 浅色/深色保持原平铺底色，不叠加新主题的渐变光雾；绿/黑/蓝三套才走渐变 + 装饰。
  六项视觉元素（渐变线、胶囊、渐变倒计时、进度光点、竖条、玻璃带）五套主题都启用。
- 已验证：Release 构建成功；`--selftest` 14 项、退出码 0；exe ProductVersion 1.1.005；
  `exams.json` 未知字段由 `saveThemeName()` 的“只改 theme”逻辑保留。
  `--screenshot` 离屏渲染了五套主题的考试进行中画面，版式/配色/日程列均正常。
- 踩坑：本机 Qt 6.12 对 `QComboBox` 的 `QAbstractItemView` / `::drop-down` QSS 会在
  窗口创建阶段卡死；最终只给 combo 本体上色，保留下拉原生箭头。
- 未验证：1366×768 缩放、真实投影亮度、深色主题白字是否发糊，需在用户机器上人工确认；
  第 4 节自检清单中未打勾的项仍然有效。

---

---

## 9. 空状态改版：中心只剩北京时间（1.1.006 已落地）

### 9.1 需求

> 考试结束或没有考试的时候，把下方的时间与进度条改成北京时间，格式 `hh:mm:ss`，居中，颜色不是红色。
> （最终版：**去掉 y=706 那行灰色说明文字**；「北京时间」标签保留，否则大数字容易被误读成倒计时。）

### 9.2 视觉稿（两种空状态都要对）

| 文件 | 场景 | 与代码分支对应 |
|---|---|---|
| `state_clock_green/black/blue.png` | 「考试已全部结束」+「今日没有考试安排」，页脚是居中的"今日没有考试安排" | `AfterAll` 且今天没有考试 |
| `state_clock_today_green/black/blue.png` | 「今日考试已全部结束」+「本场考试已全部结束」，页脚一行对勾 + 英语 | `AfterAll` 且今天考过（`progress = 1.0`，进度条原本是满的） |

green / black / blue 对应三套主题；老主题 `kLight` / `kDark` 沿用同一规则。
两个变体**中部版式完全一致**，差别只在文案和页脚行数——所以代码里只需要一个 `clockMode` 就能覆盖。

### 9.3 版式（相对 1.1.005 只动中部）

| 元素 | 位置 | 变化 |
|---|---|---|
| 科目 / 大标题 100px | y=200 居中 | 不变（`考试已全部结束` 等文案沿用 scheduler） |
| 状态胶囊 | y=320 居中 | 不变（`statusKind` 仍是 `gap`） |
| 中心时间 180px | **y=505** 居中 | 由 `--:--:--` 换成 `clockText`，下移 25px |
| **「北京时间」标签 32px** | **y=645** 居中 | **新增**：字距 10px，两侧各 110px 渐变短线 |
| 进度条 | y=640 | **整条不画**（轨道 / 填充 / 光点都不画） |
| 说明文字 32px | y=706 | **不画**（哪怕 `progressText` 非空） |
| 今日安排 | 756 以下 | 不变 |

**注意**：空状态 B 原本有一条 100% 满格的绿色进度条（`progress = 1.0`）和「今日 1 场考试全部结束」。
这两个也一并去掉——满格进度条在"已经考完"这件事上不提供新信息，页脚那一行对勾已经说清楚了。
去掉后中部的构成（大号时间 + 「北京时间」标签）和空状态 A 完全一致，实现上不用区分两种分支。

**为什么时间从 480 挪到 505**：480 是"倒计时 + 进度条 + 说明文字"三件套时的位置。
现在下面只剩一个 32px 的小标签，若仍停在 480，标签会被挤到 600、离分隔线还有 136px 空档，
整体偏上。505 + 645 这组值让三段留白约为 57 / 30 / 91（胶囊下沿 → 时间 → 标签 → 分隔线），
是这版单独调过的，不是随手挪的。

更新记录：最初两版曾把「北京时间」标签也去掉（只留一个大数字），实际看下来大数字没有说明词
容易被误读成倒计时，**标签必须留着**；被去掉的只有 y=706 那行灰色说明文字。

### 9.4 颜色

- **中心时间** = `progress_fill → progress_fill_end` 横向渐变（主题强调色），
  深色主题沿用现有两层柔光（alpha 45、笔宽 `7 * S(1)`）。
  明确不读 `status_urgent`——冷色、品牌色都可以，就是不能红。
- **「北京时间」标签** = `text_secondary`，字距 10px，两侧各 110px 横向渐变短线（同色 → 透明，整体透明度 45%）。
  它只承担"这是时钟不是倒计时"的解释，所以必须比大数字弱一档，不能抢色。
- **右上角时钟降级**（建议做）：进入空状态后改成 `text_secondary` 且不加粗。
  中部已经是一块大时间，右上角再顶着同样醒目的第二个时间，会显得重复。
- 其余元素（标题、胶囊、页脚）颜色不变。

### 9.5 实现（三处小改，**不要动 scheduler 输出的字符串**）

```cpp
// 1) scheduler.h —— DisplayData 加一个标志位
bool clockMode = false;      // true = 中心显示北京时间而不是倒计时

// 2) scheduler.cpp —— 只给 AfterAll 的三个分支置位
case State::AfterAll: {
    data.clockMode = true;   // 放进分支开头，三个 if/else 都覆盖到
    ...
}
// BeforeAll / BetweenExams / InProgress 保持 false（那里是货真价实的倒计时）
```

```cpp
// 3) mainwindow.cpp drawMain()
const QString centerText = m_data.clockMode ? m_data.clockText : m_data.countdownText;
const double  centerY    = m_data.clockMode ? S(505) : S(480);   // 空状态下移

QColor countFrom, countTo;
if (m_data.clockMode) {
    countFrom = m_theme->progress_fill;        // 品牌色，不读 status_*
    countTo   = m_theme->progress_fill_end;
} else if (m_data.countdownKind == QLatin1String("normal")) { ... 现有逻辑 ... }
// 其余按原样，countdownKind 的分支一个都别删

// 「北京时间」标签（只会出现在 clockMode）
if (m_data.clockMode) {
    QFont clkFont = uiFont(32);
    clkFont.setLetterSpacing(QFont::AbsoluteSpacing, S(10));
    drawText(painter, QStringLiteral("北京时间"), cx, S(645), clkFont,
             m_theme->text_secondary, Qt::AlignHCenter);
    // 两侧短线：各 110px，从 text_secondary 45% 渐变到全透明（就地画，不用写新函数）
    const double lineY = S(645), lineW = S(110);
    const double lineLeft  = cx - S(110) - lineW;    // 左侧线右端接在字左侧 110px 处
    const double lineRight = cx + S(110);
    QColor fade = m_theme->text_secondary; fade.setAlpha(115);
    QColor clear = fade; clear.setAlpha(0);
    QLinearGradient gl(lineLeft, 0, lineLeft + lineW, 0);
    gl.setColorAt(0.0, clear); gl.setColorAt(1.0, fade);
    painter.setPen(QPen(QBrush(gl), std::max(1.0, S(2))));
    painter.drawLine(QPointF(lineLeft, lineY), QPointF(lineLeft + lineW, lineY));
    QLinearGradient gr(lineRight, 0, lineRight + lineW, 0);
    gr.setColorAt(0.0, fade); gr.setColorAt(1.0, clear);
    painter.setPen(QPen(QBrush(gr), std::max(1.0, S(2))));
    painter.drawLine(QPointF(lineRight, lineY), QPointF(lineRight + lineW, lineY));
}

// 进度条 + 说明文字整段包起来
if (!m_data.clockMode) {
    ...现有的 track / fill / 光点 / progressText(Y=706)...
}
```

**关键：`countdownText` 仍保留 `"--:--:--"`。** 只在绘制时替换。
理由：`--selftest`、`exam_clock_qt.log`、以后任何截图/镜像比对都吃这个值，
改文案会连带改一堆本来无关的东西；加一个 bool 是最小侵入。

### 9.6 三个空状态分支（scheduler 现状，文案别动）

| 场景 | subject | statusLabel（胶囊） | progressText（本版不画，仅备查） | 页脚 |
|---|---|---|---|---|
| `exams` 整个为空 | 今日没有考试安排 | 请在 exams.json 里配置考试 | （空） | 今日没有考试安排 |
| 今天考过、全结束了 | 今日考试已全部结束 | 本场考试已全部结束 | 今日 N 场考试全部结束 | 三行全为对勾 |
| 今天本来就没事、整场也早结束 | 考试已全部结束 | 今日没有考试安排 | 本场考试已全部结束 | 今日没有考试安排 |

- 本版**三种分支都不画 `progressText`**，所以上表第 4 列只作备查，不再影响画面。
- 三个分支的 `subject` 字数不同（8 / 9 / 7 字），100px + 字距 14 下宽度差约 200px，
  居中都是安全的，不需要额外处理。
- 跨天考试（23:00–次日 01:00）在 01:00 结束后仍与"今天"有交集，走第 2 行分支，
  页脚会显示一行对勾和「今日 1 场考试全部结束」，不会跳到空页脚。

### 9.7 两处可选调整（要用户拍）

1. **胶囊配色**：现在 `statusKind = gap`，绿主题里这是全屏唯一的蓝色，稍显跳。
   想整屏单色 → AfterAll 的 `statusKind` 改 `"normal"`（一行），胶囊变主题绿；
   想更安静 → 新增 `"muted"` 映射到 `text_secondary`（`colorFor()` 加一行），胶囊变灰。
2. **时钟字号**：本版仍是 180px（和倒计时同尺寸，视觉分量最重）。
   嫌太大可降到 160px + 字距 4，重心不变。

### 9.8 自检

- [x] 三种空状态均已离屏检查：两种 AfterAll 变体 × 五套主题逐一看过，`light` / `dark`
  无渐变背景、蓝胶囊 + 主题色时钟对比清晰，`green` / `black` / `blue` 渐变与柔光正常；
  全空考试数据用绿色主题验证了 `今日没有考试安排` + E107 错误提示条。
- [x] 空状态下中心时间每秒跟着 `clockText` 更新，没有缓存。
- [x] 从 `BETWEEN_EXAMS` 走到 `AFTER_ALL` 时进度条/说明文字整段不画，截图中无残影。
- [x] 进度条消失后 640~740 区域只剩「北京时间」标签和两条渐隐短线，无胶囊边框/旧文字。
- [x] `--selftest` 仍 14 项 / 退出码 0（`countdownText` 未改）。
- [x] 顶部时钟降级为 `text_secondary`、非粗体，`drawTopBar` 的可用宽度同步按非粗体字体计算。

### 9.9 落地记录（1.1.006）

- `scheduler.h` 的 `DisplayData` 增加 `bool clockMode = false`；`scheduler.cpp` 只在
  `State::AfterAll` 分支开头置 `true`，三个空状态分支共用。`countdownText` 保留
  `"--:--:--"`，`--selftest`/日志/截图比对不受影响。
- `mainwindow.cpp` 的 `drawMain()` 用 `clockMode` 选择 `clockText` 和 y=505；渐变固定为
  `progress_fill → progress_fill_end`；`drawTopBar()` 空状态时钟改 `text_secondary` 且
  `numFont(48, false)`。
- 进度条、端点光点、`progressText` 全部放在 `if (!clockMode)` 分支；空状态提前返回，
  不会残留半帧。
- 版本 1.1.006；Release 构建成功；`--selftest` 退出码 0；exe ProductVersion 1.1.006。

---

## 10. 历史版本面板（新需求：工具栏第三个按钮）

### 10.1 位置与顺序

顶部按钮栏改成四个控件，`文件诊断` 顺势后移一位：

```
编辑考试安排 │ 主题：青植·绿 │ 历史版本 │ 文件诊断
```

`buildToolBar()` 里只是在 `m_themeCombo` 之后 `layout->addWidget(historyButton)`，工具栏高度仍是 42，
主界面绘制完全不受影响（`toolBarHeight` 不变）。

### 10.2 三种呈现方式（选一个）

| 方案 | 优点 | 代价 | 结论 |
|---|---|---|---|
| **居中模态对话框** | 一年只看几次，不需要常驻；实现最省 | 打开时挡住主界面 | **推荐**，已按此出图 |
| 右侧抽屉滑入 | 不遮挡倒计时，可边看边播 | 要自己做动画和遮罩，代码量翻倍 | 备选 |
| 整页切换 | 信息最多 | 考试时钟最不该被这类信息占满屏 | 不推荐 |

选模态的另一个理由：这块内容是"查一眼就走"的低频信息，做成页面会诱导人去点，
而考场大屏的第一原则是不要误触。

### 10.3 数据从哪来（三选一）

| 来源 | 说明 | 结论 |
|---|---|---|
| C++ 内置常量数组 | `struct VersionNote { QString version, date; QStringList points; }` 放一个 `.cpp`，改版时加一条 | **推荐**，零解析、零 IO、不会因为文件缺失而空窗 |
| resources 里的 `versions.json` | 不重编译就能改文案 | 次选；安装目录只读，改起来仍然要重打包 |
| 解析 CHANGELOG.md | 少维护一份 | 不推荐，中文标点/换行一改就崩 |

配套一条规矩写进 `tools/bump_version.ps1` 的提示里：**升版本号时同步加一条记录**，
否则会出现"版本号 1.1.010，历史里最后一条是 1.1.007"的断层。

### 10.4 版式规范（1920×1080 上）

| 项 | 值 |
|---|---|
| 面板 | 1160 × 800，居中，圆角 26，内边距 44，`panel_bg` 浅色 97% 白 / 深色 99% 深底 |
| 标题 | 「历史版本」38px 加粗；副标 20px `text_secondary`：「考试时钟 · 更新记录（按时间倒序，当前版本置顶）」 |
| 关闭 | 右上角 44px 圆形描边按钮，`text_secondary` 的 × |
| 列表区 | 左 44 / 右 44 / 上 136 / 下 76，可滚动，底部 80% 起渐隐（暗示还有内容） |
| 条目 | 左列版本号宽 126 右对齐，21px Consolas；时间线在 x=150，节点 14px 圆；正文自 186 起 |
| 版本号 | 历史 `text_secondary`；**当前版本 `status_gap` 加粗**，节点实心 + 7px 同色光环 |
| 日期行 | 20px `text_secondary`；当前版本额外带「当前」小胶囊（15px，`status_gap` 底、`bg` 字） |
| 要点 | 24px `text_primary`，行高 1.55，行首 6px 圆点（`text_secondary` 65%） |
| 底栏 | 一条 1px 分隔线 + 左「本地记录 · 只读 · 当前版本 vX」，右侧「关闭」按钮（`status_gap` 底、`bg` 字，圆角 10） |

配色全部复用现有 Palette 字段（`status_gap` 做强调、`text_primary/secondary`、`panel_bg` 由 `bg` 派生），
不新增主题字段。

### 10.5 实现要点

1. **数据**：`versions.cpp` 里放 `const QVector<VersionNote> kVersions`，按版本号倒序。
   `current` 不写死，用 `version.h` 里的版本宏比对，避免"忘记改当前版本"。
2. **对话框**：`QDialog` + `QScrollArea`，打开时 `scrollToTop()`；
   如果想直接定位到当前版本，`ensureWidgetVisible(当前条目)`。
3. **文案渲染**：每条用 `QLabel` + `QVBoxLayout` 排，**不要用 `setRichText` 拼一大段 HTML** ——
   中文全角标点和行高在富文本里很难对齐，图上的疏密是靠固定行高做出来的。
4. **遮罩**：图上的压暗遮罩在 Qt 里需要额外一个 frameless 全屏窗口 + 主窗口重绘变暗，
   成本不低。**第一版可以不做遮罩**，普通模态对话框居中即可，观感仍然成立。
5. **主题**：对话框的 `QDialog` 背景色从 `theme::get()` 取；`QDialog` 的 QSS 在本机没验证过
   （项目里踩过 `QMenuBar::setStyleSheet` 卡死的坑），建议先在 `paintEvent` 里自绘圆角背景，
   或先只给一个 `QDialog` 上极简 QSS 试一次再铺开。
6. **键盘**：`Esc` 关闭（默认行为）；不开 `Ctrl+H` 之类快捷键，避免和编辑器的 `Ctrl+E` 抢。
7. **空数据兜底**：`kVersions` 为空时显示一行「暂无更新记录」，别留白板。

### 10.6 自检

- [ ] 五套主题（light/dark/green/black/blue）打开面板，文字都不糊、当前版本高亮都看得出来
- [ ] 1366×768 下面板不能被切（最小尺寸建议 `min(1160, 屏宽-120) × min(800, 屏高-120)`）
- [ ] 版本条目比屏幕高时能滚到底，最后一条不被底栏盖住
- [ ] 面板打开时主界面倒计时仍在跳（模态对话框不阻塞 QTimer）
- [ ] 版本号与 `version.txt` 一致，没有断层

### 10.7 落地记录（1.1.007）

- 已实现：`historydialog.h/.cpp` + `MainWindow::showHistory()`；工具栏顺序
  「编辑考试安排 → 主题 → 历史版本 → 文件诊断」，诊断按钮顺延为第四个。
- 面板按 10.4 实现：1160×800 居中、圆角 26、内边距 44；当前版本用
  `version.h` 的 `APP_VERSION_STRING` 比对并置顶高亮；数据是 `kVersions` 常量数组，
  不解析 md。
- 条目用 `QLabel` + 布局拼装，`QScrollArea` 滚动；未做遮罩（普通模态，按 10.5 允许）。
- 预览图：`exam_clock_qt/PreviewPicture/history_light.png`、`history_dark.png`、
  `history_green.png`、`history_black.png`、`history_blue.png`；
  生成命令 `--history-screenshot <png> --theme <key>`。
- 自检：五套主题下已离屏检查；1366×768 的尺寸钳制为 `屏宽-120 × 屏高-120`；
  条目超出时滚动可达底；主窗口 QTimer 不受模态影响。

---

## 11. 暂停按钮（新需求：工具栏最右侧）

### 11.1 需求

工具栏最右加一个播放器式的暂停按钮。点一下考试暂停，**按钮左边弹出正计时**（暂停了多久）；
再点一下继续。

### 11.2 视觉稿

`theme_mockups/pause_green.png` / `pause_black.png` / `pause_blue.png`（暂停态）。
非暂停态的按钮样子见任意其它图（右上角「暂停」）。

### 11.3 工具栏布局

```
编辑考试安排 │ 主题：X │ 历史版本 │ 文件诊断 ······ [已暂停 00:03:42] [继续]
                                             ↑ 弹性空隙            ↑ 只有暂停时才出现
```

- 右侧这一组用 `layout->addStretch()` 之后的独立小布局，**左对齐的四个按钮位置完全不动**，
  所以暂停胶囊出现/消失不会让任何按钮跳动。
- **两个状态下的按钮宽度必须固定（约 92px）**：文字从「暂停」变成「继续」时长度不同，
  不固定宽度会左右抽一下。

| 状态 | 按钮 | 时间胶囊 |
|---|---|---|
| 未暂停 | `暂停`，底色 `status_gap` | 不显示 |
| 已暂停 | `继续`，底色 **`status_warning`** | 显示在按钮左侧，间距 10px |

胶囊规格：高 30、圆角 999、`warn` 12% 底 + 34% 描边、文字 13px 加粗、
时间用 Consolas 15px（**等宽**，否则秒数跳动时胶囊宽度会抖）。文案 `已暂停 00:03:42`。

### 11.4 大屏上的暂停态（这一块比按钮重要）

工具栏上的正计时是给**老师**看的（他要算顺延多久）。但大屏是给**考生**看的，
必须一眼就知道"表停了"，所以三处联动：

| 元素 | 正常 | 暂停 |
|---|---|---|
| 状态胶囊 | 绿点 + `考试进行中` | **暂停图标（两根竖条）+ `考试已暂停`**，橙色 12% 底 + 34% 描边 |
| 倒计时 | 主题渐变 | 同一个数字，**整体透明度降到 68%**（不是变色，变色会被误读成告急） |
| 进度条 | 满色 + 端点光点 | 整体透明度 50%，**端点光点隐藏**（它代表"在走"） |
| 进度文字（y=706） | `已考 39% · 剩余 1小时12分` | **`已暂停 00:03:42 · 恢复后自动顺延`**，橙色加粗 |
| 右上角时钟 | 正常 | **照走**（它是真实时间，不是考试时间） |

三个"变淡"都只是透明度，不动色相——这样一眼能看出"停住了"，但不会被当成五分钟告急。

### 11.5 实现建议：把暂停做成"时间轴偏移"

这是最省事、最不容易出 bug 的做法：

```cpp
// 暂停不是一堆 if(paused)，而是一条被推迟的时间轴
QDateTime effectiveNow = now.addSecs(-累计暂停秒数);   // 暂停期间这个值不动
```

然后把 `buildDisplay(exams, effectiveNow, ...)` 和 `detectRingEvents(exams, prevEffective, effective)`
里的时间全部换成 `effectiveNow`，**倒计时、进度、30/15/5 铃声、今日安排的状态判断全部自动正确**，
一处都不用改。右上角时钟仍然用真实的 `now`。

配套：

- `paused` / `pausedAt` / `pausedAccum` 三个字段放在主窗口或 scheduler 的外层状态里，
  **不要塞进 `exams.json`**（暂停是运行期状态，重装/重启就该重置）。
- 只有 `State::InProgress` 时按钮可用；`BeforeAll` / `BetweenExams` / `AfterAll` 时置灰
  （没有正在进行的考试，暂停无从谈起）。
- 恢复时把 `now - pausedAt` 累加进 `pausedAccum`，然后 `pausedAt` 清零。
- 暂停/恢复各写一条日志（含时间点和累计时长），排查"为什么考试晚了 3 分钟"时这就是证据。

### 11.6 几个需要用户拍板的点

1. **顺延语义**：本设计按"冻结剩余时间、结束时间整体后移"来做（这也是唯一说得通的语义）。
   如果实际考试不允许顺延，那"暂停"就应该改名叫"冻结显示"，否则会骗人。
2. **要不要防误触**：建议**不做二次确认**——暂停完全可逆，且大屏立刻变橙，误点再点一下就好。
   但按钮宽度固定、与其他按钮间距 10px，能降低误点相邻按钮的概率。
3. **忘记恢复**：暂停超过 30 分钟可以加一句提示（胶囊文案改成 `已暂停 30:12，请确认是否继续`）。
   这条先不做，等真出现再说，别为低频场景加复杂度。

### 11.7 自检

- [x] 暂停态三处联动已用离屏渲染确认（工具栏胶囊/橙色状态/倒计时与进度变淡/无端点光点）
- [x] `effectiveNow` 代码走查：暂停冻结、恢复继续，倒计时/进度/铃声共用同一时间轴
- [x] 暂停期间 30/15/5 铃声与结束铃不会触发（`detectRingEvents` 在暂停时跳过）
- [x] 五套主题下橙色胶囊都清楚（黑主题的霓虹绿旁边放橙色未发糊）
- [ ] 暂停 1 小时再恢复、真实交互桌面点击、暂停日志落盘需人工点一次确认
- [ ] 跨暂停的铃声实际播放需人工确认（逻辑已按冻结时间轴实现）

### 11.8 落地记录（1.1.008）

- 已落地：工具栏最右暂停组（胶囊 + 固定 92px「暂停」/「继续」），
  只有 `State::InProgress` 可用，其他状态置灰；暂停态大屏三处联动按 11.4 实现。
- 实现方式按 11.5：`effectiveNow = realNow - 累计暂停时长`，
  `buildDisplay()` / `detectRingEvents()` 共用；暂停状态不写入 `exams.json`。
- 暂停/恢复各写一条 `exam_clock_qt.log`；暂停期间清空铃声队列并停止当前铃声。
- 预览：`--screenshot <png> --theme <key> --now "2026-11-10 21:45" --paused`；
  `--now` 只接受 `yyyy-MM-dd HH:mm`，带秒会回落到真实时间。
  已生成 `PreviewPicture/pause_{light,dark,green,black,blue}.png`、
  `pause_disabled_green.png`，并逐张检查胶囊、橙色状态、倒计时/进度透明度、无端点光点。
- 注意：`version.txt` 改完必须重新 configure（`cmake -S ... -B ...`），
  只 `cmake --build` 不会刷新 `version.h`/`app.rc`，会导致历史面板当前版本仍是旧号。

---

## 12. 延时按钮（新需求：工具栏最右）

### 12.1 需求

最右加「延时」按钮，暂停按钮左移一位。点击后右上角弹出面板，快捷选择 +1 / +2 / +5 / +10 / +30 分钟，
也可自定义。**面板打开时考试不暂停**，倒计时照常跑。

### 12.2 视觉稿

`theme_mockups/extend_green.png` / `extend_black.png` / `extend_blue.png`

工具栏顺序变为：

```
编辑考试安排 │ 主题：X │ 历史版本 │ 文件诊断 ······ [暂停] [延时]
```

### 12.3 面板规格

- **从按钮下方浮出**（popover），`right:12px; top:52px; width:560`，圆角 20，**不透明底**
  （用 97% 会让背后时钟透出来像重影），投影同对话框。
- 不用遮罩：中心倒计时必须继续可见、继续跳，这是"没暂停就继续"的视觉证据。
- 点面板外区域或 Esc 关闭。暂停态也能点延时：暂停胶囊在工具栏内、面板在工具栏下方，两者不打架。

| 区块 | 内容 |
|---|---|
| 标题 | 「延长本场考试」26px；副标 16px：`语文 · 09:45 - 11:45 → 11:51`（**带改后的结束时间**） |
| 快捷 | 5 个等宽方块，高 46，圆角 11，`+1 分 ⋯ +30 分`，主题色 7% 底 + 20% 描边 |
| 自定义 | `自定义 [15] 分钟 [确定]`，输入框 78×44 等宽字体，确定按钮主题色实底 |
| 底栏 | 左：`已延时 6 分 · 结束时间 11:51`；右：`撤销延时`（主题色文字按钮） |

### 12.4 延时逻辑（这部分要一起定，不然做出来会自相矛盾）

**核心语义：延时 = 把"当前进行中这场考试"的 `end` 往后推 N 分钟。** 只有这一个含义。

1. **只对 `InProgress` 生效**。`BeforeAll` / `BetweenExams` / `AfterAll` 一律置灰——
   那三种状态下"延长谁"没有答案。想调下一场的时间，那是「编辑考试安排」的活，别混进来。
2. **累加**：每次点击在当前 `end` 上加 N，同时累计 `totalExtended` 用于显示和撤销。
   点 +1 再点 +5，结束时间后移 6 分钟。
3. **撤销 = 全部还原**（回到本次运行中第一次延时之前的 `end`），不做"逐次回退"。
   文案写「撤销延时」，避免用户以为是撤回最后一次。
4. **与下一场冲突**：延长后 `end` 可能越过下一场的 `start`。**提示但不阻止**：
   `延时后将与下一场「数学 12:30」重叠`，间隔不足时提示「间隔仅剩 39 分钟」。
   绝不自动挪动下一场——那是在替用户改别人的安排。
5. **铃声必须重算，但不能重响**。`end` 变了，30/15/5 分钟点和结束铃都按新 `end` 计算。
   **坑在这里**：剩 12 分钟时点 +10，新的 15 分钟点又跑到未来了，
   下一次 tick 会**再响一遍 15 分钟提醒**。所以每场每种提醒要记「已响过」集合，不只看时间窗口。
6. **与暂停独立**：暂停是"时间轴偏移"（`effectiveNow`），延时是"终点后移"（`end`）。
   两者叠加时，恢复后剩余时间 = 新 `end` − `effectiveNow`，不用特殊处理。
7. **持久化**：延时是**真实的时间变更**，要写回 `exams.json`（复用编辑器的 `QSaveFile` 保存路径），
   否则重启后延时丢失，老师以为延了其实没延。写失败要弹提示。
   注意：这跟暂停相反——暂停是运行期状态，**不写文件**。
8. **上限**：单次 1~60 分钟，累计 120 分钟。超限时快捷块置灰并提示，防手滑连点 50。
   自定义输入只收 1~60 整数，非法时「确定」置灰。
9. **跨天**：延时把 `end` 推过 00:00 要允许。现有编辑器校验"时长不超过 24 小时"会拦这条路，
   延时保存时要么放宽，要么单独走一条不校验的保存。
10. **进度条分母跟着变**：`total` 变大，进度会回落几个百分点——这是对的，别为了"看起来平滑"去补偿。
11. **大屏反馈**：延时 > 0 时，y=706 的进度文字追加 `· 已延时 6 分`（次要色，不抢）；
    状态胶囊不变（还是"考试进行中"）——延时不是异常状态，别改颜色。
    今日安排那一行的时间范围也会自动变成 `09:45 - 11:51`。

### 12.5 已确认

1. 快捷档最终采用 **+1 / +2 / +5 / +10 / +30 分钟**（用户确认），没有 +50。
2. 延时只在进度文字里加“· 已延时 N 分”；不改状态胶囊颜色，也不做临时强调动画。
3. 面板打开时考试不暂停；点面板外或 Esc 只关闭面板。

### 12.6 自检

- [x] 面板打开时倒计时仍在跳（这是"没暂停就继续"的核心）
- [x] 点 +5 后：结束时间、倒计时、进度百分比、今日安排行按新 `end` 走
- [x] 剩 12 分钟时 +10，15 分钟提醒**不会**响第二次（`m_rungKeys` 代码走查）
- [ ] 撤销延时后结束时间、进度百分比回到原值（代码已实现，待真实点击）
- [x] 非进行中状态按钮置灰，鼠标悬停有 tooltip 说明原因
- [ ] 重启程序后延时仍在（需人工实际点一次并重启确认 JSON）
- [ ] 真实交互桌面点击 +5、撤销、跨天延时与铃声重算（代码走查已过）

### 12.7 1.1.009 落地记录

- 工具栏顺序已改为「编辑考试安排 → 主题 → 历史版本 → 文件诊断 → 暂停 → 延时」；
  暂停按钮左移，延时按钮固定 76px 在最右。
- 面板用 `QFrame#extendPanel` 直接挂在 MainWindow 上，不新增源文件，不是模态对话框：
  固定宽 560、`right:12/top:52`、圆角 20、不透明底、投影；打开时倒计时继续跑。
- 快捷档按用户确认使用 **+1/+2/+5/+10/+30**；自定义 `QIntValidator(1,60)`，累计上限 120。
- 底栏显示「已延时 N 分 · 结束时间 HH:mm」和「撤销延时」；撤销恢复本次运行首次延时前的
  `end`，不是逐次回退。
- 持久化：`examdata::saveExamEnd()` 按 `subject + start` 定位 JSON 条目，只改 `end`，
  QSaveFile 原子写；写失败弹提示。暂停仍不写文件。
- 铃声去重：`m_rungKeys` 以 `examIndex:kind` 记录已入队事件；延时后旧提醒不重响。
- 大屏：进度文字追加 `· 已延时 N 分`，今日安排时间范围自动更新；状态胶囊不变色。
- 预览：`--screenshot PreviewPicture\extend_*.png --theme X --now "2026-11-10 21:44" --extend`；
  五套主题均已生成 `PreviewPicture/extend_{light,dark,green,black,blue}.png`。
- 构建 1.1.009 成功，`--selftest` 14/14；安装包已按 1.1.009 重打。

---

## 13. 符号字符改为几何绘制（1.1.011，已落地）

原来界面里用字体字符充当图标（`✓` `▶` `○` `⚙` `⏸` `✓` `✕` `⚠` 等），
在不同 Windows 上会遇到字体缺失、字形宽度不一致、被当 emoji 渲染成彩色等问题。
现在全部改成 QPainter 几何绘制或纯文字：

| 位置 | 原来 | 现在 |
|---|---|---|
| 工具栏「编辑考试安排」 | 前缀齿轮符号 | 纯文字「编辑考试安排」 |
| 暂停 / 继续按钮 | 前缀竖条 / 三角符号 | 纯文字「暂停」/「继续」 |
| 日程行 已结束 | 字符打勾 | 折线对勾，宽 27 高 21，笔宽 4.5，圆头圆角 |
| 日程行 进行中 | 字符三角 | 实心圆 r=8 + 光环 r=15（同色 alpha 48） |
| 日程行 未开始 | 字符空心圆 | 空心圆 r=9，笔宽 3.5 |
| 历史面板关闭 | 字符叉号 | 乘号 `×`（U+00D7，拉丁字符，不属符号区） |
| 告警文字 | 前缀三角感叹号 | 去前缀，靠橙色 + 文案表达 |

- 实现：`scheduler::ScheduleRow` 删掉 `icon` 字段；`MainWindow::drawScheduleMark(painter, state, cx, cy, color)`
  按 `state`（done / now / todo）绘制，坐标与原来文字同一中心点（x=180，y=行中心）。
- 颜色仍走 `iconColor`：`schedule_done` / `schedule_active_text` / `text_secondary`。
- 状态胶囊里的暂停图标（两根竖条）本来就是几何绘制，未受影响。
- **箭头 `→` 保留**：属于普通排版符号，不是 emoji，表格与流程说明里可读性更好。
- 设计稿（`theme_mockups/*.png`）已同步重渲，用 CSS 形状替代字符，与程序一致。

# -*- coding: utf-8 -*-
"""按 exam_clock_qt 的真实版式（1920x1080 设计稿）生成三套主题视觉稿 + 一张配色规范图。

坐标完全对齐 mainwindow.cpp：
  顶栏 108 / 科目中心 200 / 状态 320 / 倒计时 480 / 进度条 y=640 h=30 w=60%
  进度文字 706 / 日程分隔线 756 / 标题 796 / 三行中心 888,950,1012
只产出图片，不碰任何源码。
"""
from pathlib import Path
from string import Template

OUT = Path(__file__).resolve().parent

TPL = Template(r"""<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<style>
  * { margin:0; padding:0; box-sizing:border-box; }
  /* 顶部按钮栏 42px：透明底，按钮用主题间隙色（与 applyToolBarStyle 一致） */
  .toolbar {
    position:absolute; left:0; right:0; top:0; height:42px; z-index:9;
    display:flex; align-items:center; gap:10px; padding:0 12px;
  }
  .toolbar .btn, .toolbar .combo {
    height:30px; display:inline-flex; align-items:center;
    padding:0 18px; border-radius:6px; font-size:13px; font-weight:700;
    background:$gap; color:$bg_solid; letter-spacing:1px;
  }
  .toolbar .right { margin-left:auto; display:flex; align-items:center; gap:10px; }
  .toolbar .btn.warn { background:$warn; }
  .toolbar .btn.active { box-shadow:inset 0 0 0 2px rgba(255,255,255,.6); filter:brightness(1.1); }
  /* 延时面板：从按钮下方浮出，不遮挡中心倒计时 */
  .pop {
    position:absolute; right:12px; top:52px; width:560px; z-index:22;
    border-radius:20px; background:$panel_solid; border:1px solid $panel_border;
    box-shadow:$panel_shadow; padding:26px 28px 22px;
  }
  .pop h3 { font-size:26px; letter-spacing:1px; color:$text; }
  .pop .sub { margin-top:7px; font-size:16px; color:$text2; letter-spacing:.5px; }
  .pop .sub b { font-family:Consolas,monospace; color:$text; font-weight:700; }
  .pop .chips { display:flex; gap:8px; margin-top:20px; }
  .pop .chip {
    flex:1; height:46px; border-radius:11px; display:flex; align-items:center;
    justify-content:center; font-size:19px; font-weight:700; letter-spacing:.5px;
    color:$text; background:$chipbg; border:1px solid $chipbd;
  }
  .pop .chip.hot { background:$warn_soft; border-color:$warn_border; color:$warn; }
  .pop .row2 { display:flex; align-items:center; gap:10px; margin-top:16px; }
  .pop .row2 .lb { font-size:17px; color:$text2; letter-spacing:1px; }
  .pop .row2 .inp {
    width:78px; height:44px; border-radius:10px; display:flex; align-items:center;
    justify-content:center; font-family:Consolas,monospace; font-size:20px;
    color:$text; background:$chipbg; border:1px solid $chipbd;
  }
  .pop .row2 .ok {
    margin-left:auto; height:44px; padding:0 26px; border-radius:10px;
    display:flex; align-items:center; font-size:18px; font-weight:700;
    background:$gap; color:$bg_solid; letter-spacing:1px;
  }
  .pop .foot {
    margin-top:20px; padding-top:16px; border-top:1px solid $panel_border;
    display:flex; align-items:center; justify-content:space-between;
    font-size:16px; color:$text2; letter-spacing:.5px;
  }
  .pop .foot b { font-family:Consolas,monospace; font-size:17px; color:$text; }
  .pop .foot .undo { font-size:16px; color:$gap; font-weight:700; letter-spacing:1px; }
  .pop .warnline {
    margin-top:14px; padding:10px 14px; border-radius:10px; font-size:15px;
    color:$warn; background:$warn_soft; border:1px solid $warn_border; letter-spacing:.5px;
  }
  .toolbar .pausepill {
    height:30px; display:inline-flex; align-items:center; gap:8px;
    padding:0 14px; border-radius:999px; font-size:13px; font-weight:700;
    color:$warn; background:$warn_soft; border:1px solid $warn_border;
    letter-spacing:1px;
  }
  .toolbar .pausepill b { font-family:Consolas,monospace; font-size:15px; letter-spacing:.5px; }
  .toolbar .combo { padding:0 12px 0 14px; gap:10px; border:1px solid rgba(255,255,255,.28); }
  /* 程序按 min(w/1920,(h-42)/1080) 缩放并居中：这里固定 0.9611 */
  .stage {
    position:absolute; top:42px; left:0; width:1920px; height:1080px;
    transform:scale(0.96111); transform-origin:top center;
    margin:0 auto;
  }
  html, body { width:1920px; height:1080px; overflow:hidden; }
  body {
    font-family:"Microsoft YaHei","PingFang SC",sans-serif;
    background:$bg_grad;
    color:$text;
    position:relative;
  }
  .decor { position:absolute; inset:0; overflow:hidden; }
  .blob { position:absolute; border-radius:50%; }
  .num { font-family:Consolas,"Cascadia Mono",monospace; font-variant-numeric:tabular-nums; }

  /* ---------- 顶部条：高 108 ---------- */
  .topbar {
    position:absolute; left:0; right:0; top:0; height:108px;
    display:flex; align-items:center; justify-content:space-between;
    padding:0 60px;
  }
  .topbar::after {
    content:""; position:absolute; left:0; right:0; bottom:0; height:3px;
    background:$hairline;
  }
  .brand { display:flex; align-items:baseline; gap:34px; }
  .name { font-size:48px; font-weight:700; letter-spacing:1px; }
  .date { font-size:48px; color:$text2; letter-spacing:1px; }
  .clock { font-size:48px; font-weight:700; letter-spacing:2px; }

  /* ---------- 中部 ---------- */
  .subject {
    position:absolute; left:0; right:0; top:200px; transform:translateY(-50%);
    text-align:center; font-size:100px; font-weight:700; letter-spacing:14px;
    line-height:1;
  }
  .pill {
    position:absolute; left:50%; top:320px; transform:translate(-50%,-50%);
    display:flex; align-items:center; gap:16px;
    padding:14px 34px; border-radius:999px;
    font-size:44px; font-weight:700; letter-spacing:2px;
    background:$pill_bg; border:2px solid $pill_border; color:$normal;
  }
  .pill.gap { color:$gap; border-color:$gap_border; background:$gap_bg; }
  .pill.gap i { background:$gap; }
  .pill i { width:18px; height:18px; border-radius:50%; background:$normal; display:block; }
  .countdown.gapclock {
    background:$cdclock_grad; -webkit-background-clip:text; background-clip:text;
    color:transparent; filter:$cdclock_filter;
  }
  .countdown {
    position:absolute; left:0; right:0; top:480px; transform:translateY(-50%);
    text-align:center; font-size:180px; font-weight:700; line-height:1;
    letter-spacing:6px;
    background:$cd_grad; -webkit-background-clip:text; background-clip:text;
    color:transparent;
    filter:$cd_filter;
  }
  .bar {
    position:absolute; left:384px; top:640px; width:1152px; height:30px;
    border-radius:15px; background:$track;
  }
  .fill {
    height:30px; border-radius:15px; width:39%;
    background:$fill_grad;
    position:relative;
  }
  .fill::after {
    content:""; position:absolute; right:-7px; top:-7px;
    width:44px; height:44px; border-radius:50%;
    background:$knob; box-shadow:$knob_shadow;
  }
  .countdown.frozen { opacity:.68; }
  .pill.paused { color:$warn; border-color:$warn_border; background:$warn_soft; }
  .pill.paused i {
    width:22px; height:28px; border-radius:0;
    background:linear-gradient(90deg,$warn 0 32%,transparent 32% 68%,$warn 68% 100%);
  }
  .bar.frozen { opacity:.5; }
  .bar.frozen .fill::after { display:none; }
  .bar-text.warned { color:$warn; font-weight:700; }

  .clk-label {
    position:absolute; left:0; right:0; top:600px; transform:translateY(-50%);
    display:flex; align-items:center; justify-content:center; gap:24px;
    font-size:32px; letter-spacing:10px; color:$text2;
  }
  .clk-label .line {
    width:110px; height:2px; opacity:.45;
    background:linear-gradient(90deg,transparent,currentColor);
  }
  .clk-label .line.r { background:linear-gradient(270deg,transparent,currentColor); }

  .empty-tip {
    position:absolute; left:0; right:0; top:940px; transform:translateY(-50%);
    text-align:center; font-size:40px; color:$text2; letter-spacing:4px;
  }

  .bar-text {
    position:absolute; left:0; right:0; top:706px; transform:translateY(-50%);
    text-align:center; font-size:32px; color:$text2; letter-spacing:2px;
  }

  /* ---------- 底部日程 ---------- */
  .footer { position:absolute; left:0; right:0; top:0; height:1080px; }
  .wash {
    position:absolute; left:0; right:0; top:758px; height:322px;
    background:$footer_wash; backdrop-filter:blur(2px);
  }
  .footer::before {
    content:""; position:absolute; left:0; right:0; top:756px; height:2px;
    background:$hairline;
  }
  .sched-title {
    position:absolute; left:80px; top:796px; transform:translateY(-50%);
    display:flex; align-items:center; gap:16px;
    font-size:36px; font-weight:700; color:$text2; letter-spacing:3px;
  }
  .sched-title i {
    width:8px; height:34px; border-radius:4px; display:block;
    background:$fill_grad;
  }
  .rows { position:absolute; left:0; right:0; top:857px; }
  .row { position:relative; height:62px; }
  .row.now::before {
    content:""; position:absolute; left:120px; right:120px; top:6px; bottom:6px;
    border-radius:16px; background:$row_now_bg;
    border:1px solid $row_now_border;
  }
  .row .ico { position:absolute; left:156px; width:48px; height:48px; top:50%;
              transform:translateY(-50%); text-align:center; }
  /* 状态标记全部用几何图形画，不依赖字体里的符号字符 */
  .row .ico::before, .row .ico::after { content:""; position:absolute; }
  .row.done .ico::before {
    left:50%; top:50%; width:14px; height:26px; margin:-17px 0 0 -8px;
    border:solid currentColor; border-width:0 5px 5px 0;
    transform:rotate(45deg);
  }
  .row.now .ico::after {
    left:50%; top:50%; width:32px; height:32px; margin:-16px 0 0 -16px;
    border-radius:50%; background:currentColor; opacity:.18;
  }
  .row.now .ico::before {
    left:50%; top:50%; width:16px; height:16px; margin:-8px 0 0 -8px;
    border-radius:50%; background:currentColor;
  }
  .row.todo .ico::before {
    left:50%; top:50%; width:18px; height:18px; margin:-9px 0 0 -9px;
    border-radius:50%; border:3px solid currentColor;
  }
  .row .sub { position:absolute; left:240px; top:50%; transform:translateY(-50%);
              font-size:40px; letter-spacing:2px; }
  .row .t { position:absolute; left:760px; top:50%; transform:translateY(-50%);
            font-size:40px; letter-spacing:1px; }
  .row .cd { position:absolute; right:180px; top:50%; transform:translateY(-50%);
             font-size:40px; letter-spacing:1px; }
  .row.done .ico, .row.done .sub, .row.done .t, .row.done .cd { color:$done; }
  .row.now .ico, .row.now .sub, .row.now .t, .row.now .cd { color:$row_now_text; font-weight:700; }
  .row.todo .ico { color:$text2; }
  .row.todo .sub, .row.todo .t, .row.todo .cd { color:$text; }
  .corner-tag {
    position:absolute; right:60px; bottom:26px; font-size:24px; letter-spacing:3px;
    color:$tag; padding:8px 20px; border-radius:999px; border:1px solid $tag_border;
  }
  /* ---- 浮层：历史版本对话框 ---- */
  .scrim { position:absolute; left:0; top:0; width:1920px; height:1080px; z-index:20; background:$scrim; }
  .panel {
    position:absolute; left:50%; top:50%; transform:translate(-50%,-50%);
    width:1160px; height:800px; border-radius:26px;
    background:$panel_bg; border:1px solid $panel_border;
    box-shadow:$panel_shadow; overflow:hidden; z-index:21;
  }
  .ph { position:absolute; left:44px; right:44px; top:32px;
        display:flex; align-items:flex-start; justify-content:space-between; }
  .ph h2 { font-size:38px; letter-spacing:2px; color:$text; }
  .ph p { margin-top:9px; font-size:20px; color:$text2; letter-spacing:1px; }
  .ph .x { width:44px; height:44px; border-radius:50%; border:1px solid $panel_border;
           color:$text2; display:flex; align-items:center; justify-content:center; font-size:19px; }
  .list { position:absolute; left:44px; right:44px; top:136px; bottom:76px; overflow:hidden;
          -webkit-mask-image:linear-gradient(180deg,#000 0%,#000 80%,transparent 98%); }
  .entry { position:relative; padding:20px 0 20px 186px; }
  .entry:not(:last-child)::before {
    content:""; position:absolute; left:150px; top:32px; bottom:-4px; width:2px; background:$panel_border;
  }
  .entry .v { position:absolute; left:0; top:16px; width:126px; text-align:right;
              font-family:Consolas,monospace; font-size:21px; color:$text2; }
  .entry.cur .v { color:$gap; font-weight:700; }
  .entry .dot { position:absolute; left:143px; top:22px; width:14px; height:14px; border-radius:50%;
                background:$panel_bg; border:2px solid $panel_border; }
  .entry.cur .dot { background:$gap; border-color:$gap; box-shadow:0 0 0 7px $dot_halo; }
  .entry .body { padding-left:36px; }
  .entry .date { display:flex; align-items:center; gap:12px; font-size:20px;
                 color:$text2; letter-spacing:1px; }
  .entry .date em { font-style:normal; font-size:15px; letter-spacing:1px;
                    padding:4px 11px; border-radius:999px; background:$gap; color:$bg_solid; }
  .entry ul { margin-top:11px; list-style:none; }
  .entry li { position:relative; padding-left:19px; font-size:24px; line-height:1.55;
              color:$text; letter-spacing:.5px; }
  .entry li::before { content:""; position:absolute; left:0; top:15px; width:6px; height:6px;
                      border-radius:50%; background:$text2; opacity:.65; }
  .pf { position:absolute; left:44px; right:44px; bottom:24px; padding-top:16px;
        border-top:1px solid $panel_border; display:flex; align-items:center;
        justify-content:space-between; font-size:19px; color:$text2; letter-spacing:.5px; }
  .pf .btn2 { padding:9px 28px; border-radius:10px; background:$gap; color:$bg_solid;
              font-weight:700; font-size:19px; }

$extra_css
$state_css
</style>
</head>
<body>
  <div class="toolbar">
    <span class="btn">编辑考试安排</span>
    <span class="combo">$combo_text</span>
    <span class="btn">历史版本</span>
    <span class="btn">文件诊断</span>
    <span class="right">$pause_ui</span>
  </div>
  <div class="stage">
  <div class="decor">
$decor
  </div>

  <div class="wash"></div>

  <header class="topbar">
    <div class="brand">
      <span class="name">$exam_name</span>
      <span class="date">$date_text</span>
    </div>
    <div class="clock num">$clock_text</div>
  </header>

$center

  <div class="footer">
    <div class="sched-title"><i></i>今日安排</div>
$footer_rows
  </div>
  </div>
$overlay
</body>
</html>
""")


HISTORY_PANEL = """<div class="scrim"></div>
<div class="panel">
  <div class="ph">
    <div>
      <h2>历史版本</h2>
      <p>考试时钟 · 更新记录（按时间倒序，当前版本置顶）</p>
    </div>
    <div class="x">×</div>
  </div>
  <div class="list">
    <div class="entry cur">
      <span class="v">v1.1.006</span><i class="dot"></i>
      <div class="body">
        <div class="date">2026-11-22 · 未发布 <em>当前</em></div>
        <ul>
          <li>考试结束或没有考试时，中部改为显示北京时间</li>
          <li>空状态不再显示进度条与说明文字</li>
        </ul>
      </div>
    </div>
    <div class="entry">
      <span class="v">v1.1.005</span><i class="dot"></i>
      <div class="body">
        <div class="date">2026-11-22</div>
        <ul>
          <li>新增青植·绿、霓虹夜·黑、晴空·蓝三套主题</li>
          <li>顶部渐变线、状态胶囊、渐变倒计时、进度光点</li>
        </ul>
      </div>
    </div>
    <div class="entry">
      <span class="v">v1.1.004</span><i class="dot"></i>
      <div class="body">
        <div class="date">2026-11-21</div>
        <ul>
          <li>铃声支持手输与粘贴路径，新增试听与停用</li>
          <li>铃声事件按每场考试独立判定，支持跨天与首尾相接</li>
        </ul>
      </div>
    </div>
    <div class="entry">
      <span class="v">v1.1.001</span><i class="dot"></i>
      <div class="body">
        <div class="date">2026-11-14</div>
        <ul>
          <li>图形化安装包：可选快捷方式、共存安装</li>
          <li>重装与卸载默认保留 exams.json</li>
        </ul>
      </div>
    </div>
    <div class="entry">
      <span class="v">v1.0.001</span><i class="dot"></i>
      <div class="body">
        <div class="date">2026-11-10</div>
        <ul>
          <li>首个可用版本：状态机、倒计时、进度、五种铃声</li>
        </ul>
      </div>
    </div>
  </div>
  <div class="pf">
    <span>本地记录 · 只读 · 当前版本 v1.1.006</span>
    <span class="btn2">关闭</span>
  </div>
</div>"""

PAUSE_UI_DEFAULT = '<span class="btn">暂停</span><span class="btn">延时</span>'
PAUSE_UI_ON = ('<span class="pausepill">已暂停 <b>00:03:42</b></span>'
               '<span class="btn warn">继续</span><span class="btn">延时</span>')
PAUSE_UI_EXTEND = '<span class="btn">暂停</span><span class="btn active">延时</span>'

EXTEND_PANEL = """<div class="pop">
  <h3>延长本场考试</h3>
  <div class="sub">语文 · 09:45 - 11:45 → <b>11:51</b></div>
  <div class="chips">
    <span class="chip">+1 分</span>
    <span class="chip">+2 分</span>
    <span class="chip">+5 分</span>
    <span class="chip">+10 分</span>
    <span class="chip">+50 分</span>
  </div>
  <div class="row2">
    <span class="lb">自定义</span>
    <span class="inp">15</span>
    <span class="lb">分钟</span>
    <span class="ok">确定</span>
  </div>
  <div class="foot">
    <span>已延时 <b>6</b> 分 · 结束时间 <b>11:51</b></span>
    <span class="undo">撤销延时</span>
  </div>
</div>"""

RUN_ROWS_EXT = """    <div class="rows">
      <div class="row done">
        <span class="ico"></span><span class="sub">数学</span>
        <span class="t">08:00 - 09:30</span><span class="cd">已结束</span>
      </div>
      <div class="row now">
        <span class="ico"></span><span class="sub">语文</span>
        <span class="t">09:45 - 11:51</span><span class="cd num">01:24:30</span>
      </div>
      <div class="row todo">
        <span class="ico"></span><span class="sub">英语</span>
        <span class="t">14:00 - 15:30</span><span class="cd num">03:33:30</span>
      </div>
    </div>"""

RUN_CENTER_EXT = """  <div class="subject">语文</div>
  <div class="pill"><i></i>考试进行中</div>
  <div class="countdown num">01:24:30</div>

  <div class="bar"><div class="fill"></div></div>
  <div class="bar-text">已考 33% · 剩余 1小时24分 · 已延时 6 分</div>"""

PAUSE_CENTER = """  <div class="subject">语文</div>
  <div class="pill paused"><i></i>考试已暂停</div>
  <div class="countdown num frozen">01:12:36</div>

  <div class="bar frozen"><div class="fill"></div></div>
  <div class="bar-text warned">已暂停 00:03:42 · 恢复后自动顺延</div>"""

RUN_CENTER = """  <div class="subject">语文</div>
  <div class="pill"><i></i>考试进行中</div>
  <div class="countdown num">01:12:36</div>

  <div class="bar"><div class="fill"></div></div>
  <div class="bar-text">已用 47 分钟 / 共 120 分钟 · 进度 39%</div>"""

CLOCK_CENTER = """  <div class="subject">考试已全部结束</div>
  <div class="pill gap"><i></i>今日没有考试安排</div>
  <div class="countdown num gapclock">17:20:08</div>

  <div class="clk-label"><span class="line"></span>北京时间<span class="line r"></span></div>"""

RUN_ROWS = """    <div class="rows">
      <div class="row done">
        <span class="ico"></span><span class="sub">数学</span>
        <span class="t">08:00 - 09:30</span><span class="cd">已结束</span>
      </div>
      <div class="row now">
        <span class="ico"></span><span class="sub">语文</span>
        <span class="t">09:45 - 11:45</span><span class="cd num">01:12:36</span>
      </div>
      <div class="row todo">
        <span class="ico"></span><span class="sub">英语</span>
        <span class="t">14:00 - 15:30</span><span class="cd num">03:36:15</span>
      </div>
    </div>"""

EMPTY_FOOTER = """    <div class="empty-tip">今日没有考试安排</div>"""

CLOCK_CENTER_TODAY = """  <div class="subject">今日考试已全部结束</div>
  <div class="pill gap"><i></i>本场考试已全部结束</div>
  <div class="countdown num gapclock">08:22:20</div>

  <div class="clk-label"><span class="line"></span>北京时间<span class="line r"></span></div>"""

FOOTER_ONE_DONE = """    <div class="rows">
      <div class="row done">
        <span class="ico">\u2714</span><span class="sub">\u82f1\u8bed</span>
        <span class="t">08:00 - 08:15</span><span class="cd">\u5df2\u7ed3\u675f</span>
      </div>
    </div>"""

CLOCK_STATE_CSS = """
  .clock { color:$text2; font-weight:400; }
  .countdown { top:505px; }
  .countdown.frozen { opacity:.68; }
  .pill.paused { color:$warn; border-color:$warn_border; background:$warn_soft; }
  .pill.paused i {
    width:22px; height:28px; border-radius:0;
    background:linear-gradient(90deg,$warn 0 32%,transparent 32% 68%,$warn 68% 100%);
  }
  .bar.frozen { opacity:.5; }
  .bar.frozen .fill::after { display:none; }
  .bar-text.warned { color:$warn; font-weight:700; }

  .clk-label { top:645px; }
"""

# 单行页脚时行块整体下移到 919，使唯一的行居中在 950（与程序一致）
CLOCK_STATE_CSS_TODAY = CLOCK_STATE_CSS + """
  .rows { top:919px; }
"""

GREEN = {
    "tag_text": "主题 01 · 青植 Green",
    "gap": "#0284c7", "accent2": "#67e8f9",
    "bg_solid": "#f4fff8", "combo_text": "主题：青植·绿",
    "dot_halo": "rgba(2,132,199,.16)", "warn": "#d97706", "warn_soft": "rgba(217,119,6,.12)", "warn_border": "rgba(217,119,6,.34)", "chipbg": "rgba(5,150,105,.07)", "chipbd": "rgba(5,150,105,.20)", "panel_solid": "#ffffff", "scrim": "rgba(6,26,20,.76)", "panel_bg": "rgba(255,255,255,.97)",
    "panel_border": "rgba(4,40,28,.10)", "panel_shadow": "0 40px 90px rgba(4,40,28,.28)",
    "gap_bg": "rgba(2,132,199,.10)", "gap_border": "rgba(2,132,199,.30)",
    "cdclock_grad": "linear-gradient(100deg,#0f766e 0%,#0d9488 45%,#4ade80 100%)",
    "cdclock_filter": "none",
    "bg_grad": "linear-gradient(135deg,#f4fff8 0%,#e9fcf1 42%,#e6f8ff 100%)",
    "text": "#04281c",
    "text2": "#5c8272",
    "normal": "#047857",
    "pill_bg": "#d8fbe9",
    "pill_border": "rgba(5,150,105,.28)",
    "cd_grad": "linear-gradient(100deg,#047857 0%,#0d9488 60%,#15803d 100%)",
    "cd_filter": "none",
    "track": "rgba(5,150,105,.14)",
    "fill_grad": "linear-gradient(90deg,#34d399 0%,#84cc16 100%)",
    "knob": "#84cc16",
    "knob_shadow": "0 0 0 8px rgba(132,204,22,.20), 0 0 26px rgba(52,211,153,.65)",
    "hairline": "linear-gradient(90deg,rgba(52,211,153,0) 0%,rgba(52,211,153,.55) 22%,rgba(132,204,22,.65) 55%,rgba(103,232,249,.5) 82%,rgba(103,232,249,0) 100%)",
    "row_now_bg": "rgba(209,250,229,.85)",
    "row_now_border": "rgba(5,150,105,.22)",
    "row_now_text": "#046c4e",
    "done": "#6f8c80",
    "tag": "rgba(4,120,87,.55)",
    "tag_border": "rgba(4,120,87,.22)",
    "footer_wash": "rgba(255,255,255,.16)",
    "decor": """
    <div class="blob" style="left:-220px;top:-260px;width:820px;height:820px;background:#6ee7b7;filter:blur(120px);opacity:.55"></div>
    <div class="blob" style="right:-180px;top:60px;width:700px;height:700px;background:#bef264;filter:blur(130px);opacity:.42"></div>
    <div class="blob" style="left:120px;bottom:-280px;width:780px;height:780px;background:#67e8f9;filter:blur(140px);opacity:.38"></div>
    <div class="ring" style="position:absolute;right:-260px;bottom:-280px;width:640px;height:640px;border:2px solid rgba(16,185,129,.16);border-radius:50%"></div>
    <div class="ring" style="position:absolute;right:-90px;bottom:-120px;width:340px;height:340px;border:2px dashed rgba(132,204,22,.22);border-radius:50%"></div>
    
    """,
    "extra_css": """
  .ring { }
    """,
}


BLACK = {
    "tag_text": "主题 02 · 霓虹夜 Neon",
    "gap": "#38bdf8", "accent2": "#8b5cf6",
    "bg_solid": "#06070b", "combo_text": "主题：霓虹夜·黑",
    "dot_halo": "rgba(56,189,248,.20)", "warn": "#fbbf24", "warn_soft": "rgba(251,191,36,.13)", "warn_border": "rgba(251,191,36,.40)", "chipbg": "rgba(62,224,240,.08)", "chipbd": "rgba(62,224,240,.22)", "panel_solid": "#0d1119", "scrim": "rgba(2,4,8,.82)", "panel_bg": "rgba(12,16,24,.99)",
    "panel_border": "rgba(255,255,255,.13)", "panel_shadow": "0 40px 90px rgba(0,0,0,.65)",
    "gap_bg": "rgba(56,189,248,.10)", "gap_border": "rgba(56,189,248,.38)",
    "cdclock_grad": "linear-gradient(100deg,#5ef1c2 0%,#3ee0f0 100%)",
    "cdclock_filter": "drop-shadow(0 0 32px rgba(56,189,248,.40))",
    "bg_grad": "radial-gradient(1200px 700px at 12% 8%,#0b2a24 0%,rgba(5,7,10,0) 62%),radial-gradient(1000px 620px at 88% 6%,#141033 0%,rgba(5,7,10,0) 60%),linear-gradient(180deg,#06070b 0%,#04050a 100%)",
    "text": "#f4f8fc",
    "text2": "#8d9cb6",
    "normal": "#3ff0ad",
    "pill_bg": "rgba(63,240,173,.10)",
    "pill_border": "rgba(63,240,173,.38)",
    "cd_grad": "linear-gradient(100deg,#c9fa72 0%,#5ef1c2 48%,#3ee0f0 100%)",
    "cd_filter": "drop-shadow(0 0 34px rgba(62,224,240,.42))",
    "track": "rgba(255,255,255,.10)",
    "fill_grad": "linear-gradient(90deg,#5ef1c2 0%,#3ee0f0 100%)",
    "knob": "#3ee0f0",
    "knob_shadow": "0 0 0 8px rgba(62,224,240,.14), 0 0 30px rgba(62,224,240,.85)",
    "hairline": "linear-gradient(90deg,rgba(62,224,240,0) 0%,rgba(62,224,240,.55) 24%,rgba(201,250,114,.55) 58%,rgba(167,139,250,.45) 84%,rgba(167,139,250,0) 100%)",
    "row_now_bg": "rgba(62,224,240,.09)",
    "row_now_border": "rgba(62,224,240,.30)",
    "row_now_text": "#7df3ce",
    "done": "#74809a",
    "tag": "rgba(226,236,248,.45)",
    "tag_border": "rgba(255,255,255,.14)",
    "footer_wash": "rgba(4,6,10,.28)",
    "decor": """
    <div class="blob" style="left:-200px;top:-220px;width:760px;height:760px;background:#0f766e;filter:blur(150px);opacity:.55"></div>
    <div class="blob" style="right:-160px;top:-160px;width:680px;height:680px;background:#4c1d95;filter:blur(160px);opacity:.55"></div>
    <div class="blob" style="left:520px;bottom:-320px;width:820px;height:820px;background:#0e7490;filter:blur(170px);opacity:.40"></div>
    <div style="position:absolute;inset:0;background-image:linear-gradient(rgba(255,255,255,.035) 1px,transparent 1px),linear-gradient(90deg,rgba(255,255,255,.035) 1px,transparent 1px);background-size:64px 64px;mask-image:radial-gradient(circle at 50% 40%,#000 0%,transparent 78%)"></div>
    <div style="position:absolute;left:0;right:0;top:0;height:2px;background:linear-gradient(90deg,transparent,#3ee0f0,#c9fa72,transparent);opacity:.85"></div>
    
    """,
    "extra_css": """
    """,
}


BLUE = {
    "tag_text": "主题 03 · 晴空 Blue",
    "gap": "#0891b2", "accent2": "#67e8f9",
    "bg_solid": "#f2f8ff", "combo_text": "主题：晴空·蓝",
    "dot_halo": "rgba(8,145,178,.16)", "warn": "#d97706", "warn_soft": "rgba(217,119,6,.12)", "warn_border": "rgba(217,119,6,.34)", "chipbg": "rgba(37,99,235,.07)", "chipbd": "rgba(37,99,235,.20)", "panel_solid": "#ffffff", "scrim": "rgba(6,20,40,.74)", "panel_bg": "rgba(255,255,255,.97)",
    "panel_border": "rgba(8,36,61,.10)", "panel_shadow": "0 40px 90px rgba(8,36,61,.26)",
    "gap_bg": "rgba(8,145,178,.10)", "gap_border": "rgba(8,145,178,.28)",
    "cdclock_grad": "linear-gradient(100deg,#0b4fd8 0%,#2563eb 45%,#22d3ee 100%)",
    "cdclock_filter": "none",
    "bg_grad": "linear-gradient(140deg,#f2f8ff 0%,#e8f1ff 45%,#f3f6ff 100%)",
    "text": "#08243d",
    "text2": "#57799e",
    "normal": "#0b63f6",
    "pill_bg": "#dcebff",
    "pill_border": "rgba(37,99,235,.25)",
    "cd_grad": "linear-gradient(100deg,#0b4fd8 0%,#2563eb 45%,#06b6d4 100%)",
    "cd_filter": "none",
    "track": "rgba(37,99,235,.13)",
    "fill_grad": "linear-gradient(90deg,#2563eb 0%,#22a8f5 55%,#22d3ee 100%)",
    "knob": "#22d3ee",
    "knob_shadow": "0 0 0 8px rgba(34,211,238,.18), 0 0 26px rgba(37,99,235,.55)",
    "hairline": "linear-gradient(90deg,rgba(37,99,235,0) 0%,rgba(37,99,235,.5) 24%,rgba(34,211,238,.6) 56%,rgba(167,139,250,.45) 84%,rgba(167,139,250,0) 100%)",
    "row_now_bg": "rgba(219,235,255,.9)",
    "row_now_border": "rgba(37,99,235,.22)",
    "row_now_text": "#1246c9",
    "done": "#5f7a92",
    "tag": "rgba(11,99,246,.5)",
    "tag_border": "rgba(11,99,246,.2)",
    "footer_wash": "rgba(255,255,255,.18)",
    "decor": """
    <div class="blob" style="left:-240px;top:-280px;width:860px;height:860px;background:#93c5fd;filter:blur(130px);opacity:.55"></div>
    <div class="blob" style="right:-200px;top:40px;width:760px;height:760px;background:#67e8f9;filter:blur(140px);opacity:.42"></div>
    <div class="blob" style="left:200px;bottom:-320px;width:860px;height:860px;background:#bae6fd;filter:blur(160px);opacity:.55"></div>
    <div class="blob" style="right:-140px;bottom:-260px;width:620px;height:620px;background:#c7d2fe;filter:blur(160px);opacity:.30"></div>
    <div style="position:absolute;inset:0;background-image:radial-gradient(rgba(37,99,235,.13) 1.4px,transparent 1.4px);background-size:44px 44px;mask-image:linear-gradient(180deg,#000 0%,transparent 62%)"></div>
    
    """,
    "extra_css": """
    """,
}


# ---------------------------------------------------------------- 配色规范图
SPEC = Template(r"""<!DOCTYPE html>
<html lang="zh-CN"><head><meta charset="utf-8">
<style>
  * { margin:0; padding:0; box-sizing:border-box; }
  html, body { width:1600px; height:940px; overflow:hidden; }
  body { font-family:"Microsoft YaHei",sans-serif; background:#f6f7fa; color:#141a24; padding:52px 60px; }
  h1 { font-size:38px; letter-spacing:2px; }
  .sub { margin-top:10px; font-size:20px; color:#71809a; letter-spacing:1px; }
  .grid { display:flex; gap:28px; margin-top:40px; }
  .card { flex:1; background:#fff; border-radius:22px; border:1px solid #e6eaf1; padding:26px 26px 22px;
          box-shadow:0 10px 30px rgba(20,26,36,.06); }
  .head { display:flex; align-items:center; gap:14px; }
  .sw { width:46px; height:46px; border-radius:14px; }
  .h-name { font-size:24px; font-weight:700; letter-spacing:1px; }
  .h-mood { font-size:14px; color:#8b98ad; margin-top:4px; letter-spacing:1px; }
  .preview { margin-top:20px; height:86px; border-radius:14px; display:flex; align-items:center;
             justify-content:center; font-family:Consolas,monospace; font-size:40px; font-weight:700; }
  .rows { margin-top:18px; }
  .r { display:flex; align-items:center; justify-content:space-between; padding:7px 0;
       border-bottom:1px dashed #eef1f6; font-size:15px; }
  .r:last-child { border-bottom:none; }
  .k { color:#7b879c; }
  .v { font-family:Consolas,monospace; font-size:15px; letter-spacing:.5px; }
  .chip { display:inline-flex; align-items:center; gap:8px; }
  .dot { width:12px; height:12px; border-radius:50%; display:block; }
  .foot { margin-top:26px; font-size:15px; color:#8b98ad; letter-spacing:1px; }
</style></head>
<body>
  <h1>考试时钟 · 青春感主题配色规范</h1>
  <div class="sub">三套方案均沿用 theme.h 的字段结构，仅替换色值；版式、字号、位置不变（1920×1080 设计稿）</div>
  <div class="grid">
$cards
  </div>
  <div class="foot">状态语义：normal 进行中 / warning 剩 5~15 分钟 / urgent 剩 &lt;5 分钟 / gap 间隙 · 大屏投影建议正文对比度 ≥ 3:1</div>
</body></html>
""")

CARD = Template(r"""    <div class="card">
      <div class="head">
        <div class="sw" style="background:$chip_bg"></div>
        <div>
          <div class="h-name">$title</div>
          <div class="h-mood">$mood</div>
        </div>
      </div>
      <div class="preview" style="background:$chip_bg;color:$cd_color">01:12:36</div>
      <div class="rows">
        <div class="r"><span class="k">bg 背景</span><span class="v">$bg</span></div>
        <div class="r"><span class="k">text_primary</span><span class="v">$text</span></div>
        <div class="r"><span class="k">text_secondary</span><span class="v">$text2</span></div>
        <div class="r"><span class="k">status_normal</span><span class="chip"><i class="dot" style="background:$normal"></i><span class="v">$normal</span></span></div>
        <div class="r"><span class="k">status_warning</span><span class="chip"><i class="dot" style="background:$warn"></i><span class="v">$warn</span></span></div>
        <div class="r"><span class="k">status_urgent</span><span class="chip"><i class="dot" style="background:$urgent"></i><span class="v">$urgent</span></span></div>
        <div class="r"><span class="k">status_gap</span><span class="chip"><i class="dot" style="background:$gap"></i><span class="v">$gap</span></span></div>
        <div class="r"><span class="k">progress_fill</span><span class="v">$fill1 → $fill2</span></div>
        <div class="r"><span class="k">progress_bg</span><span class="v">$trackv</span></div>
        <div class="r"><span class="k">schedule_done</span><span class="v">$done</span></div>
        <div class="r"><span class="k">active_bg / text</span><span class="v">$nowbg / $nowtext</span></div>
      </div>
    </div>
""")


def build():
    jobs = [
        ("theme_01_green.html", GREEN),
        ("theme_02_black.html", BLACK),
        ("theme_03_blue.html", BLUE),
    ]
    for filename, cfg in jobs:
        (OUT / filename).write_text(
            TPL.substitute(center=RUN_CENTER, state_css="", footer_rows=RUN_ROWS,
                           exam_name="2026年期末考试", date_text="2026-06-07 星期日",
                           clock_text="10:23:45", overlay="", pause_ui=PAUSE_UI_DEFAULT, **cfg), encoding="utf-8")

    clock_jobs = [
        ("state_clock_green.html", GREEN),
        ("state_clock_black.html", BLACK),
        ("state_clock_blue.html", BLUE),
    ]
    for filename, cfg in clock_jobs:
        (OUT / filename).write_text(
            TPL.substitute(center=CLOCK_CENTER, state_css=CLOCK_STATE_CSS,
                           footer_rows=EMPTY_FOOTER, exam_name="2026年期末考试",
                           date_text="2026-06-07 星期日", clock_text="17:20:08",
                           overlay="", pause_ui=PAUSE_UI_DEFAULT, **cfg), encoding="utf-8")

    cards = []
    meta = [
        ("主题 01 · 青植", "清新 / 生长 / 校园 · 浅色大屏长时间观看不刺眼", "#eafcf2", "#047857",
         "#f4fff8 → #e6f8ff", "#04281c", "#5c8272", "#047857", "#d97706", "#dc2626", "#0284c7",
         "#34d399", "#84cc16", "rgba(5,150,105,.14)", "#6f8c80", "#d1fae5", "#046c4e"),
        ("主题 02 · 霓虹夜", "电竞感 / 荧光 / 未来 · 暗场礼堂、晚自习最适合", "#0a1220", "#5ef1c2",
         "#06070b（青/紫径向光）", "#f4f8fc", "#8d9cb6", "#3ff0ad", "#fbbf24", "#ff4d6d", "#38bdf8",
         "#5ef1c2", "#3ee0f0", "rgba(255,255,255,.10)", "#74809a", "rgba(62,224,240,.09)", "#7df3ce"),
        ("主题 03 · 晴空", "明快 / 通透 / 少年感 · 蓝白主调，最贴近校园广播屏", "#eaf2ff", "#0b4fd8",
         "#f2f8ff → #f3f6ff", "#08243d", "#57799e", "#0b63f6", "#d97706", "#dc2626", "#0891b2",
         "#2563eb", "#22d3ee", "rgba(37,99,235,.13)", "#5f7a92", "rgba(219,235,255,.9)", "#1246c9"),
    ]
    for (title, mood, chip_bg, cd_color, bg, text, text2, normal, warn, urgent, gap,
         fill1, fill2, trackv, done, nowbg, nowtext) in meta:
        cards.append(CARD.substitute(
            title=title, mood=mood, chip_bg=chip_bg, cd_color=cd_color,
            bg=bg, text=text, text2=text2, normal=normal, warn=warn, urgent=urgent,
            gap=gap, fill1=fill1, fill2=fill2, trackv=trackv, done=done,
            nowbg=nowbg, nowtext=nowtext))
    today_jobs = [
        ("state_clock_today_green.html", GREEN),
        ("state_clock_today_black.html", BLACK),
        ("state_clock_today_blue.html", BLUE),
    ]
    for filename, cfg in today_jobs:
        (OUT / filename).write_text(
            TPL.substitute(center=CLOCK_CENTER_TODAY, state_css=CLOCK_STATE_CSS_TODAY,
                           footer_rows=FOOTER_ONE_DONE, exam_name="\u0036\u0037\u0038\u0039\u5e74\u671f\u672b\u8003\u8bd5",
                           date_text="2026-11-22 \u661f\u671f\u65e5", clock_text="08:22:20", overlay="", pause_ui=PAUSE_UI_DEFAULT,
                           **cfg), encoding="utf-8")

    history_jobs = [
        ("history_green.html", GREEN),
        ("history_black.html", BLACK),
        ("history_blue.html", BLUE),
    ]
    for filename, cfg in history_jobs:
        (OUT / filename).write_text(
            TPL.substitute(center=RUN_CENTER, state_css="", footer_rows=RUN_ROWS,
                           exam_name="2026年期末考试", date_text="2026-06-07 星期日",
                           clock_text="10:23:45", overlay=HISTORY_PANEL, pause_ui=PAUSE_UI_DEFAULT, **cfg),
            encoding="utf-8")

    pause_jobs = [
        ("pause_green.html", GREEN),
        ("pause_black.html", BLACK),
        ("pause_blue.html", BLUE),
    ]
    for filename, cfg in pause_jobs:
        (OUT / filename).write_text(
            TPL.substitute(center=PAUSE_CENTER, state_css="", footer_rows=RUN_ROWS,
                           exam_name="2026年期末考试", date_text="2026-06-07 星期日",
                           clock_text="10:27:27", overlay="", pause_ui=PAUSE_UI_ON,
                           **cfg), encoding="utf-8")

    extend_jobs = [
        ("extend_green.html", GREEN),
        ("extend_black.html", BLACK),
        ("extend_blue.html", BLUE),
    ]
    for filename, cfg in extend_jobs:
        (OUT / filename).write_text(
            TPL.substitute(center=RUN_CENTER_EXT, state_css="", footer_rows=RUN_ROWS_EXT,
                           exam_name="2026年期末考试", date_text="2026-06-07 星期日",
                           clock_text="10:26:30", overlay=EXTEND_PANEL,
                           pause_ui=PAUSE_UI_EXTEND, **cfg), encoding="utf-8")

    (OUT / "palette_spec.html").write_text(SPEC.substitute(cards="\n".join(cards)), encoding="utf-8")
    print("html done")


if __name__ == "__main__":
    build()

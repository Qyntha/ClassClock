#include <QApplication>
#include <QDateTime>
#include <QFile>
#include <QGuiApplication>
#include <QStringList>
#include <QTextStream>
#include <QTimer>

#include "historydialog.h"
#include "mainwindow.h"
#include "scheduler.h"
#include "theme.h"
#include "timesync.h"

int main(int argc, char *argv[])
{
    // Qt 6 默认就开启高 DPI 缩放；这里把取整策略设为 PassThrough，
    // 让 125% / 150% 这类非整数缩放也按真实比例渲染，不再四舍五入到 1.0/2.0。
    // 必须在 QApplication 构造之前调用。
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);

    QApplication app(argc, argv);
    const QStringList args = QCoreApplication::arguments();

    // 自测：只跑 scheduler 的固定时间用例，不开窗口
    if (args.contains(QStringLiteral("--selftest")))
        return scheduler::runSelfTest();

    // 调试：--timesync-test <txt> 只跑一次网络授时，把结果写入文件后退出。
    // 用于在没有交互桌面的环境验证 HTTPS Date 授时是否可达。
    const int timeTestIndex = args.indexOf(QStringLiteral("--timesync-test"));
    if (timeTestIndex >= 0 && timeTestIndex + 1 < args.size()) {
        QFile out(args.at(timeTestIndex + 1));
        if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
            return 2;
        QTextStream stream(&out);
        TimeSync sync;
        QObject::connect(&sync, &TimeSync::syncFinished, &app,
                         [&](bool ok, qint64 offsetMs, const QString &detail) {
                             stream << (ok ? "OK " : "FAIL ") << detail
                                    << " offset=" << offsetMs << "\n";
                             stream.flush();
                             out.close();
                             app.exit(ok ? 0 : 1);
                         });
        sync.start();
        QTimer::singleShot(30000, &app, [&] {
            stream << "FAIL timeout\n";
            stream.flush();
            out.close();
            app.exit(3);
        });
        return app.exec();
    }

    MainWindow window;

    // 输入诊断：记录本窗口收到的鼠标/触摸事件（排查“幽灵点触”用）
    if (args.contains(QStringLiteral("--inputlog")))
        window.setInputLogging(true);

    // 调试用：--now "2026-06-07 09:30" 假装现在是这个时间，
    // 方便在非考试日检查"考试进行中"的画面。正常启动不加这个参数。
    const int nowIndex = args.indexOf(QStringLiteral("--now"));
    if (nowIndex >= 0 && nowIndex + 1 < args.size()) {
        const QDateTime fixed = QDateTime::fromString(args.at(nowIndex + 1),
                                                      QStringLiteral("yyyy-MM-dd HH:mm"));
        if (fixed.isValid())
            window.setFixedNow(fixed);
        else
            qWarning("--now 参数格式不对，应为 \"yyyy-MM-dd HH:mm\"");
    }

    // 调试用：--history-screenshot 路径 [--theme green] 直接渲染历史版本面板，
    // 不依赖交互桌面；预览图放在 exam_clock_qt/PreviewPicture。
    const int historyShotIndex = args.indexOf(QStringLiteral("--history-screenshot"));
    if (historyShotIndex >= 0 && historyShotIndex + 1 < args.size()) {
        const int themeIndex = args.indexOf(QStringLiteral("--theme"));
        const QString themeKey = themeIndex >= 0 && themeIndex + 1 < args.size()
                                     ? args.at(themeIndex + 1)
                                     : QStringLiteral("light");
        HistoryDialog dialog(theme::get(themeKey));
        dialog.show();
        QApplication::processEvents();
        return dialog.grab().save(args.at(historyShotIndex + 1)) ? 0 : 2;
    }

    // 调试用：--screenshot 路径 [--theme green] 直接把窗口渲染成 PNG，
    // 不依赖交互桌面，方便在 CI/远程环境检查主题布局。
    const int shotIndex = args.indexOf(QStringLiteral("--screenshot"));
    if (shotIndex >= 0 && shotIndex + 1 < args.size()) {
        const int themeIndex = args.indexOf(QStringLiteral("--theme"));
        if (themeIndex >= 0 && themeIndex + 1 < args.size())
            window.setTheme(args.at(themeIndex + 1));
        // 调试用：--paused 配合 --now 渲染暂停态；默认已暂停 3 分 42 秒。
        if (args.contains(QStringLiteral("--paused")))
            window.setDebugPaused(222);
        window.resize(1920, 1122);   // 1080 设计稿 + 42px 工具栏
        window.show();
        QApplication::processEvents();
        // 调试用：--extend 打开延时面板，并给当前场加 6 分钟（不写文件）。
        if (args.contains(QStringLiteral("--extend"))) {
            window.setDebugExtension(6);
            QApplication::processEvents();
        }
        return window.grab().save(args.at(shotIndex + 1)) ? 0 : 2;
    }

    // 启动即最大化（保留系统标题栏）
    window.showMaximized();

    return app.exec();
}

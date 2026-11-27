#pragma once

#include <QDateTime>
#include <QHash>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>

// 一场考试（对应 Python 版 exam_data.Exam）
struct Exam {
    QString subject;
    QDateTime start;
    QDateTime end;
};

// 五种铃声（顺序即界面顺序）
extern const QStringList kRingtoneKinds;

// 一个铃声设置：路径 + 是否启用（停用后路径保留但不播放）
struct RingtoneEntry {
    QString path;
    bool enabled = true;
};

QString ringtoneLabel(const QString &kind);   // "start" -> "开考铃声"

// 错误码：E1xx = 读取/解析，E2xx = 保存。
// 界面顶部会直接显示 "E101" 这种编号，配合「文件诊断」对话框定位问题。
namespace examcode {
enum Code {
    Ok = 0,
    NotFound = 101,       // 所有候选路径都不存在（最常见的坑：exams.json.txt）
    NotAFile = 102,       // 路径存在但不是普通文件（比如同名文件夹）
    OpenFailed = 103,     // 文件存在但打不开（权限 / 被占用）
    ParseFailed = 104,    // JSON 语法错误（带行号、列号）
    BadRoot = 105,        // 顶层不是一个 JSON 对象
    NoExamArray = 106,    // 缺少 exams 数组
    NoExams = 107,        // 有 exams 数组但一场有效考试都没有（警告级）
    Skipped = 108,        // 有若干条数据被跳过（警告级）
    SaveFailed = 201,     // 写 exams.json 失败
};

QString tag(int code);        // 101 -> "E101"，0 -> "OK"
QString summary(int code);    // 一句话说明
QString advice(int code);     // 排查建议
bool isFatal(int code);       // 101~106 视为致命（读不到数据）
} // namespace examcode

// 一次加载过程的现场信息，用于「文件诊断」
struct ExamLoadInfo {
    QStringList candidates;   // 按优先级尝试过的路径
    QString usedPath;         // 实际打开的路径（没找到时为空）
    QStringList suspicious;   // 同目录里名字像 exams.json 的可疑文件
    qint64 fileSize = -1;
    QString fileModified;
};

// 整个 exams.json 读出来的内容
struct ExamFile {
    QString examName;
    QString themeName;
    QVector<Exam> exams;
    // start / warning30 / warning15 / warning5 / end -> 路径
    QHash<QString, QString> ringtone;
    QSet<QString> ringtoneDisabled;     // 被"停用"的铃声

    int errorCode = 0;        // examcode::Code
    QString errorText;        // 顶部条显示的一句话（含错误码），正常为空
    QString errorDetail;      // 多行细节（路径、行号、原因）
    int skippedCount = 0;     // 被跳过的坏条目数
    ExamLoadInfo info;
};

// 候选路径（按优先级）：exe 同目录 -> 当前工作目录 -> 源码目录（开发用）
QStringList examPathCandidates();
QString examFilePrimaryPath();      // 第一候选，用于"文件不存在时新建"

// 自动挑一个存在的候选并加载（主程序用）
ExamFile loadExamFileAuto();

// 指定路径加载（编辑器用）
ExamFile loadExamFile(const QString &path);

// 只要考试列表的便捷接口
QVector<Exam> loadExams(const QString &path, QString *errorText = nullptr);

// 只改 exams.json 里的 theme 字段，保留其它所有字段（主题按钮用）。
// 文件不存在 / 解析失败 / 写入失败时返回 false，并给出 errorText。
bool saveThemeName(const QString &path, const QString &themeName,
                   QString *errorText = nullptr);

// 只改 exams.json 里某场考试（subject + start 匹配）的 end，保留其它所有字段。
// 延时按钮用；不 relaod，不改变其它考试。失败返回 false。
bool saveExamEnd(const QString &path, const QString &subject, const QDateTime &start,
                 const QDateTime &newEnd, QString *errorText = nullptr);

// 程序自带的 Sounds 铃声目录（找不到返回空字符串）
QString soundsDirectory();

// 生成给人看的诊断报告（多行文本）
QString buildDiagnosticText(const ExamFile &file);

// 把诊断结果追加到 exe 同目录的 exam_clock_qt.log（写不了就退回 TEMP）
QString diagnosticLogPath();
void writeDiagnosticLog(const ExamFile &file);

// 追加一条运行期事件（暂停/恢复等），同样写进 exam_clock_qt.log 并参与轮转
void writeEventLog(const QString &line);

// 日志超过 maxBytes 时轮转：base -> base.1 -> base.2 ...
// 只保留 backups 个历史文件；失败时静默返回，不影响主流程。
void rotateLogIfNeeded(const QString &path, qint64 maxBytes = 1024 * 1024,
                       int backups = 2);

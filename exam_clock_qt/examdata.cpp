#include "examdata.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QSaveFile>
#include <QTextStream>

#include <algorithm>

#include "version.h"

namespace {
const QString kTimeFormat = QStringLiteral("yyyy-MM-dd HH:mm");
const QString kFileName = QStringLiteral("exams.json");

#ifndef EXAMS_SOURCE_DIR
#define EXAMS_SOURCE_DIR "."
#endif

// 同目录里"看起来像 exams.json"但不是的名字：
// 最常见的是 Windows 隐藏扩展名导致的 exams.json.txt
QStringList findSuspiciousFiles(const QString &dirPath)
{
    QStringList out;
    QDir dir(dirPath);
    if (!dir.exists())
        return out;
    const QFileInfoList entries =
        dir.entryInfoList(QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot);
    for (const QFileInfo &info : entries) {
        const QString name = info.fileName();
        if (name.compare(kFileName, Qt::CaseInsensitive) == 0)
            continue;
        if (name.startsWith(QStringLiteral("exams"), Qt::CaseInsensitive))
            out << QStringLiteral("%1（%2 字节）").arg(info.absoluteFilePath()).arg(info.size());
    }
    return out;
}
} // namespace

const QStringList kRingtoneKinds = {
    QStringLiteral("start"),     QStringLiteral("warning30"),
    QStringLiteral("warning15"), QStringLiteral("warning5"),
    QStringLiteral("end"),
};

QString ringtoneLabel(const QString &kind)
{
    if (kind == QLatin1String("start"))     return QStringLiteral("开考铃声");
    if (kind == QLatin1String("warning30")) return QStringLiteral("30 分钟铃声");
    if (kind == QLatin1String("warning15")) return QStringLiteral("15 分钟铃声");
    if (kind == QLatin1String("warning5"))  return QStringLiteral("5 分钟铃声");
    if (kind == QLatin1String("end"))       return QStringLiteral("结束铃声");
    return kind;
}

// ------------------------------------------------------------------ 错误码

namespace examcode {

QString tag(int code)
{
    if (code == Ok)
        return QStringLiteral("OK");
    return QStringLiteral("E%1").arg(code);
}

QString summary(int code)
{
    switch (code) {
    case Ok:           return QStringLiteral("读取正常");
    case NotFound:     return QStringLiteral("找不到 exams.json");
    case NotAFile:     return QStringLiteral("exams.json 不是普通文件");
    case OpenFailed:   return QStringLiteral("exams.json 打不开");
    case ParseFailed:  return QStringLiteral("exams.json 不是合法 JSON");
    case BadRoot:      return QStringLiteral("JSON 顶层不是对象");
    case NoExamArray:  return QStringLiteral("缺少 exams 数组");
    case NoExams:      return QStringLiteral("没有有效的考试数据");
    case Skipped:      return QStringLiteral("有部分考试数据被跳过");
    case SaveFailed:   return QStringLiteral("保存 exams.json 失败");
    }
    return QStringLiteral("未知错误");
}

QString advice(int code)
{
    switch (code) {
    case NotFound:
        return QStringLiteral(
            "1) 确认 exams.json 和 exe 在同一个文件夹里（不是上级目录、也不是快捷方式所在目录）\n"
            "2) Windows 默认隐藏扩展名：右键文件 → 属性，若「类型」显示为“文本文档”，\n"
            "   说明实际文件名是 exams.json.txt，请重命名去掉 .txt\n"
            "3) 也可以点「文件诊断」看程序到底找的是哪个路径");
    case NotAFile:
        return QStringLiteral("该路径被同名文件夹占用，请删掉文件夹或改名");
    case OpenFailed:
        return QStringLiteral("文件被其它程序占用或没有读取权限，请关闭占用程序后重试");
    case ParseFailed:
        return QStringLiteral("JSON 语法错误（常见：多了逗号、引号是中文引号、缺右括号）");
    case BadRoot:
        return QStringLiteral("文件最外层必须是 { ... } 对象");
    case NoExamArray:
        return QStringLiteral("文件里需要有 \"exams\": [ ... ] 数组");
    case NoExams:
        return QStringLiteral("exams 数组里每一条都需要 subject / start / end 三个字段");
    case Skipped:
        return QStringLiteral("被跳过的条目格式不对（时间需为 yyyy-MM-dd HH:mm，且结束晚于开始）");
    case SaveFailed:
        return QStringLiteral("文件被占用或没有写入权限");
    default:
        return QString();
    }
}

bool isFatal(int code)
{
    return code >= NotFound && code <= NoExamArray;
}

} // namespace examcode

// ------------------------------------------------------------------ 路径

QStringList examPathCandidates()
{
    QStringList list;
    const QString exeDir = QDir::cleanPath(QCoreApplication::applicationDirPath());
    const QString exePath = exeDir + QLatin1Char('/') + kFileName;
    list << exePath;

    // 当前工作目录（从"以管理员身份运行"或快捷方式启动时，工作目录可能不一样）
    const QString cwd = QDir::cleanPath(QDir::currentPath());
    if (cwd.compare(exeDir, Qt::CaseInsensitive) != 0)
        list << cwd + QLatin1Char('/') + kFileName;

    // 开发阶段回落到源码目录（打包到别的机器上时这个路径通常不存在）
    const QString source = QDir::cleanPath(QStringLiteral(EXAMS_SOURCE_DIR));
    if (!list.contains(source + QLatin1Char('/') + kFileName, Qt::CaseInsensitive))
        list << source + QLatin1Char('/') + kFileName;

    return list;
}

QString examFilePrimaryPath()
{
    return examPathCandidates().value(0);
}

QString soundsDirectory()
{
    const QStringList candidates = {
        QCoreApplication::applicationDirPath() + QStringLiteral("/Sounds"),
        QStringLiteral(EXAMS_SOURCE_DIR "/Sounds"),
    };
    for (const QString &dir : candidates) {
        if (QDir(dir).exists())
            return QDir::cleanPath(dir);
    }
    return QString();
}

// ------------------------------------------------------------------ 读取

ExamFile loadExamFile(const QString &path)
{
    ExamFile result;
    result.info.candidates << path;

    const QFileInfo info(path);
    if (!info.exists()) {
        result.errorCode = examcode::NotFound;
        result.errorDetail = QStringLiteral("路径不存在：%1").arg(path);
    } else if (!info.isFile()) {
        result.errorCode = examcode::NotAFile;
        result.errorDetail = QStringLiteral("路径存在但不是文件：%1").arg(path);
    } else {
        result.info.usedPath = path;
        result.info.fileSize = info.size();
        result.info.fileModified = info.lastModified().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
        result.info.suspicious = findSuspiciousFiles(info.absolutePath());

        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            result.errorCode = examcode::OpenFailed;
            result.errorDetail = QStringLiteral("打开失败：%1\n系统提示：%2")
                                     .arg(path, file.errorString());
        } else {
            const QByteArray raw = file.readAll();
            file.close();

            QJsonParseError parseError;
            const QJsonDocument doc = QJsonDocument::fromJson(raw, &parseError);
            if (parseError.error != QJsonParseError::NoError) {
                // 把字节偏移换算成行列号，方便直接定位
                const int offset = qMin(parseError.offset, int(raw.size()));
                const int line = raw.left(offset).count('\n') + 1;
                const int lastBreak = raw.lastIndexOf('\n', offset - 1);
                const int column = offset - lastBreak;
                result.errorCode = examcode::ParseFailed;
                result.errorDetail = QStringLiteral("JSON 解析失败：%1\n位置：第 %2 行 第 %3 列\n文件：%4")
                                         .arg(parseError.errorString())
                                         .arg(line)
                                         .arg(column)
                                         .arg(path);
            } else if (!doc.isObject()) {
                result.errorCode = examcode::BadRoot;
                result.errorDetail = QStringLiteral("JSON 顶层不是对象：%1").arg(path);
            } else {
                const QJsonObject root = doc.object();
                result.examName = root.value(QStringLiteral("exam_name")).toString();
                result.themeName = root.value(QStringLiteral("theme")).toString();

                const QJsonObject ringtone = root.value(QStringLiteral("ringtone")).toObject();
                // 相对路径按 exams.json 所在目录解析（默认铃声就写成 Sounds/xxx.wav，
                // 这样装到任何目录都能用）
                const QDir baseDir = QFileInfo(path).absoluteDir();
                const auto resolveRing = [&baseDir](const QString &raw) {
                    const QString value = QDir::fromNativeSeparators(raw.trimmed());
                    if (value.isEmpty() || QDir::isAbsolutePath(value))
                        return value;
                    return QDir::cleanPath(baseDir.absoluteFilePath(value));
                };
                for (const QString &kind : kRingtoneKinds) {
                    const QString ringPath = resolveRing(ringtone.value(kind).toString());
                    if (!ringPath.isEmpty())
                        result.ringtone.insert(kind, ringPath);
                }
                // 兼容旧版：老的 "warning" 就是 5 分钟提醒
                if (!result.ringtone.contains(QStringLiteral("warning5"))) {
                    const QString legacy = resolveRing(
                        ringtone.value(QStringLiteral("warning")).toString());
                    if (!legacy.isEmpty())
                        result.ringtone.insert(QStringLiteral("warning5"), legacy);
                }
                // 被停用的铃声
                const QJsonArray disabledArray =
                    ringtone.value(QStringLiteral("disabled")).toArray();
                for (const QJsonValue &value : disabledArray) {
                    const QString kind = value.toString();
                    if (kRingtoneKinds.contains(kind))
                        result.ringtoneDisabled.insert(kind);
                }

                const QJsonValue examsValue = root.value(QStringLiteral("exams"));
                if (!examsValue.isArray()) {
                    result.errorCode = examcode::NoExamArray;
                    result.errorDetail = QStringLiteral("缺少 exams 数组：%1").arg(path);
                } else {
                    const QJsonArray array = examsValue.toArray();
                    QStringList skippedReasons;
                    for (int i = 0; i < array.size(); ++i) {
                        const QJsonValue item = array.at(i);
                        if (!item.isObject()) {
                            ++result.skippedCount;
                            skippedReasons << QStringLiteral("第 %1 条不是对象").arg(i + 1);
                            continue;
                        }
                        const QJsonObject object = item.toObject();
                        const QString subject =
                            object.value(QStringLiteral("subject")).toString().trimmed();
                        const QDateTime start = QDateTime::fromString(
                            object.value(QStringLiteral("start")).toString().trimmed(),
                            kTimeFormat);
                        const QDateTime end = QDateTime::fromString(
                            object.value(QStringLiteral("end")).toString().trimmed(),
                            kTimeFormat);

                        if (subject.isEmpty() || !start.isValid() || !end.isValid()
                            || end <= start) {
                            ++result.skippedCount;
                            skippedReasons << QStringLiteral(
                                                  "第 %1 条（科目/时间格式/时间先后不对）")
                                                  .arg(i + 1);
                            continue;
                        }
                        result.exams.append(Exam{subject, start, end});
                    }

                    std::sort(result.exams.begin(), result.exams.end(),
                              [](const Exam &a, const Exam &b) { return a.start < b.start; });

                    if (result.skippedCount > 0 && !result.exams.isEmpty()) {
                        result.errorCode = examcode::Skipped;   // 警告级，界面照常显示
                        result.errorDetail = QStringLiteral("被跳过的条目：\n  ")
                                             + skippedReasons.join(QStringLiteral("\n  "));
                    } else if (result.exams.isEmpty()) {
                        result.errorCode = examcode::NoExams;   // 警告级
                        result.errorDetail = QStringLiteral("exams 数组里没有有效条目：%1").arg(path);
                    }
                }
            }
        }
    }

    if (result.info.suspicious.isEmpty()) {
        // 没找到文件时，也要看看第一候选所在目录里有没有"名字很像"的文件
        for (const QString &candidate : result.info.candidates) {
            const QStringList found = findSuspiciousFiles(QFileInfo(candidate).absolutePath());
            if (!found.isEmpty()) {
                result.info.suspicious = found;
                break;
            }
        }
    }

    // 界面顶部显示的一句话（带错误码）
    if (examcode::isFatal(result.errorCode)) {
        result.errorText = QStringLiteral("无法读取 exams.json（%1）")
                               .arg(examcode::tag(result.errorCode));
    } else if (result.errorCode == examcode::Skipped) {
        result.errorText = QStringLiteral("%1 条考试数据无效（%2）")
                               .arg(result.skippedCount)
                               .arg(examcode::tag(result.errorCode));
    } else if (result.errorCode == examcode::NoExams) {
        result.errorText = QStringLiteral("没有有效考试数据（%1）")
                               .arg(examcode::tag(result.errorCode));
    }
    return result;
}

ExamFile loadExamFileAuto()
{
    ExamFile result;
    result.info.candidates = examPathCandidates();

    // 按优先级找第一个存在的文件
    QString chosen;
    for (const QString &candidate : result.info.candidates) {
        if (QFileInfo(candidate).exists()) {
            chosen = candidate;
            break;
        }
    }
    if (chosen.isEmpty()) {
        result.errorCode = examcode::NotFound;
        result.errorDetail = QStringLiteral("以下路径都不存在：\n  ")
                             + result.info.candidates.join(QStringLiteral("\n  "));
        for (const QString &candidate : result.info.candidates) {
            const QStringList found = findSuspiciousFiles(QFileInfo(candidate).absolutePath());
            if (!found.isEmpty()) {
                result.info.suspicious = found;
                break;
            }
        }
        result.errorText = QStringLiteral("无法读取 exams.json（%1）")
                               .arg(examcode::tag(result.errorCode));
        return result;
    }

    ExamFile loaded = loadExamFile(chosen);
    loaded.info.candidates = result.info.candidates;   // 保留完整查找列表
    return loaded;
}

QVector<Exam> loadExams(const QString &path, QString *errorText)
{
    const ExamFile file = loadExamFile(path);
    if (errorText)
        *errorText = file.errorText;
    return file.exams;
}

bool saveThemeName(const QString &path, const QString &themeName, QString *errorText)
{
    const auto fail = [errorText](const QString &why) {
        if (errorText)
            *errorText = why;
        return false;
    };

    QFile existing(path);
    if (!existing.open(QIODevice::ReadOnly)) {
        return fail(QStringLiteral("打不开 %1：%2").arg(path, existing.errorString()));
    }
    const QByteArray raw = existing.readAll();
    existing.close();

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(raw, &parseError);
    if (parseError.error != QJsonParseError::NoError)
        return fail(QStringLiteral("exams.json 解析失败：%1").arg(parseError.errorString()));
    if (!doc.isObject())
        return fail(QStringLiteral("exams.json 顶层不是对象，无法保存主题"));

    // 只替换 theme，exam_name / exams / ringtone 以及其它未知字段全部原样保留。
    QJsonObject root = doc.object();
    root.insert(QStringLiteral("theme"), themeName);

    QSaveFile output(path);
    if (!output.open(QIODevice::WriteOnly))
        return fail(QStringLiteral("无法写入 %1：%2").arg(path, output.errorString()));

    const QByteArray data = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (output.write(data) != data.size())
        return fail(QStringLiteral("写入不完整：%1").arg(output.errorString()));
    if (!output.commit())
        return fail(QStringLiteral("保存失败：%1").arg(output.errorString()));
    return true;
}

bool saveExamEnd(const QString &path, const QString &subject, const QDateTime &start,
                 const QDateTime &newEnd, QString *errorText)
{
    const auto fail = [errorText](const QString &why) {
        if (errorText)
            *errorText = why;
        return false;
    };

    QFile existing(path);
    if (!existing.open(QIODevice::ReadOnly))
        return fail(QStringLiteral("打不开 %1：%2").arg(path, existing.errorString()));
    const QByteArray raw = existing.readAll();
    existing.close();

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(raw, &parseError);
    if (parseError.error != QJsonParseError::NoError)
        return fail(QStringLiteral("exams.json 解析失败：%1").arg(parseError.errorString()));
    if (!doc.isObject())
        return fail(QStringLiteral("exams.json 顶层不是对象，无法保存延时"));

    QJsonObject root = doc.object();
    QJsonArray exams = root.value(QStringLiteral("exams")).toArray();
    const QString startText = start.toString(kTimeFormat);
    bool matched = false;
    for (int i = 0; i < exams.size(); ++i) {
        QJsonObject exam = exams.at(i).toObject();
        if (exam.value(QStringLiteral("subject")).toString() != subject
            || exam.value(QStringLiteral("start")).toString() != startText) {
            continue;
        }
        exam.insert(QStringLiteral("end"), newEnd.toString(kTimeFormat));
        exams.replace(i, exam);
        matched = true;
        break;
    }
    if (!matched)
        return fail(QStringLiteral("在 exams.json 里找不到这场考试（%1 %2）")
                        .arg(subject, startText));
    root.insert(QStringLiteral("exams"), exams);

    QSaveFile output(path);
    if (!output.open(QIODevice::WriteOnly))
        return fail(QStringLiteral("无法写入 %1：%2").arg(path, output.errorString()));
    const QByteArray data = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (output.write(data) != data.size())
        return fail(QStringLiteral("写入不完整：%1").arg(output.errorString()));
    if (!output.commit())
        return fail(QStringLiteral("保存失败：%1").arg(output.errorString()));
    return true;
}

// ------------------------------------------------------------------ 诊断

QString diagnosticLogPath()
{
    return QDir::cleanPath(QCoreApplication::applicationDirPath()
                           + QStringLiteral("/exam_clock_qt.log"));
}

QString buildDiagnosticText(const ExamFile &file)
{
    QStringList lines;
    lines << QStringLiteral("考试时钟 · 文件诊断")
          << QStringLiteral("──────────────────────────────")
          << QStringLiteral("时间      : %1").arg(
                 QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")))
          << QStringLiteral("程序      : %1").arg(QCoreApplication::applicationFilePath())
          << QStringLiteral("版本      : %1").arg(appversion::text())
          << QStringLiteral("工作目录  : %1").arg(QDir::currentPath())
          << QStringLiteral("Qt 版本   : %1").arg(QString::fromLatin1(qVersion()))
          << QStringLiteral("结果      : %1  %2")
                 .arg(examcode::tag(file.errorCode), examcode::summary(file.errorCode));

    if (!file.info.usedPath.isEmpty()) {
        lines << QStringLiteral("实际使用  : %1").arg(file.info.usedPath);
        if (file.info.fileSize >= 0) {
            lines << QStringLiteral("文件大小  : %1 字节    修改时间: %2")
                         .arg(file.info.fileSize)
                         .arg(file.info.fileModified);
        }
    }

    lines << QString() << QStringLiteral("查找顺序（先找到的优先）：");
    for (int i = 0; i < file.info.candidates.size(); ++i) {
        const QString &candidate = file.info.candidates.at(i);
        const QFileInfo fi(candidate);
        lines << QStringLiteral("  %1. %2    [%3]")
                     .arg(i + 1)
                     .arg(candidate)
                     .arg(fi.exists() ? QStringLiteral("存在") : QStringLiteral("不存在"));
    }

    if (!file.info.suspicious.isEmpty()) {
        lines << QString() << QStringLiteral("⚠ 同目录里名字相近的文件（很可能是扩展名问题）：");
        for (const QString &item : file.info.suspicious)
            lines << QStringLiteral("    %1").arg(item);
        lines << QStringLiteral("    Windows 默认隐藏扩展名，exams.json 可能实际叫 exams.json.txt");
    }

    if (!file.errorDetail.isEmpty())
        lines << QString() << QStringLiteral("详情：") << file.errorDetail;

    if (!file.exams.isEmpty())
        lines << QString() << QStringLiteral("已读取 %1 场考试").arg(file.exams.size());

    const QString advice = examcode::advice(file.errorCode);
    if (!advice.isEmpty())
        lines << QString() << QStringLiteral("排查建议：") << advice;

    lines << QString() << QStringLiteral("诊断日志：%1").arg(diagnosticLogPath());
    return lines.join(QLatin1Char('\n'));
}

void rotateLogIfNeeded(const QString &path, qint64 maxBytes, int backups)
{
    if (path.isEmpty() || maxBytes <= 0 || backups < 0)
        return;

    const QFileInfo info(path);
    if (!info.exists() || !info.isFile() || info.size() < maxBytes)
        return;

    if (backups == 0) {
        QFile::resize(path, 0);
        return;
    }

    // 先把最老的删掉，再依次把 .i 挪到 .i+1，最后把当前日志改名成 .1。
    // 任何一步失败都不抛错：日志轮转失败不应该影响考试时钟本身。
    for (int i = backups; i >= 1; --i) {
        const QString target = path + QStringLiteral(".%1").arg(i);
        if (i == backups) {
            QFile::remove(target);
            continue;
        }
        const QString source = path + QStringLiteral(".%1").arg(i);
        QFile::remove(target);
        QFile::rename(source, target);
    }
    QFile::remove(path + QStringLiteral(".1"));
    QFile::rename(path, path + QStringLiteral(".1"));
}

void writeDiagnosticLog(const ExamFile &file)
{
    QString path = diagnosticLogPath();
    rotateLogIfNeeded(path);
    QFile log(path);
    if (!log.open(QIODevice::Append | QIODevice::Text)) {
        path = QDir::tempPath() + QStringLiteral("/exam_clock_qt.log");
        rotateLogIfNeeded(path);
        log.setFileName(path);
        if (!log.open(QIODevice::Append | QIODevice::Text))
            return;
    }

    QTextStream out(&log);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    out.setCodec("UTF-8");
#else
    out.setEncoding(QStringConverter::Utf8);
#endif
    const QString stamp =
        QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    if (file.errorCode == examcode::Ok) {
        out << QStringLiteral("[%1] OK   %2   %3 场考试\n")
                   .arg(stamp, file.info.usedPath)
                   .arg(file.exams.size());
    } else {
        out << QStringLiteral("[%1] %2  %3\n%4\n")
                   .arg(stamp, examcode::tag(file.errorCode),
                        examcode::summary(file.errorCode), buildDiagnosticText(file));
    }
    out.flush();
}

void writeEventLog(const QString &line)
{
    QString path = diagnosticLogPath();
    rotateLogIfNeeded(path);
    QFile log(path);
    if (!log.open(QIODevice::Append | QIODevice::Text)) {
        path = QDir::tempPath() + QStringLiteral("/exam_clock_qt.log");
        rotateLogIfNeeded(path);
        log.setFileName(path);
        if (!log.open(QIODevice::Append | QIODevice::Text))
            return;
    }

    QTextStream out(&log);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    out.setCodec("UTF-8");
#else
    out.setEncoding(QStringConverter::Utf8);
#endif
    const QString stamp =
        QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    out << QStringLiteral("[%1] %2\n").arg(stamp, line);
    out.flush();
}

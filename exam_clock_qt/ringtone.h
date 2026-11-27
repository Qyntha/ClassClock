#pragma once

#include <QHash>
#include <QSet>
#include <QString>

// 考试铃声：五种场景 start / warning30 / warning15 / warning5 / end。
// Windows 下用系统原生的 PlaySound（异步、立即返回、不阻塞 UI），
// 其他平台静默跳过（返回 false），保证代码可移植。
class Ringtone
{
public:
    // 设置三个场景的 wav 路径（kind -> path），可以只设一部分
    void setPaths(const QHash<QString, QString> &paths);

    // 被"停用"的场景：即使有路径也不播放
    void setDisabled(const QSet<QString> &disabled);

    // 播放指定场景；没有配置或播放失败返回 false
    bool play(const QString &kind);

    // 立即停止当前正在播放的铃声（用于「停止试听」和关闭窗口）
    void stop();

    QString pathOf(const QString &kind) const { return m_paths.value(kind); }
    bool available(const QString &kind) const { return !m_paths.value(kind).isEmpty(); }

private:
    QHash<QString, QString> m_paths;
    QSet<QString> m_disabled;
};

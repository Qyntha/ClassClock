#include "ringtone.h"

#include <QDebug>

#ifdef Q_OS_WIN
// windows.h 的 min/max 宏会和 std::min 打架，先关掉
#  define WIN32_LEAN_AND_MEAN
#  define NOMINMAX
#  include <windows.h>
#  include <mmsystem.h>       // PlaySound
#endif

void Ringtone::setPaths(const QHash<QString, QString> &paths)
{
    m_paths = paths;
}

void Ringtone::setDisabled(const QSet<QString> &disabled)
{
    m_disabled = disabled;
}

bool Ringtone::play(const QString &kind)
{
    if (m_disabled.contains(kind))
        return false;               // 被用户停用
    const QString path = m_paths.value(kind);
    if (path.isEmpty())
        return false;

#ifdef Q_OS_WIN
    // SND_ASYNC   : 立即返回，不阻塞调用线程（也就是 UI 线程）
    // SND_NODEFAULT: 文件读不了时保持安静，不要退化成系统默认提示音
    // SND_FILENAME: path 是文件名而不是内存里的波形数据
    const BOOL ok = ::PlaySoundW(reinterpret_cast<LPCWSTR>(path.utf16()), nullptr,
                                 SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
    if (!ok)
        qWarning() << "PlaySound 播放失败（文件不存在或不是 wav）:" << path;
    return ok != FALSE;
#else
    Q_UNUSED(path);
    return false;
#endif
}

void Ringtone::stop()
{
#ifdef Q_OS_WIN
    // PlaySound(nullptr, ...) 会停止当前由 PlaySound 播放的声音
    ::PlaySoundW(nullptr, nullptr, 0);
#endif
}

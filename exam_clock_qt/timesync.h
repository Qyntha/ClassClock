#pragma once

#include <QDateTime>
#include <QElapsedTimer>
#include <QNetworkAccessManager>
#include <QObject>
#include <QTimer>

class QNetworkReply;

// 网络授时：用 HTTPS 服务器的 Date 响应头校正本机时钟。
//
// 为什么不直接用 NTP/UDP 123：不少考场网络只放行 80/443，UDP 123 常被屏蔽；
// HTTPS Date 头虽然只有秒级精度，但足够把“整秒显示”对齐到正确时间，且穿代理更稳。
//
// 内部用 QElapsedTimer 维护单调递增的时间轴：网络同步时把基准重置为
// “服务器时间”，之后不再受 Windows 系统时钟被 NTP/手动调整造成的跳变影响。
//
// 同步偏差不是瞬间跳到目标时间，而是在 kSlewMs 内线性追平，避免大屏上
// 出现“秒数突然跳 1~2 秒”的观感。
class TimeSync : public QObject
{
    Q_OBJECT

public:
    explicit TimeSync(QObject *parent = nullptr);

    // 当前校正后的本地时间；未同步过时等同 QDateTime::currentDateTime()。
    QDateTime now() const;

    qint64 offsetMs() const { return m_offsetMs; }
    bool hasFix() const { return m_hasFix; }

    void start();

signals:
    // ok=false 时 detail 是最后一次失败原因；offsetMs 为最近一次有效偏差。
    void syncFinished(bool ok, qint64 offsetMs, const QString &detail);

private:
    void requestNext();
    void requestOne();
    void handleReply(QNetworkReply *reply);
    void failAll(const QString &reason);
    void schedulePeriodic();

    QNetworkAccessManager m_network;
    QTimer m_periodicTimer;
    QTimer m_retryTimer;

    QElapsedTimer m_elapsed;
    QElapsedTimer m_requestRtt;
    QDateTime m_base;

    qint64 m_offsetMs = 0;
    int m_attempt = 0;
    bool m_started = false;
    bool m_requestActive = false;
    bool m_hasFix = false;
    qint64 m_slewDeltaMs = 0;
    qint64 m_slewStartElapsedMs = 0;
    QString m_lastFailureDetail;
    QString m_failureDetails;
};

#include "timesync.h"

#include <QNetworkReply>
#include <QNetworkRequest>
#include <QStringList>
#include <QUrl>

#include <algorithm>

namespace {
const char *const kTimeUrls[] = {
    "https://www.baidu.com/",
    "https://www.qq.com/",
    "https://www.microsoft.com/",
};

constexpr int kRequestTimeoutMs = 10000;
constexpr int kPeriodicSyncMs = 30 * 60 * 1000;
constexpr int kRetrySyncMs = 10 * 60 * 1000;
constexpr qint64 kMaxSaneOffsetMs = 24LL * 60 * 60 * 1000;
constexpr qint64 kSlewMs = 5000;
} // namespace

TimeSync::TimeSync(QObject *parent)
    : QObject(parent)
{
    m_base = QDateTime::currentDateTime();
    m_elapsed.start();

    m_periodicTimer.setSingleShot(true);
    m_retryTimer.setSingleShot(true);
    connect(&m_periodicTimer, &QTimer::timeout, this, &TimeSync::requestNext);
    connect(&m_retryTimer, &QTimer::timeout, this, &TimeSync::requestNext);
}

QDateTime TimeSync::now() const
{
    if (!m_base.isValid() || !m_elapsed.isValid())
        return QDateTime::currentDateTime();
    const qint64 elapsed = m_elapsed.elapsed();
    qint64 slew = 0;
    if (m_slewDeltaMs != 0) {
        const qint64 age = elapsed - m_slewStartElapsedMs;
        if (age < kSlewMs)
            slew = m_slewDeltaMs * (kSlewMs - age) / kSlewMs;
    }
    return m_base.addMSecs(elapsed + slew);
}

void TimeSync::start()
{
    if (m_started)
        return;
    m_started = true;
    m_base = QDateTime::currentDateTime();
    m_elapsed.restart();
    m_failureDetails.clear();
    m_lastFailureDetail.clear();
    requestNext();
}

void TimeSync::requestNext()
{
    if (m_requestActive)
        return;
    m_attempt = 0;
    requestOne();
}

void TimeSync::requestOne()
{
    const int count = int(sizeof(kTimeUrls) / sizeof(kTimeUrls[0]));
    if (m_attempt >= count) {
        failAll(QStringLiteral("授时服务器均不可达"));
        return;
    }

    const QString urlText = QString::fromLatin1(kTimeUrls[m_attempt++]);
    QNetworkRequest request{QUrl(urlText)};
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    // 部分考场网络/代理对 HTTP/2 协商较慢，强制 HTTP/1.1 更稳。
    request.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
    request.setRawHeader("User-Agent", "ExamClock/1.1.010");
    request.setRawHeader("Cache-Control", "no-cache");

    m_requestRtt.start();
    QNetworkReply *reply = m_network.head(request);
    m_requestActive = true;

    // 不依赖 Qt 的 transferTimeout 版本差异，自己兜底中断。
    QTimer::singleShot(kRequestTimeoutMs, reply, [reply] { reply->abort(); });
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        handleReply(reply);
    });
}

void TimeSync::handleReply(QNetworkReply *reply)
{
    m_requestActive = false;

    const QString dateText = QString::fromLatin1(reply->rawHeader("Date")).trimmed();
    // 有些服务器返回 "... GMT"，Qt 的 RFC2822 解析对 GMT 支持不稳定，
    // 统一换成 RFC2822 标准的 "+0000" 再解析。
    QString normalizedDate = dateText;
    if (normalizedDate.endsWith(QStringLiteral("GMT"), Qt::CaseInsensitive)) {
        normalizedDate.chop(3);
        normalizedDate += QStringLiteral("+0000");
    }
    const QDateTime serverDate =
        QDateTime::fromString(normalizedDate, Qt::RFC2822Date);
    const qint64 rttMs = m_requestRtt.isValid() ? m_requestRtt.elapsed() : 0;

    if (!serverDate.isValid()) {
        const QVariant status =
            reply->attribute(QNetworkRequest::HttpStatusCodeAttribute);
        m_lastFailureDetail =
            QStringLiteral("%1: %2（HTTP %3，Date=[%4]）")
                .arg(QUrl(reply->url()).host(),
                     reply->errorString(),
                     status.isValid() ? status.toString() : QStringLiteral("无"),
                     dateText);
        m_failureDetails += (m_failureDetails.isEmpty() ? QString() : QStringLiteral("；"))
                            + m_lastFailureDetail;
        reply->deleteLater();
        requestOne();
        return;
    }

    // RFC 2822 的 GMT 时间应被解析成 UTC；保险起见统一转 UTC。
    const QDateTime serverUtc = serverDate.toUTC();

    // Date 头只有整秒精度（例如 12:00:00），实际发送时刻在 12:00:00.000~.999；
    // 加 500ms 作为期望值。
    //
    // 注意：这里不再加 RTT/2。窗口初次显示/首帧渲染时事件循环可能被阻塞几秒，
    // QElapsedTimer 测到的“RTT”会把这段主线程卡顿算进去；再补偿 RTT/2 会让
    // 时钟一次性快进 2~3 秒，反而制造跳秒。Date 本身已足够（误差 <1s + 网络单程）。
    const qint64 serverAtReceiveMs = serverUtc.toMSecsSinceEpoch() + 500;
    const QDateTime localNow = QDateTime::currentDateTime();
    const qint64 offsetMs = serverAtReceiveMs - localNow.toMSecsSinceEpoch();

    if (qAbs(offsetMs) > kMaxSaneOffsetMs) {
        m_lastFailureDetail =
            QStringLiteral("%1: 偏差异常 %2 ms")
                .arg(QUrl(reply->url()).host())
                .arg(offsetMs);
        reply->deleteLater();
        requestOne();
        return;
    }

    m_hasFix = true;

    // 不用“base 直接跳到服务器时间”，而是让当前偏差在 5 秒内线性归零。
    // now() 在同步瞬间仍返回当前值，随后逐渐追到服务器时间，避免大屏跳秒。
    const QDateTime current = now();
    const qint64 elapsed = m_elapsed.elapsed();
    const qint64 displayDelta = serverAtReceiveMs - current.toMSecsSinceEpoch();
    m_slewDeltaMs = displayDelta;
    m_slewStartElapsedMs = elapsed;
    // 让 p=0 时 newBase + elapsed + delta == current，p=1 时收敛到目标。
    m_base = current.addMSecs(-(elapsed + displayDelta));
    m_offsetMs = displayDelta;

    m_retryTimer.stop();
    m_failureDetails.clear();
    m_lastFailureDetail.clear();
    schedulePeriodic();

    const QString detail = QStringLiteral("服务器 %1，偏差 %2 ms（RTT %3 ms）")
                               .arg(QUrl(reply->url()).host())
                               .arg(displayDelta)
                               .arg(rttMs);
    emit syncFinished(true, displayDelta, detail);
    reply->deleteLater();
}

void TimeSync::failAll(const QString &reason)
{
    m_hasFix = false;
    m_retryTimer.start(kRetrySyncMs);
    const QString detail = m_failureDetails.isEmpty()
                               ? reason
                               : reason + QStringLiteral("；") + m_failureDetails;
    m_failureDetails.clear();
    m_lastFailureDetail.clear();
    emit syncFinished(false, m_offsetMs, detail);
}

void TimeSync::schedulePeriodic()
{
    m_periodicTimer.start(kPeriodicSyncMs);
}

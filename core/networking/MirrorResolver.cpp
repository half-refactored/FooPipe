#include "core/networking/MirrorResolver.h"

#include <QEventLoop>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrl>

namespace
{
struct Answer
{
    int status = 0;
    QUrl location;
};

// Sends one request without following redirects and returns as soon as the
// status line and headers are in; the body is never downloaded.
Answer ask(QNetworkAccessManager& manager, const QUrl& url, bool rangeProbe, int timeoutMs)
{
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("FooPipe"));
    if (rangeProbe) {
        request.setRawHeader("Range", "bytes=0-0");
    }
    QNetworkReply* reply = rangeProbe ? manager.get(request) : manager.head(request);

    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    QObject::connect(reply, &QNetworkReply::metaDataChanged, &loop, &QEventLoop::quit);
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    timer.start(timeoutMs);
    if (!reply->isFinished()) {
        loop.exec();
    }

    Answer answer;
    answer.status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QUrl location = reply->header(QNetworkRequest::LocationHeader).toUrl();
    if (location.isValid() && !location.isEmpty()) {
        answer.location = url.resolved(location);
    }
    QObject::disconnect(reply, nullptr, &loop, nullptr);
    reply->abort();
    delete reply;
    return answer;
}
}

bool foopipe::net::needsMirrorCheck(const QString& url)
{
    return QUrl(url).host().compare(QStringLiteral("cdn.media.ccc.de"), Qt::CaseInsensitive) == 0;
}

QString foopipe::net::resolveWorkingMirror(const QString& url, int attempts, int timeoutMs)
{
    QNetworkAccessManager manager;
    const QUrl start(url);
    for (int attempt = 0; attempt < attempts; ++attempt) {
        const Answer redirector = ask(manager, start, false, timeoutMs);
        if (redirector.status >= 200 && redirector.status < 300) {
            return url; // served directly, nothing to resolve
        }
        if (redirector.status < 300 || redirector.status >= 400 || redirector.location.isEmpty()) {
            continue; // no answer or no redirect: ask again
        }
        const Answer mirror = ask(manager, redirector.location, true, timeoutMs);
        if (mirror.status == 200 || mirror.status == 206) {
            return redirector.location.toString();
        }
    }
    return url;
}

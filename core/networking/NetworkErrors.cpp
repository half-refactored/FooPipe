#include "NetworkErrors.h"

#include <QRegularExpression>
#include <QStringList>

namespace foopipe::net
{
bool isConnectionError(const QString& raw)
{
    static const QStringList markers = {
        QStringLiteral("name resolution"),
        QStringLiteral("Name or service not known"),
        QStringLiteral("nodename nor servname"),
        QStringLiteral("Network is unreachable"),
        QStringLiteral("No route to host"),
        QStringLiteral("Connection refused"),
        QStringLiteral("Connection timed out"),
        QStringLiteral("timed out"),
        QStringLiteral("Network unreachable"),
        QStringLiteral("Network access is disabled"),
    };
    for (const QString& marker : markers) {
        if (raw.contains(marker, Qt::CaseInsensitive)) {
            return true;
        }
    }
    // Qt: "Host api.media.ccc.de not found"
    static const QRegularExpression hostNotFound(QStringLiteral("Host \\S+ not found"));
    return hostNotFound.match(raw).hasMatch();
}

QString friendlyError(const QString& raw)
{
    if (raw.trimmed().isEmpty()) {
        return raw;
    }
    if (isConnectionError(raw)) {
        return QStringLiteral("No internet connection. Check Wi-Fi or mobile data, then search again.");
    }
    QString text = raw.trimmed().section(QLatin1Char('\n'), 0, 0).trimmed();
    if (text.startsWith(QStringLiteral("ERROR: "))) {
        text = text.mid(7);
    }
    if (text.size() > 160) {
        text = text.left(157) + QStringLiteral("…");
    }
    return text;
}
}

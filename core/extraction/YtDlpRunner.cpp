#include "core/extraction/YtDlpRunner.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>

namespace
{
QString appDir()
{
    return QCoreApplication::instance() ? QCoreApplication::applicationDirPath() : QString();
}

QString bundledFile(const QString& relativePath)
{
    const QString dir = appDir();
    if (dir.isEmpty()) {
        return {};
    }
    const QFileInfo info(dir + QLatin1Char('/') + relativePath);
    return info.isFile() && info.isExecutable() ? info.absoluteFilePath() : QString();
}

QString cacheDir()
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if (dir.isEmpty()) {
        dir = QDir::tempPath() + QStringLiteral("/foopipe");
    }
    QDir().mkpath(dir);
    return dir;
}
}

QString YtDlpRunner::program()
{
    const QString bundled = bundledFile(QStringLiteral("yt-dlp/yt-dlp"));
    return bundled.isEmpty() ? QStringLiteral("yt-dlp") : bundled;
}

QStringList YtDlpRunner::baseArguments()
{
    QStringList arguments {
        QStringLiteral("--ignore-config"),
        QStringLiteral("--no-warnings"),
        QStringLiteral("--cache-dir"),
        cacheDir() + QStringLiteral("/yt-dlp"),
    };

    const QString deno = bundledFile(QStringLiteral("deno"));
    if (!deno.isEmpty()) {
        arguments << QStringLiteral("--js-runtimes") << QStringLiteral("deno:") + deno;
    }

    const QString plugins = appDir() + QStringLiteral("/yt-dlp-plugins");
    if (!appDir().isEmpty() && QFileInfo(plugins).isDir()) {
        arguments << QStringLiteral("--plugin-dirs") << plugins;
    }
    return arguments;
}

void YtDlpRunner::pruneChallengeCache(const QString& ytDlpCacheDir, int keep)
{
    QDir dir(ytDlpCacheDir + QStringLiteral("/challenge-solver"));
    if (!dir.exists()) {
        return;
    }
    const QFileInfoList players = dir.entryInfoList(
        QStringList { QStringLiteral("player*") }, QDir::Files, QDir::Time);
    for (int i = keep; i < players.size(); ++i) {
        QFile::remove(players.at(i).absoluteFilePath());
    }
}

YtDlpResult YtDlpRunner::run(const QStringList& arguments, int timeoutMs, const QString& timeoutMessage)
{
    YtDlpResult result;

    const QString cache = cacheDir();
    pruneChallengeCache(cache + QStringLiteral("/yt-dlp"));
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("DENO_DIR"), cache + QStringLiteral("/deno"));
    environment.insert(QStringLiteral("DENO_NO_UPDATE_CHECK"), QStringLiteral("1"));
    environment.insert(QStringLiteral("XDG_CACHE_HOME"), cache);
    environment.insert(QStringLiteral("TMPDIR"), cache);

    QProcess process;
    process.setProcessChannelMode(QProcess::SeparateChannels);
    process.setProcessEnvironment(environment);
    process.setWorkingDirectory(cache);
    process.start(program(), baseArguments() + arguments);

    if (!process.waitForStarted(5000)) {
        result.errorMessage = QStringLiteral("Could not start yt-dlp: ") + process.errorString();
        return result;
    }
    if (!process.waitForFinished(timeoutMs)) {
        process.kill();
        process.waitForFinished(1000);
        result.errorMessage = timeoutMessage;
        return result;
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        const QString details = QString::fromLocal8Bit(process.readAllStandardError()).trimmed();
        result.errorMessage = details.isEmpty()
            ? QStringLiteral("yt-dlp exited with code ") + QString::number(process.exitCode())
            : details;
        return result;
    }

    result.ok = true;
    result.output = process.readAllStandardOutput();
    return result;
}

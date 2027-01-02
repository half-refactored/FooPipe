#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

struct YtDlpResult
{
    bool ok = false;
    QByteArray output;
    QString errorMessage;
};

// Runs yt-dlp and returns its stdout.
//
// On Ubuntu Touch the AppArmor sandbox only allows executing programs that ship
// inside the click package, so a bundled build is preferred:
//   <app dir>/yt-dlp/yt-dlp   (official standalone yt-dlp build)
//   <app dir>/deno            (JS runtime yt-dlp needs for full YouTube support)
// When no bundled build exists (desktop development), "yt-dlp" from PATH is used.
// Caches are kept under the app's own writable cache directory.
// <app dir>/yt-dlp-plugins holds FooPipe's yt-dlp plugin that keeps the
// preprocessed YouTube player between runs (#24).
class YtDlpRunner
{
public:
    static QString program();
    static QStringList baseArguments();
    // Deletes all but the `keep` newest cached players in yt-dlp's
    // challenge-solver cache (about 5 MB each).
    static void pruneChallengeCache(const QString& ytDlpCacheDir, int keep = 2);
    static YtDlpResult run(const QStringList& arguments, int timeoutMs, const QString& timeoutMessage);
};

#pragma once

#include <QString>

namespace foopipe::net
{
// Turns a raw error (Qt network error, yt-dlp output) into something a user
// can act on: connection problems become "No internet connection…", other
// errors are cut to their first line and at most 160 characters.
QString friendlyError(const QString& raw);

// True if the error means the device could not reach the server at all.
bool isConnectionError(const QString& raw);
}

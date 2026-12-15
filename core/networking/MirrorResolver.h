#pragma once

#include <QString>

namespace foopipe::net
{
// cdn.media.ccc.de serves no files itself: it redirects every request to a
// randomly chosen mirror, and now and then that mirror doesn't answer. media-
// hub then fails with GST_STREAM_ERROR_FAILED (#58).
bool needsMirrorCheck(const QString& url);

// Follows the redirector's answer itself and checks that the mirror answers
// (a 1-byte range request, aborted as soon as its headers arrive). If it
// doesn't, asks the redirector again – it picks another mirror – up to
// `attempts` times. Returns the working mirror's URL, the original URL when
// it isn't redirected, or the original URL when nothing worked.
// Blocking: call it from a worker thread.
QString resolveWorkingMirror(const QString& url, int attempts = 4, int timeoutMs = 4000);
}

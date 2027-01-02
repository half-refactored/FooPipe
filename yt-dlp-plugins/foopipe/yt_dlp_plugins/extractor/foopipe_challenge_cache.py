# FooPipe: keep yt-dlp's preprocessed YouTube player between runs.
#
# yt-dlp solves YouTube's JS challenges with Deno for every video. Most of
# that time goes into preprocessing YouTube's player script, which is the
# same for all videos until YouTube ships a new player. yt-dlp can cache the
# result but keeps that switched off by default, because the files are large
# (about 5 MB) and it doesn't rotate them. FooPipe switches it on and removes
# all but the newest entries itself (YtDlpRunner::pruneChallengeCache).
#
# On the OnePlus Nord N100 this brings a YouTube extraction from about 11 s
# to about 6.5 s (#24). If a yt-dlp update renames the setting, nothing
# breaks: the plugin just does nothing.
try:
    from yt_dlp.extractor.youtube.jsc._builtin import ejs as _ejs

    if hasattr(_ejs, 'EJSBaseJCP') and hasattr(_ejs.EJSBaseJCP, '_ENABLE_PREPROCESSED_PLAYER_CACHE'):
        _ejs.EJSBaseJCP._ENABLE_PREPROCESSED_PLAYER_CACHE = True
except Exception:
    pass

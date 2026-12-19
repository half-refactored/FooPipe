import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import QtQuick.Window 2.12
import QtMultimedia 5.12

ApplicationWindow {
    id: root
    width: 1100
    height: 720
    minimumWidth: 320
    minimumHeight: 480
    visible: true
    title: foopipeApp.appName + " " + foopipeApp.version
    color: pageBackground

    // Responsive layout, mobile first. The phone layout is the base; wider
    // windows (tablets, desktop, convergence) add to it. Widths in logical px.
    //   compact   < 520        phones
    //   medium    520 – 839    tablets in portrait, small windows
    //   expanded  >= 840       tablets in landscape, desktop monitors
    // See docs/TABLET_SUPPORT.md.
    readonly property int compactMaxWidth: 520
    readonly property int expandedMinWidth: 840
    readonly property bool isCompact: width < compactMaxWidth
    readonly property bool isExpanded: width >= expandedMinWidth
    readonly property string layoutClass: isCompact ? "compact" : (isExpanded ? "expanded" : "medium")

    property string themeMode: foopipeApp.getSetting("theme", "light").toString()
    property bool isTrueBlack: themeMode === "true_black"
    property bool isDarkTheme: themeMode === "dark" || isTrueBlack
    property color pageBackground: isTrueBlack ? "#000000" : (isDarkTheme ? "#111827" : "#f3f6f4")
    property color surfaceBackground: isTrueBlack ? "#000000" : (isDarkTheme ? "#1f2937" : "#ffffff")
    property color panelBackground: isTrueBlack ? "#000000" : (isDarkTheme ? "#18212f" : "#f8faf9")
    property color primaryText: isDarkTheme ? "#f8fafc" : "#172126"
    property color secondaryText: isDarkTheme ? "#cbd5e1" : "#65766f"

    property var searchResults: []
    property var selectedResult: null
    property var searchSuggestions: []
    property var downloadFormats: []
    property string selectedWatchMediaId: ""
    property string watchServiceId: ""
    // When the player last got a new source (see the EndOfMedia guard).
    property double sourceChangedAt: 0
    // A new media was requested and is not playing yet: cover the old
    // picture, which VideoOutput keeps showing until the new one arrives.
    property bool awaitingPlayback: false
    property int selectedFormatIndex: 0
    property string selectedService: "youtube"
    property int activeView: 0

    function runSearch() {
        const query = searchInput.text.trim()
        if (query.length === 0)
            return

        selectedResult = null
        feedQuery = query
        feedPage = 1
        feedHasMore = false
        loadingMore = false
        foopipeApp.searchAsync(selectedService, query, 1)
    }

    // Shown at random while FooPipe waits for a stream, a search or formats.
    readonly property var waitingMessages: [
        "Untangling the internet's tubes…",
        "Asking the servers nicely…",
        "Warming up the pixels…",
        "Feeding the hamsters that run the phone…",
        "Counting to 18 very slowly…",
        "Convincing YouTube we're a real browser…",
        "Polishing the play button…",
        "Teaching electrons to dance…",
        "Brewing a fresh pot of bytes…",
        "Reticulating splines…",
        "Rolling out the red carpet for your video…",
        "Shaking the internet gently…",
        "Waking up the stream from its nap…",
        "Herding packets into a neat line…",
        "Bribing the buffer with cookies…",
        "Tuning the tubes to the right channel…",
        "Adding extra sparkle…",
        "Your phone is thinking really hard…",
        "Dusting off the frames…",
        "Making popcorn while you wait 🍿",
        "Almost there. Probably.",
        "Looking for the remote control…",
        "Solving YouTube's riddle…",
        "Unrolling the film reel…",
        "Aligning the satellites…",
        "Translating JavaScript into patience…",
        "Tickling the server until it laughs…",
        "Good things come to those who wait…",
        "Stretching before the big show…",
        "Charging the flux capacitor…",
        "Calibrating the volume knob we don't have…",
        "Checking under the couch for bits…",
        "Your video is putting its shoes on…",
        "Fetching. Good fetching. Who's a good stream?",
        "Untying knots in the network cable…",
        "Assembling 360 very fine lines…",
        "Negotiating with a cloud…",
        "Turning coffee into code into video…",
        "Opening the curtains…",
        "Hold tight, the hamsters are sprinting…",
        "Penguins are carrying your data across the ice…",
        "One more moment of mystery…"
    ]
    property string waitingMessage: waitingMessages[0]

    function nextWaitingMessage() {
        let next = waitingMessage
        while (next === waitingMessage && waitingMessages.length > 1)
            next = waitingMessages[Math.floor(Math.random() * waitingMessages.length)]
        waitingMessage = next
    }

    Timer {
        interval: 4500
        repeat: true
        triggeredOnStart: true
        running: foopipeApp.workInProgress || awaitingPlayback
        onTriggered: nextWaitingMessage()
    }

    // Autoplay: at the end of a media, play the next playlist item or, outside
    // a playlist, the next feed result. Switchable in the player and settings.
    property bool autoplayEnabled: foopipeApp.getSetting("autoplay", "true").toString() === "true"

    function setAutoplay(on) {
        autoplayEnabled = on
        foopipeApp.setSetting("autoplay", on ? "true" : "false")
    }

    // End-of-media detection. media-hub stops the player at the end (which
    // resets lastPosition) and reports EndOfMedia also when a new source
    // replaces the old one. So keep the last played position separately and
    // count an end only near the duration, not right after a source change,
    // not while something new loads and not after the user pressed Stop.
    property real playedPosition: 0
    property real playedDuration: 0
    property bool endHandled: false
    property bool userStopped: false

    function handleMediaEnd() {
        if (endHandled || userStopped || awaitingPlayback || foopipeApp.workInProgress)
            return
        const nearEnd = playedDuration > 0 && playedPosition >= playedDuration - 5000
        if (!nearEnd || Date.now() - sourceChangedAt < 3000)
            return
        endHandled = true
        if (autoplayEnabled && upNext() !== null) {
            playNextAutomatically()
        } else {
            foopipeApp.stopPlayback()
            if (queueActive && playQueueIndex + 1 >= playQueue.length) {
                showToast("\u2713 Playlist finished: " + playQueueName)
                clearQueue()
            }
        }
    }

    // What autoplay would play next, or null.
    function upNext() {
        if (queueActive)
            return playQueueIndex + 1 < playQueue.length ? playQueue[playQueueIndex + 1] : null
        for (let i = 0; i < searchResults.length; ++i) {
            if (searchResults[i].id === loadedMediaId)
                return i + 1 < searchResults.length ? searchResults[i + 1] : null
        }
        return null
    }

    function playNextAutomatically() {
        if (queueActive) {
            playQueueAt(playQueueIndex + 1)
            return
        }
        const next = upNext()
        if (next) {
            selectedResult = next
            playSelected()
        }
    }

    // "More results" at the end of the feed: next page of the same search.
    property string feedQuery: ""
    property int feedPage: 1
    property bool feedHasMore: false
    property bool loadingMore: false

    function loadMoreResults() {
        if (loadingMore || feedQuery.length === 0)
            return
        loadingMore = true
        foopipeApp.searchAsync(selectedService, feedQuery, feedPage + 1)
    }

    function selectResult(result) {
        selectedResult = result
    }

    function updateSearchSuggestions() {
        const needle = searchInput.text.trim().toLowerCase()
        const suggestions = []
        for (let i = 0; i < foopipeApp.recentSearches.length && suggestions.length < 6; ++i) {
            const item = foopipeApp.recentSearches[i]
            if (needle.length === 0 || item.toLowerCase().indexOf(needle) >= 0)
                suggestions.push(item)
        }
        searchSuggestions = suggestions
    }

    // Results from a playlist carry their own serviceId; feed results use
    // the service that is selected.
    function mediaService(result) {
        return result && result.serviceId ? result.serviceId : selectedService
    }

    function playSelected(keepQueue) {
        if (!selectedResult)
            return
        videoFailed = false
        mediaServiceStuck = false
        audioFallbackTried = false

        if (!keepQueue)
            clearQueue()
        selectedWatchMediaId = selectedResult.id
        watchServiceId = mediaService(selectedResult)
        awaitingPlayback = true
        loadedMediaId = selectedResult.id
        loadedTitle = selectedResult.title || ""
        activeView = 6
        foopipeApp.playMediaAsync(mediaService(selectedResult), selectedResult.id, selectedResult.url)
    }

    // Playlist playback: a copy of the playlist's items, played in order.
    property var playQueue: []
    property int playQueueIndex: -1
    property string playQueueName: ""
    property int playQueuePlaylistId: -1
    readonly property bool queueActive: playQueueIndex >= 0 && playQueueIndex < playQueue.length

    function clearQueue() {
        playQueue = []
        playQueueIndex = -1
        playQueueName = ""
        playQueuePlaylistId = -1
    }

    function playPlaylist(playlistId, name, items, startIndex) {
        if (!items || items.length === 0)
            return
        playQueue = items.slice()
        playQueueName = name
        playQueuePlaylistId = playlistId
        playQueueAt(startIndex || 0)
    }

    function playQueueAt(index) {
        if (index < 0 || index >= playQueue.length)
            return
        playQueueIndex = index
        selectedResult = playQueue[index]
        playSelected(true)
    }

    // Keep the queue in step when the playing playlist is edited.
    function syncQueue(playlistId, items) {
        if (!queueActive || playlistId !== playQueuePlaylistId)
            return
        playQueue = items.slice()
        let index = -1
        for (let i = 0; i < items.length; ++i) {
            if (items[i].id === loadedMediaId) {
                index = i
                break
            }
        }
        if (index >= 0)
            playQueueIndex = index
        else if (items.length === 0)
            clearQueue()
        else
            playQueueIndex = Math.min(playQueueIndex, items.length - 1)
    }

    function addSelectedToPlaylist() {
        if (!selectedResult || selectedResult.local)
            return
        playlistPickerDialog.media = Object.assign({}, selectedResult, { serviceId: mediaService(selectedResult) })
        playlistPickerDialog.open()
    }

    // Watch history: "YouTube · 3:12 of 10:04 · 2 days ago".
    function historyDetails(entry) {
        const parts = []
        if (entry.author)
            parts.push(entry.author)
        else if (entry.serviceId)
            parts.push(entry.serviceId)
        if (entry.durationSeconds > 0)
            parts.push(entry.positionSeconds > 0
                ? formatPlaybackTime(entry.positionSeconds * 1000) + " of " + formatPlaybackTime(entry.durationSeconds * 1000)
                : formatPlaybackTime(entry.durationSeconds * 1000))
        else if (entry.positionSeconds > 0)
            parts.push("watched to " + formatPlaybackTime(entry.positionSeconds * 1000))
        if (entry.updatedAt > 0) {
            const days = Math.floor((Date.now() / 1000 - entry.updatedAt) / 86400)
            parts.push(days <= 0 ? "today" : (days === 1 ? "yesterday" : days + " days ago"))
        }
        return parts.join("  \u00b7  ")
    }

    function playFromHistory(entry) {
        if (!entry || !entry.mediaId)
            return
        if (playerBusy && entry.mediaId === loadedMediaId) {
            activeView = 6
            return
        }
        selectedResult = {
            id: entry.mediaId, title: entry.title, author: entry.author || "",
            url: entry.url || "", thumbnailUrl: entry.thumbnailUrl || "",
            durationSeconds: entry.durationSeconds || 0, serviceId: entry.serviceId,
            type: "video"
        }
        playSelected()
    }

    // Playlists page: the playlist that is open (-1: the list of playlists).
    property int openPlaylistId: -1
    property string openPlaylistName: ""
    property var openPlaylistItems: []

    function openPlaylist(playlistId, name) {
        openPlaylistId = playlistId
        openPlaylistName = name
        openPlaylistItems = foopipeApp.playlistItems(playlistId)
    }

    function downloadSelected() {
        if (!selectedResult)
            return

        downloadFileName.text = selectedResult.title.replace(/[\\/:*?"<>|]/g, "_")
        downloadDialog.open()
        foopipeApp.extractVideoAsync(mediaService(selectedResult), selectedResult.id, selectedResult.url)
    }

    function formatPlaybackTime(milliseconds) {
        const totalSeconds = Math.floor(Math.max(0, milliseconds) / 1000)
        const hours = Math.floor(totalSeconds / 3600)
        const minutes = Math.floor((totalSeconds % 3600) / 60)
        const seconds = totalSeconds % 60
        const paddedMinutes = hours > 0 ? (minutes < 10 ? "0" : "") + minutes : minutes
        return (hours > 0 ? hours + ":" : "") + paddedMinutes + ":" + (seconds < 10 ? "0" : "") + seconds
    }

    // Describes the stream that is actually playing (the one the app chose by
    // quality or "Audio only"), not simply the first one in the list (#9).
    // True if `source` plays `streamUrl`: the same address, or the same media.ccc
    // file on the mirror the CDN redirect was resolved to (#58).
    function isPlayingStream(source, streamUrl) {
        if (!streamUrl)
            return false
        if (source === streamUrl)
            return true
        const events = streamUrl.indexOf("/events/")
        return events > 0 && source.endsWith(streamUrl.substring(events))
    }

    function playbackDetails() {
        const source = foopipeApp.playbackSource.toString()
        const videoStreams = foopipeApp.extractedVideo.videoStreams || []
        const audioStreams = foopipeApp.extractedVideo.audioStreams || []
        const details = []
        for (let i = 0; i < videoStreams.length; ++i) {
            const stream = videoStreams[i]
            if (!isPlayingStream(source, stream.url))
                continue
            if (stream.width > 0 && stream.height > 0)
                details.push(stream.width + "x" + stream.height)
            else if (stream.height > 0)
                details.push(stream.height + "p")
            if (stream.videoCodec)
                details.push(stream.videoCodec)
            if (stream.fps > 0)
                details.push(stream.fps + " fps")
            if (stream.audioCodec && stream.audioCodec !== "none")
                details.push(stream.audioCodec)
            return details.length > 0 ? details.join(" \u00b7 ") : "Video stream"
        }
        for (let j = 0; j < audioStreams.length; ++j) {
            const audio = audioStreams[j]
            if (!isPlayingStream(source, audio.url))
                continue
            details.push("Audio only")
            if (audio.codec)
                details.push(audio.codec)
            if (audio.bitrate > 0)
                details.push(audio.bitrate + " kbit/s")
            return details.join(" \u00b7 ")
        }
        return "Media stream"
    }

    // Ubuntu Touch's media plugin can always seek but never emits
    // seekableChanged, so MediaPlayer.seekable stays at its initial false.
    // A known duration is the reliable sign that seeking is possible.
    readonly property bool canSeek: mediaPlayer.duration > 0
        && mediaPlayer.source.toString().length > 0

    // Prominent action button in the service's accent colour: filled for the
    // main action, outlined for secondary ones. "glyph" is a symbol shown
    // before the label.
    component AccentButton: Button {
        id: accentButton
        property string glyph: ""
        property bool primary: true
        property color fillColor: serviceAccent
        property color labelColor: "#ffffff"
        implicitHeight: 48
        font.pixelSize: 16
        font.bold: true
        leftPadding: 10
        rightPadding: 10
        contentItem: Text {
            text: accentButton.glyph.length > 0 && accentButton.text.length > 0
                ? accentButton.glyph + "  " + accentButton.text
                : accentButton.glyph + accentButton.text
            font: accentButton.font
            color: accentButton.primary ? accentButton.labelColor : serviceAccent
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        background: Rectangle {
            radius: height / 2
            opacity: accentButton.enabled ? 1.0 : 0.4
            color: accentButton.primary
                ? (accentButton.down ? Qt.darker(accentButton.fillColor, 1.25) : accentButton.fillColor)
                : (accentButton.down ? serviceAccentSoft : surfaceBackground)
            border.width: accentButton.primary ? 0 : 2
            border.color: serviceAccent
        }
    }

    // While media-hub is seeking it briefly reports a garbage position
    // (e.g. -140462611) and sometimes the old position or 0. Keep the last
    // plausible one, and right after a seek accept only positions near the
    // target, so the slider goes straight there.
    property real lastPosition: 0
    property real pendingSeek: -1

    function seekTo(target) {
        // The plugin treats a seek to exactly the duration as "finished".
        const latest = Math.max(0, mediaPlayer.duration - 500)
        const clamped = Math.round(Math.max(0, Math.min(latest, target)))
        lastPosition = clamped
        pendingSeek = clamped
        seekSettle.restart()
        mediaPlayer.seek(clamped)
    }

    Timer {
        id: seekSettle
        interval: 3000
        onTriggered: pendingSeek = -1
    }

    function formatBytes(bytes) {
        let size = Number(bytes || 0)
        const units = ["B", "KB", "MB", "GB"]
        let unitIndex = 0
        while (size >= 1024 && unitIndex < units.length - 1) {
            size /= 1024
            ++unitIndex
        }
        return size.toFixed(unitIndex === 0 ? 0 : 1) + " " + units[unitIndex]
    }

    function downloadStateText(task) {
        if (task.state === "finished")
            return "Done - " + formatBytes(task.downloadedBytes)
        if (task.state === "failed")
            return "Failed: " + (task.error || "unknown error")
        const amount = formatBytes(task.downloadedBytes)
            + ((task.totalBytes || 0) > 0 ? " of " + formatBytes(task.totalBytes) : "")
        return (task.state === "paused" ? "Paused - " : "Downloading - ") + amount
    }

    // Which media is loaded in the player (feed id or local file path).
    property string loadedMediaId: ""
    property string loadedTitle: ""
    // Something is loaded in the player (playing, paused or loading).
    readonly property bool playerBusy: loadedMediaId.length > 0
        && (mediaPlayer.playbackState !== MediaPlayer.StoppedState || foopipeApp.workInProgress)

    function nowPlayingText() {
        const time = mediaPlayer.duration > 0
            ? " \u00b7 " + formatPlaybackTime(lastPosition) + " / " + formatPlaybackTime(mediaPlayer.duration)
            : ""
        const verb = mediaPlayer.playbackState === MediaPlayer.PausedState ? "Paused: " : "Now playing: "
        return verb + loadedTitle + time
    }
    readonly property bool selectedIsLoaded: selectedResult !== null
        && loadedMediaId.length > 0 && selectedResult.id === loadedMediaId

    function selectionTimeText() {
        if (!selectedResult)
            return ""
        if (selectedIsLoaded && mediaPlayer.duration > 0) {
            const playing = mediaPlayer.playbackState === MediaPlayer.PlayingState
            return (playing ? "\u25b6 Playing " : "\u275a\u275a Paused ")
                + formatPlaybackTime(lastPosition) + " / " + formatPlaybackTime(mediaPlayer.duration)
        }
        if (selectedIsLoaded && foopipeApp.workInProgress)
            return "Loading\u2026"
        const seconds = selectedResult.durationSeconds || 0
        return seconds > 0 ? "Duration " + formatPlaybackTime(seconds * 1000) : ""
    }

    // Media id -> download file name, to show a video's download state.
    property var downloadFileByMedia: ({})
    readonly property var selectedDownload: {
        if (!selectedResult)
            return null
        const fileName = downloadFileByMedia[selectedResult.id]
        if (!fileName)
            return null
        const tasks = foopipeApp.downloadTasks
        for (let i = tasks.length - 1; i >= 0; --i) {
            if (tasks[i].title === fileName)
                return tasks[i]
        }
        return null
    }

    function downloadBadgeText(task) {
        if (task.state === "finished")
            return "\u2713 Downloaded \u2013 " + formatBytes(task.downloadedBytes)
        if (task.state === "failed")
            return "\u26a0 Download failed: " + (task.error || "unknown error")
        if (task.state === "paused")
            return "\u275a\u275a Download paused \u2013 " + task.progress + "%"
        return "\u2193 Downloading \u2013 " + ((task.totalBytes || 0) > 0
            ? task.progress + "% of " + formatBytes(task.totalBytes)
            : formatBytes(task.downloadedBytes))
    }

    // Download tasks that are not finished yet.
    readonly property var runningDownloads: foopipeApp.downloadTasks.filter(function(task) {
        return task.state !== "finished"
    })
    property var savedFiles: []
    // Short notice after a download ends ("Saved ..." / "Failed ...").
    property string downloadNotice: ""
    property bool downloadNoticeFailed: false
    property var announcedDownloads: ({})

    function checkFinishedDownloads() {
        const tasks = foopipeApp.downloadTasks
        for (let i = 0; i < tasks.length; ++i) {
            const task = tasks[i]
            if ((task.state === "finished" || task.state === "failed") && !announcedDownloads[task.id + task.state]) {
                announcedDownloads[task.id + task.state] = true
                downloadNoticeFailed = task.state === "failed"
                downloadNotice = (downloadNoticeFailed ? "\u26a0  Download failed: " : "\u2713  Saved ") + task.title
                downloadNoticeTimer.restart()
                showToast(downloadNotice)
            }
        }
    }

    Timer {
        id: downloadNoticeTimer
        interval: 6000
        onTriggered: downloadNotice = ""
    }

    function refreshSavedFiles() {
        savedFiles = foopipeApp.downloadedFiles()
    }

    function playSavedFile(file) {
        const title = file.name.replace(/\.[^.]+$/, "")
        clearQueue()
        selectedResult = { id: file.path, title: title, author: "Downloaded file", type: "video",
                           url: "", thumbnailUrl: "", local: true }
        selectedWatchMediaId = ""
        loadedMediaId = file.path
        loadedTitle = title
        awaitingPlayback = true
        activeView = 6
        foopipeApp.playLocalFile(file.path)
    }

    // Download progress changes many times a second; list the folder at most
    // once a second, and only while the Downloads page is open.
    Timer {
        id: savedFilesRefresh
        interval: 1000
        onTriggered: refreshSavedFiles()
    }
    Connections {
        target: foopipeApp
        function onPlaylistItemsChanged(playlistId) {
            const items = foopipeApp.playlistItems(playlistId)
            if (playlistId === openPlaylistId)
                openPlaylistItems = items
            syncQueue(playlistId, items)
        }
        function onPlaylistsChanged() {
            if (openPlaylistId < 0)
                return
            const lists = foopipeApp.playlists
            for (let i = 0; i < lists.length; ++i)
                if (lists[i].id === openPlaylistId)
                    return
            openPlaylistId = -1 // deleted
        }
    }

    onActiveViewChanged: {
        if (activeView === 1)
            refreshSavedFiles()
        if (activeView !== 6 && playerFullScreen)
            setPlayerFullScreen(false)
    }

    // Full-screen player: hides the page around the video and, with
    // Window.FullScreen, the phone's status bar.
    property bool playerFullScreen: false
    property int windowVisibilityBeforeFullScreen: Window.AutomaticVisibility

    function setPlayerFullScreen(on) {
        if (on === playerFullScreen)
            return
        if (on) {
            windowVisibilityBeforeFullScreen = root.visibility
            root.visibility = Window.FullScreen
        } else {
            root.visibility = windowVisibilityBeforeFullScreen === Window.FullScreen
                ? Window.AutomaticVisibility : windowVisibilityBeforeFullScreen
        }
        playerFullScreen = on
        if (on)
            fullScreenControls.show()
    }

    function downloadsSummary() {
        const tasks = runningDownloads
        if (tasks.length === 0)
            return "No downloads"
        let running = 0
        let done = 0
        for (let i = 0; i < tasks.length; ++i) {
            if (tasks[i].state === "finished")
                ++done
            else if (tasks[i].state === "downloading" || tasks[i].state === "paused")
                ++running
        }
        const parts = []
        if (running > 0)
            parts.push(running + " in progress")
        if (done > 0)
            parts.push(done + " done")
        if (tasks.length - running - done > 0)
            parts.push((tasks.length - running - done) + " failed")
        return parts.join(", ")
    }

    function refreshDownloadFormats() {
        const formats = []
        const video = foopipeApp.extractedVideo
        const audioStreams = video.audioStreams || []
        const videoStreams = video.videoStreams || []

        function fileSizeLabel(stream) {
            let size = Number(stream.sizeBytes || 0)
            if (!isFinite(size) || size <= 0)
                return "size unknown"

            const units = ["B", "KB", "MB", "GB"]
            let unitIndex = 0
            while (size >= 1024 && unitIndex < units.length - 1) {
                size /= 1024
                ++unitIndex
            }
            return (stream.sizeIsApproximate ? "~" : "") + size.toFixed(unitIndex === 0 ? 0 : 1) + " " + units[unitIndex]
        }

        function streamExtension(stream, audioOnly) {
            if (stream.extension)
                return "." + stream.extension
            const mimeType = stream.mimeType || ""
            if (mimeType.indexOf("mpeg") >= 0)
                return ".mp3"
            if (mimeType.indexOf("mp4") >= 0)
                return audioOnly ? ".m4a" : ".mp4"
            if (mimeType.indexOf("webm") >= 0)
                return ".webm"
            return ""
        }

        // HLS/DASH formats are playlists of many small segments; saving the URL
        // only stores the playlist text, so they cannot be downloaded here.
        function isSingleFile(stream) {
            const protocol = stream.protocol || ""
            return protocol.length === 0
                || ((protocol === "http" || protocol === "https"))
        }

        for (let i = 0; i < audioStreams.length; ++i) {
            const stream = audioStreams[i]
            if (!isSingleFile(stream))
                continue
            const extension = streamExtension(stream, true)
            const parts = ["Audio only"]
            if (stream.codec)
                parts.push(stream.codec)
            if (stream.bitrate > 0)
                parts.push(stream.bitrate + " kbps")
            parts.push(extension || "extension unknown")
            parts.push(fileSizeLabel(stream))
            formats.push({
                kind: "audio",
                label: parts.join(" - "),
                url: stream.url,
                extension: extension
            })
        }
        for (let i = 0; i < videoStreams.length; ++i) {
            const stream = videoStreams[i]
            if (!isSingleFile(stream))
                continue
            const extension = streamExtension(stream, false)
            const codec = stream.audioCodec && stream.audioCodec !== "none"
                ? stream.videoCodec + "+" + stream.audioCodec
                : stream.videoCodec
            const parts = [stream.hasAudio ? "Mixed video + audio" : "Video only (no audio)"]
            if (stream.width > 0 && stream.height > 0)
                parts.push(stream.width + "x" + stream.height)
            else if (stream.height > 0)
                parts.push(stream.height + "p")
            if (codec)
                parts.push(codec)
            if (stream.fps > 0)
                parts.push(stream.fps + " fps")
            if (stream.bitrate > 0)
                parts.push(stream.bitrate + " kbps")
            parts.push(extension || "extension unknown")
            parts.push(fileSizeLabel(stream))
            formats.push({
                kind: stream.hasAudio ? "muxed" : "video",
                label: parts.join(" - "),
                url: stream.url,
                extension: extension
            })
        }
        // Mixed video + audio first (what most people want), then audio only,
        // then video only.
        const order = { muxed: 0, audio: 1, video: 2 }
        const sorted = []
        for (let k = 0; k <= 2; ++k)
            for (let i = 0; i < formats.length; ++i)
                if (order[formats[i].kind] === k)
                    sorted.push(formats[i])
        formats.length = 0
        Array.prototype.push.apply(formats, sorted)
        downloadFormats = formats
        selectedFormatIndex = 0
        for (let i = 0; i < formats.length; ++i) {
            if (formats[i].kind === "muxed") {
                selectedFormatIndex = i
                break
            }
        }
    }

    property color serviceAccent: {
        if (selectedService === "youtube_music") return "#ff6b5b"
        if (selectedService.indexOf("youtube") >= 0) return "#ef4444"
        if (selectedService === "soundcloud") return "#f97316"
        if (selectedService === "peertube") return "#15986b"
        if (selectedService === "bandcamp") return "#1683a8"
        if (selectedService === "mediaccc") return "#607d8b"
        return "#64748b"
    }

    property color serviceAccentSoft: {
        if (isTrueBlack) return Qt.darker(serviceAccent, 4.0)
        if (isDarkTheme) return Qt.darker(serviceAccent, 2.4)
        if (selectedService === "youtube_music") return "#ffe1dc"
        if (selectedService.indexOf("youtube") >= 0) return "#fee2e2"
        if (selectedService === "soundcloud") return "#ffedd5"
        if (selectedService === "peertube") return "#d1fae5"
        if (selectedService === "bandcamp") return "#dff3fa"
        if (selectedService === "mediaccc") return "#e8eef1"
        return "#e2e8f0"
    }

    function setTheme(mode) {
        themeMode = mode
        foopipeApp.setSetting("theme", mode)
        foopipeApp.status = mode === "true_black" ? "True black theme" : mode + " theme"
    }

    function setPreference(key, value) {
        foopipeApp.setSetting(key, value)
    }

    function defaultFeedQuery(serviceId) {
        if (serviceId === "youtube") return "trending"
        if (serviceId === "soundcloud") return "popular"
        if (serviceId === "peertube") return "recent"
        if (serviceId === "bandcamp") return "new"
        if (serviceId === "mediaccc") return "recent"
        return "trending"
    }

    function setService(serviceId) {
        selectedService = serviceId
        foopipeApp.setSetting("activeService", serviceId)
        searchResults = []
        selectedResult = null
        foopipeApp.status = serviceId + " selected"
        searchInput.text = defaultFeedQuery(serviceId)
        runSearch()
    }

    Component.onCompleted: {
        themeMode = foopipeApp.getSetting("theme", "light").toString()
        selectedService = foopipeApp.getSetting("activeService", "youtube").toString()
        searchInput.text = defaultFeedQuery(selectedService)
        runSearch()
    }

    Control {
        anchors.fill: parent
        padding: 0
        background: null
        palette.window: pageBackground
        palette.windowText: primaryText
        palette.base: surfaceBackground
        palette.text: primaryText
        palette.button: surfaceBackground
        palette.buttonText: primaryText
        palette.highlight: serviceAccent
        palette.highlightedText: "#ffffff"

        contentItem: ColumnLayout {
            anchors.fill: parent
            spacing: 0

        Rectangle {
            id: appBar
            visible: activeView !== 6
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(92, Math.max(72, root.height * 0.12))

            gradient: Gradient {
                orientation: Gradient.Vertical
                GradientStop { position: 0.0; color: serviceAccent }
                GradientStop { position: 0.42; color: serviceAccentSoft }
                GradientStop { position: 1.0; color: panelBackground }
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: root.isCompact ? 10 : 18
                anchors.rightMargin: root.isCompact ? 10 : 18
                anchors.topMargin: 10
                anchors.bottomMargin: 10
                spacing: root.isCompact ? 8 : 12

                RoundButton {
                    id: serviceButton
                    Layout.preferredWidth: 48
                    Layout.preferredHeight: 48
                    text: selectedService === "youtube" ? "YT" : selectedService.charAt(0).toUpperCase()
                    font.pixelSize: 14
                    font.bold: true
                    onClicked: serviceMenu.open()
                    background: Rectangle {
                        radius: 24
                        color: serviceAccent
                    }
                    contentItem: Text {
                        text: serviceButton.text
                        color: "#ffffff"
                        font: serviceButton.font
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                TextField {
                    id: searchInput
                    Layout.fillWidth: true
                    Layout.preferredHeight: 48
                    placeholderText: "Search " + selectedService.replace("_", " ")
                    placeholderTextColor: secondaryText
                    color: primaryText
                    selectByMouse: true
                    leftPadding: 18
                    rightPadding: 56
                    onTextChanged: {
                        updateSearchSuggestions()
                        if (activeFocus && searchSuggestions.length > 0)
                            suggestionPopup.open()
                        else
                            suggestionPopup.close()
                    }
                    onAccepted: {
                        suggestionPopup.close()
                        runSearch()
                    }

                    RoundButton {
                        anchors.right: searchInput.right
                        anchors.rightMargin: 4
                        anchors.verticalCenter: searchInput.verticalCenter
                        width: 40
                        height: 40
                        text: "Go"
                        onClicked: {
                            suggestionPopup.close()
                            runSearch()
                        }
                        background: Rectangle { radius: 20; color: serviceAccent }
                        contentItem: Text { text: parent.text; color: "#ffffff"; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; font.bold: true }
                    }

                    background: Rectangle {
                        radius: 24
                        color: surfaceBackground
                        border.color: searchInput.activeFocus ? serviceAccent : (isDarkTheme ? "#475569" : "#d7dfdb")
                        border.width: 1
                    }

                    Popup {
                        id: suggestionPopup
                        y: searchInput.height + 6
                        width: searchInput.width
                        padding: 6
                        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
                        modal: false

                        contentItem: ListView {
                            implicitHeight: Math.min(220, searchSuggestions.length * 44)
                            clip: true
                            model: searchSuggestions
                            delegate: ItemDelegate {
                                width: parent.width
                                height: 44
                                text: modelData
                                contentItem: Text {
                                    text: parent.text
                                    color: primaryText
                                    verticalAlignment: Text.AlignVCenter
                                }
                                background: Rectangle {
                                    radius: 6
                                    color: parent.highlighted ? serviceAccentSoft : surfaceBackground
                                }
                                onClicked: {
                                    searchInput.text = modelData
                                    suggestionPopup.close()
                                    runSearch()
                                }
                            }
                        }

                        background: Rectangle {
                            radius: 10
                            color: surfaceBackground
                            border.color: isDarkTheme ? "#475569" : "#d7dfdb"
                        }
                    }
                }

                RoundButton {
                    id: settingsButton
                    Layout.preferredWidth: 48
                    Layout.preferredHeight: 48
                    text: "S"
                    font.pixelSize: 18
                    onClicked: activeView = 5
                    background: Rectangle {
                        radius: 24
                        color: surfaceBackground
                        border.color: isDarkTheme ? "#475569" : "#d7dfdb"
                    }
                }
            }

            Menu {
                id: serviceMenu
                x: root.isCompact ? 8 : 18
                y: appBar.height - 4
                width: Math.min(280, appBar.width - 16)
                background: Rectangle {
                    radius: 8
                    color: surfaceBackground
                    border.color: isDarkTheme ? "#475569" : "#d7dfdb"
                }

                Repeater {
                    model: foopipeApp.serviceCatalog
                    delegate: MenuItem {
                        text: modelData.name
                        enabled: modelData.supportsSearch
                        onTriggered: setService(modelData.id)
                        contentItem: Text {
                            text: modelData.name
                            color: modelData.supportsSearch ? primaryText : secondaryText
                            verticalAlignment: Text.AlignVCenter
                        }
                        background: Rectangle {
                            radius: 6
                            color: parent.highlighted ? serviceAccentSoft : surfaceBackground
                        }
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: activeView !== 6
            color: pageBackground

            StackLayout {
                anchors.fill: parent
                currentIndex: Math.min(activeView, 5)

                Item {
                    ProgressBar {
                        anchors.top: parent.top
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.margins: 8
                        visible: foopipeApp.workInProgress
                        indeterminate: true
                        z: 10
                    }

                    ListView {
                        anchors.fill: parent
                        anchors.leftMargin: root.isCompact ? 12 : 24
                        anchors.rightMargin: root.isCompact ? 12 : 24
                        topMargin: 12
                        // Room for the floating Play / Download buttons.
                        bottomMargin: selectedResult !== null ? selectionCard.height + 20 : 12
                        spacing: 8
                        clip: true
                        model: foopipeApp.feedResults

                        footer: Item {
                            width: ListView.view ? ListView.view.width : 0
                            height: foopipeApp.feedResults.length > 0 ? 72 : 0
                            visible: foopipeApp.feedResults.length > 0
                            AccentButton {
                                anchors.centerIn: parent
                                width: Math.min(parent.width, 360)
                                primary: false
                                glyph: loadingMore ? "" : "\u2193"
                                text: loadingMore ? waitingMessage
                                    : (feedHasMore ? "More results" : "No more results")
                                enabled: feedHasMore && !loadingMore
                                onClicked: loadMoreResults()
                            }
                        }

                        delegate: ItemDelegate {
                            width: ListView.view.width
                            height: root.isCompact ? 92 : 80
                            onClicked: selectedResult = modelData

                            contentItem: RowLayout {
                                spacing: 12

                                Rectangle {
                                    Layout.preferredWidth: root.isCompact ? 74 : 96
                                    Layout.preferredHeight: 58
                                    radius: 8
                                    color: serviceAccentSoft
                                    clip: true

                                    Image {
                                        id: resultThumbnail
                                        anchors.fill: parent
                                        source: modelData.thumbnailUrl || ""
                                        fillMode: Image.PreserveAspectCrop
                                        asynchronous: true
                                        cache: true
                                        visible: status === Image.Ready
                                    }

                                    // Marks the media currently in the player.
                                    Rectangle {
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.top: parent.top
                                        height: nowPlayingBadge.implicitHeight + 4
                                        visible: playerBusy && modelData.id === loadedMediaId
                                        color: serviceAccent
                                        z: 2
                                        Text {
                                            id: nowPlayingBadge
                                            anchors.centerIn: parent
                                            text: mediaPlayer.playbackState === MediaPlayer.PausedState ? "\u275a\u275a PAUSED" : "\u25b6 NOW PLAYING"
                                            color: "#ffffff"
                                            font.pixelSize: 9
                                            font.bold: true
                                        }
                                    }

                                    // Duration badge, like on video sites.
                                    Rectangle {
                                        anchors.right: parent.right
                                        anchors.bottom: parent.bottom
                                        anchors.margins: 3
                                        visible: (modelData.durationSeconds || 0) > 0
                                        width: durationBadge.implicitWidth + 8
                                        height: durationBadge.implicitHeight + 2
                                        radius: 4
                                        color: "#cc000000"
                                        z: 2
                                        Text {
                                            id: durationBadge
                                            anchors.centerIn: parent
                                            text: formatPlaybackTime((modelData.durationSeconds || 0) * 1000)
                                            color: "#ffffff"
                                            font.pixelSize: 11
                                            font.bold: true
                                        }
                                    }

                                    Text {
                                        anchors.centerIn: parent
                                        visible: !modelData.thumbnailUrl || resultThumbnail.status !== Image.Ready
                                        text: modelData.title ? modelData.title.charAt(0).toUpperCase() : "?"
                                        color: serviceAccent
                                        font.pixelSize: 22
                                        font.bold: true
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 4

                                    Text {
                                        Layout.fillWidth: true
                                        text: modelData.title
                                        color: primaryText
                                        font.pixelSize: root.isCompact ? 14 : 16
                                        font.bold: true
                                        elide: Text.ElideRight
                                        wrapMode: Text.Wrap
                                        maximumLineCount: 2
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: modelData.author || modelData.type
                                        color: secondaryText
                                        elide: Text.ElideRight
                                    }
                                }
                            }

                            background: Rectangle {
                                radius: 8
                                color: selectedResult === modelData ? serviceAccentSoft : surfaceBackground
                                border.width: selectedResult === modelData ? 3 : 1
                                border.color: selectedResult === modelData ? serviceAccent : (isDarkTheme ? "#334155" : "#dde6e1")
                                // Accent stripe on the selected result.
                                Rectangle {
                                    visible: selectedResult === modelData
                                    width: 6
                                    radius: 3
                                    color: serviceAccent
                                    anchors.left: parent.left
                                    anchors.top: parent.top
                                    anchors.bottom: parent.bottom
                                    anchors.margins: 3
                                }
                            }
                        }

                        Label {
                            anchors.centerIn: parent
                            visible: searchResults.length === 0
                            text: foopipeApp.workInProgress ? "Loading " + selectedService + " feed\u2026\n\n" + waitingMessage : (selectedService === "youtube_music" ? "YouTube Music is not live-supported yet" : foopipeApp.status)
                            color: secondaryText
                            wrapMode: Text.Wrap
                            width: parent.width - 32
                            horizontalAlignment: Text.AlignHCenter
                        }
                    }

                    // Shows which video Play will open, with its actions.
                    Rectangle {
                        id: selectionCard
                        anchors.bottom: parent.bottom
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottomMargin: 10
                        anchors.leftMargin: root.isCompact ? 8 : 20
                        anchors.rightMargin: root.isCompact ? 8 : 20
                        height: selectionColumn.implicitHeight + 20
                        radius: 14
                        visible: selectedResult !== null
                        color: surfaceBackground
                        border.width: 2
                        border.color: serviceAccent

                        ColumnLayout {
                            id: selectionColumn
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 10

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10
                                Rectangle {
                                    Layout.preferredWidth: 112
                                    Layout.preferredHeight: 63
                                    radius: 8
                                    color: "#111827"
                                    clip: true
                                    Image {
                                        anchors.fill: parent
                                        source: selectedResult && selectedResult.thumbnailUrl ? selectedResult.thumbnailUrl : ""
                                        fillMode: Image.PreserveAspectCrop
                                        asynchronous: true
                                    }
                                }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Text {
                                        text: "SELECTED"
                                        color: serviceAccent
                                        font.pixelSize: 11
                                        font.bold: true
                                        font.letterSpacing: 1
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: selectedResult ? selectedResult.title : ""
                                        color: primaryText
                                        font.bold: true
                                        font.pixelSize: 15
                                        wrapMode: Text.Wrap
                                        maximumLineCount: 2
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: selectedResult ? (selectedResult.author || selectedResult.type || "") : ""
                                        color: secondaryText
                                        font.pixelSize: 12
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: selectionTimeText()
                                        visible: text.length > 0
                                        color: selectedIsLoaded ? serviceAccent : secondaryText
                                        font.pixelSize: 12
                                        font.bold: selectedIsLoaded
                                    }
                                }
                            }

                            // Another media is still loaded: say so, so it is clear
                            // that Play switches.
                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 30
                                radius: 6
                                visible: playerBusy && !selectedIsLoaded
                                color: isDarkTheme ? "#334155" : "#e2e8f0"
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 8
                                    anchors.rightMargin: 8
                                    Text {
                                        Layout.fillWidth: true
                                        text: nowPlayingText()
                                        color: primaryText
                                        font.pixelSize: 12
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        text: "Player \u203a"
                                        color: serviceAccent
                                        font.pixelSize: 12
                                        font.bold: true
                                    }
                                }
                                MouseArea { anchors.fill: parent; onClicked: activeView = 6 }
                            }

                            // Download state of this video.
                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 30
                                radius: 6
                                visible: selectedDownload !== null
                                color: selectedDownload && selectedDownload.state === "failed" ? "#fee2e2" : serviceAccentSoft
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 8
                                    anchors.rightMargin: 8
                                    Text {
                                        Layout.fillWidth: true
                                        text: selectedDownload ? downloadBadgeText(selectedDownload) : ""
                                        color: selectedDownload && selectedDownload.state === "failed" ? "#b91c1c" : primaryText
                                        font.pixelSize: 12
                                        font.bold: true
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        text: "Downloads \u203a"
                                        color: serviceAccent
                                        font.pixelSize: 12
                                        font.bold: true
                                    }
                                }
                                MouseArea { anchors.fill: parent; onClicked: activeView = 1 }
                            }

                            // Phones: Play across the full width, Download and
                            // Playlist below, so no label is cut off (#45).
                            // Wider windows: all three in one row.
                            GridLayout {
                                Layout.fillWidth: true
                                columns: root.isCompact ? 2 : 3
                                columnSpacing: 10
                                rowSpacing: 10
                                AccentButton {
                                    Layout.fillWidth: true
                                    Layout.columnSpan: root.isCompact ? 2 : 1
                                    Layout.preferredWidth: 3
                                    implicitHeight: 50
                                    glyph: "\u25b6"
                                    font.pixelSize: root.isCompact ? 14 : 16
                                    text: selectedIsLoaded ? "Open player"
                                        : (playerBusy ? "Play this instead" : "Play")
                                    onClicked: selectedIsLoaded ? activeView = 6 : playSelected()
                                }
                                AccentButton {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 2
                                    implicitHeight: 50
                                    primary: false
                                    font.pixelSize: root.isCompact ? 14 : 16
                                    glyph: selectedDownload && selectedDownload.state === "finished" ? "\u2713" : "\u2193"
                                    text: selectedDownload && selectedDownload.state === "finished" ? "Saved" : "Download"
                                    onClicked: downloadSelected()
                                }
                                AccentButton {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 2
                                    implicitHeight: 50
                                    primary: false
                                    visible: selectedResult !== null && !selectedResult.local
                                    font.pixelSize: root.isCompact ? 14 : 16
                                    glyph: "+"
                                    text: "Playlist"
                                    onClicked: addSelectedToPlaylist()
                                }
                            }
                        }
                    }
                }

                Item {
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 8

                        Text {
                            Layout.fillWidth: true
                            visible: runningDownloads.length > 0
                            text: downloadsSummary()
                            color: primaryText
                            font.bold: true
                            font.pixelSize: 18
                            elide: Text.ElideRight
                        }

                        // Downloads in progress, paused or failed. Finished ones
                        // show up under "Saved files".
                        ListView {
                            Layout.fillWidth: true
                            Layout.preferredHeight: Math.min(contentHeight, root.height * 0.35)
                            visible: runningDownloads.length > 0
                            clip: true
                            // A count as model keeps the delegates (and their buttons)
                            // alive while progress updates; an array model recreated
                            // them on every update and taps on Cancel got lost.
                            model: runningDownloads.length
                            delegate: ItemDelegate {
                                readonly property var task: runningDownloads[index] || ({})
                                width: ListView.view.width
                                height: 92
                                contentItem: ColumnLayout {
                                    spacing: 6
                                    Text { Layout.fillWidth: true; text: task.title; color: primaryText; font.bold: true; elide: Text.ElideRight }
                                    ProgressBar {
                                        Layout.fillWidth: true
                                        value: (task.progress || 0) / 100
                                        indeterminate: task.state === "downloading" && (task.totalBytes || 0) <= 0
                                    }
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text {
                                            Layout.fillWidth: true
                                            text: downloadStateText(task)
                                            color: task.state === "failed" ? "#dc2626" : secondaryText
                                            font.pixelSize: 12
                                            elide: Text.ElideRight
                                        }
                                        Button {
                                            text: task.state === "downloading" ? "Pause"
                                                : (task.state === "failed" ? "Retry" : "Resume")
                                            onClicked: task.state === "downloading"
                                                ? foopipeApp.pauseDownload(task.id)
                                                : foopipeApp.resumeDownload(task.id)
                                        }
                                        Button {
                                            text: "Cancel"
                                            onClicked: {
                                                const title = task.title
                                                if (foopipeApp.cancelDownload(task.id))
                                                    showToast("\u2715 Download cancelled: " + title)
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            text: "Saved files"
                            color: primaryText
                            font.bold: true
                            font.pixelSize: 18
                        }
                        Label {
                            Layout.fillWidth: true
                            visible: savedFiles.length === 0
                            text: "Nothing downloaded yet. Pick a video in the feed and tap Download."
                            color: secondaryText
                            wrapMode: Text.Wrap
                        }

                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 8
                            model: savedFiles
                            delegate: Rectangle {
                                width: ListView.view.width
                                height: 84
                                radius: 8
                                color: surfaceBackground
                                border.color: isDarkTheme ? "#334155" : "#dde6e1"
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 10
                                    spacing: 6
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 4
                                        Text {
                                            Layout.fillWidth: true
                                            text: modelData.name.replace(/\.[^.]+$/, "")
                                            color: primaryText
                                            font.bold: true
                                            font.pixelSize: 14
                                            wrapMode: Text.Wrap
                                            maximumLineCount: 2
                                            elide: Text.ElideRight
                                        }
                                        Text {
                                            Layout.fillWidth: true
                                            text: formatBytes(modelData.sizeBytes) + " \u00b7 "
                                                + Qt.formatDate(modelData.modified, Qt.DefaultLocaleShortDate)
                                            color: secondaryText
                                            font.pixelSize: 12
                                            elide: Text.ElideRight
                                        }
                                    }
                                    AccentButton {
                                        implicitWidth: 52
                                        implicitHeight: 44
                                        glyph: "\u25b6"
                                        text: root.isCompact ? "" : "Play"
                                        onClicked: playSavedFile(modelData)
                                    }
                                    Button {
                                        implicitWidth: 44
                                        text: root.isCompact ? "\u2715" : "Delete"
                                        onClicked: {
                                            deleteDialog.file = modelData
                                            deleteDialog.open()
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                Item {
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 8

                        Text { text: "Subscriptions"; color: primaryText; font.bold: true; font.pixelSize: 18 }
                        Label {
                            Layout.fillWidth: true
                            visible: foopipeApp.subscriptions.length === 0
                            text: "No subscriptions yet. Subscribe from a channel or video detail view."
                            color: secondaryText
                            wrapMode: Text.Wrap
                        }
                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            model: foopipeApp.subscriptions
                            delegate: ItemDelegate {
                                width: ListView.view.width
                                contentItem: ColumnLayout {
                                    Text { text: modelData.name; color: primaryText; font.bold: true; elide: Text.ElideRight }
                                    Text { text: modelData.serviceId; color: secondaryText; elide: Text.ElideRight }
                                }
                                onClicked: foopipeApp.status = modelData.name
                            }
                        }
                    }
                }

                Item {
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 8

                        RowLayout {
                            Layout.fillWidth: true
                            visible: openPlaylistId < 0
                            TextField {
                                id: playlistNameInput
                                Layout.fillWidth: true
                                placeholderText: "New playlist name"
                                placeholderTextColor: secondaryText
                                color: primaryText
                                background: Rectangle {
                                    radius: 6
                                    color: surfaceBackground
                                    border.color: playlistNameInput.activeFocus ? serviceAccent : (isDarkTheme ? "#475569" : "#d7dfdb")
                                }
                            }
                            Button {
                                text: "Create"
                                enabled: playlistNameInput.text.trim().length > 0
                                onClicked: {
                                    foopipeApp.createPlaylist(playlistNameInput.text)
                                    playlistNameInput.text = ""
                                }
                            }
                        }

                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            visible: openPlaylistId < 0
                            clip: true
                            spacing: 6
                            model: foopipeApp.playlists
                            delegate: ItemDelegate {
                                width: ListView.view.width
                                height: 64
                                background: Rectangle {
                                    radius: 10
                                    color: surfaceBackground
                                    border.width: modelData.id === playQueuePlaylistId && queueActive ? 3 : 1
                                    border.color: modelData.id === playQueuePlaylistId && queueActive
                                        ? serviceAccent : (isDarkTheme ? "#334155" : "#d7dfdb")
                                }
                                contentItem: RowLayout {
                                    spacing: 10
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 2
                                        Text {
                                            Layout.fillWidth: true
                                            text: modelData.name
                                            color: primaryText
                                            font.bold: true
                                            font.pixelSize: 16
                                            elide: Text.ElideRight
                                        }
                                        Text {
                                            Layout.fillWidth: true
                                            text: (modelData.itemCount === 1 ? "1 item" : modelData.itemCount + " items")
                                                + (modelData.id === playQueuePlaylistId && queueActive ? "  \u00b7  \u25b6 playing" : "")
                                            color: secondaryText
                                            font.pixelSize: 12
                                        }
                                    }
                                    Text { text: "\u203a"; color: serviceAccent; font.pixelSize: 26; font.bold: true }
                                }
                                onClicked: openPlaylist(modelData.id, modelData.name)
                            }
                        }

                        // One playlist: play it, reorder and remove items.
                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            visible: openPlaylistId >= 0
                            spacing: 8

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Button {
                                    text: "\u2039 Playlists"
                                    onClicked: openPlaylistId = -1
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: openPlaylistName
                                    color: primaryText
                                    font.bold: true
                                    font.pixelSize: 18
                                    elide: Text.ElideRight
                                }
                                Button {
                                    text: "Delete"
                                    onClicked: deletePlaylistDialog.open()
                                }
                            }

                            AccentButton {
                                Layout.fillWidth: true
                                glyph: "\u25b6"
                                text: openPlaylistItems.length === 0 ? "Playlist is empty"
                                    : "Play all (" + openPlaylistItems.length + ")"
                                enabled: openPlaylistItems.length > 0
                                onClicked: playPlaylist(openPlaylistId, openPlaylistName, openPlaylistItems, 0)
                            }

                            Text {
                                Layout.fillWidth: true
                                visible: openPlaylistItems.length === 0
                                text: "Add videos with \"+ Playlist\" on the selected video in the feed."
                                color: secondaryText
                                wrapMode: Text.Wrap
                            }

                            ListView {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                spacing: 6
                                // A count keeps the delegates (and their buttons) alive
                                // across refreshes.
                                model: openPlaylistItems.length
                                delegate: Rectangle {
                                    readonly property var item: openPlaylistItems[index] || ({})
                                    readonly property bool isCurrent: queueActive
                                        && playQueuePlaylistId === openPlaylistId
                                        && item.id === loadedMediaId
                                    width: ListView.view.width
                                    height: 72
                                    radius: 10
                                    color: isCurrent ? serviceAccentSoft : surfaceBackground
                                    border.width: isCurrent ? 3 : 1
                                    border.color: isCurrent ? serviceAccent : (isDarkTheme ? "#334155" : "#d7dfdb")

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 10
                                        anchors.rightMargin: 6
                                        spacing: 6

                                        // Tapping the title plays from this item on.
                                        Item {
                                            Layout.fillWidth: true
                                            Layout.fillHeight: true
                                            ColumnLayout {
                                                anchors.fill: parent
                                                anchors.topMargin: 8
                                                anchors.bottomMargin: 8
                                                spacing: 2
                                                Text {
                                                    Layout.fillWidth: true
                                                    text: (isCurrent ? "\u25b6 " : (index + 1) + ". ") + (item.title || "")
                                                    color: isCurrent ? (isDarkTheme ? "#111827" : primaryText) : primaryText
                                                    font.bold: true
                                                    font.pixelSize: 14
                                                    elide: Text.ElideRight
                                                }
                                                Text {
                                                    Layout.fillWidth: true
                                                    text: (item.author || item.serviceId || "")
                                                        + (item.durationSeconds > 0 ? "  \u00b7  " + formatPlaybackTime(item.durationSeconds * 1000) : "")
                                                    color: isCurrent ? (isDarkTheme ? "#334155" : secondaryText) : secondaryText
                                                    font.pixelSize: 12
                                                    elide: Text.ElideRight
                                                }
                                            }
                                            MouseArea {
                                                anchors.fill: parent
                                                onClicked: playPlaylist(openPlaylistId, openPlaylistName, openPlaylistItems, index)
                                            }
                                        }
                                        Button {
                                            implicitWidth: 44
                                            text: "\u25b2"
                                            enabled: index > 0
                                            onClicked: foopipeApp.movePlaylistItem(openPlaylistId, item.itemId, -1)
                                        }
                                        Button {
                                            implicitWidth: 44
                                            text: "\u25bc"
                                            enabled: index < openPlaylistItems.length - 1
                                            onClicked: foopipeApp.movePlaylistItem(openPlaylistId, item.itemId, 1)
                                        }
                                        Button {
                                            implicitWidth: 44
                                            text: "\u2715"
                                            onClicked: {
                                                const title = item.title
                                                if (foopipeApp.removePlaylistItem(openPlaylistId, item.itemId))
                                                    showToast("Removed from " + openPlaylistName + ": " + title)
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        Label {
                            Layout.fillWidth: true
                            visible: openPlaylistId < 0 && foopipeApp.playlists.length === 0
                            text: "No playlists yet. Create one above, or tap \"+ Playlist\" on a video."
                            color: secondaryText
                            horizontalAlignment: Text.AlignHCenter
                        }
                    }
                }
                Item {
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 8

                        Text {
                            text: "Library and history"
                            color: primaryText
                            font.bold: true
                            font.pixelSize: 18
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                Layout.fillWidth: true
                                text: "Watch history (" + foopipeApp.watchHistory.length + ")"
                                color: primaryText
                                font.bold: true
                                font.pixelSize: 15
                            }
                            Button {
                                text: "Clear all"
                                enabled: foopipeApp.watchHistory.length > 0
                                onClicked: {
                                    clearHistoryDialog.which = "watch"
                                    clearHistoryDialog.open()
                                }
                            }
                        }
                        Text {
                            Layout.fillWidth: true
                            visible: foopipeApp.watchHistory.length === 0
                            text: "Videos you play appear here. Tap one to play it again."
                            color: secondaryText
                            wrapMode: Text.Wrap
                        }

                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.preferredHeight: 3
                            visible: foopipeApp.watchHistory.length > 0
                            clip: true
                            spacing: 6
                            model: foopipeApp.watchHistory.length
                            delegate: Rectangle {
                                readonly property var entry: foopipeApp.watchHistory[index] || ({})
                                readonly property bool isLoaded: playerBusy && entry.mediaId === loadedMediaId
                                width: ListView.view.width
                                height: 68
                                radius: 10
                                color: surfaceBackground
                                border.width: isLoaded ? 3 : 1
                                border.color: isLoaded ? serviceAccent : (isDarkTheme ? "#334155" : "#d7dfdb")

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 10
                                    anchors.rightMargin: 6
                                    spacing: 6
                                    Item {
                                        Layout.fillWidth: true
                                        Layout.fillHeight: true
                                        ColumnLayout {
                                            anchors.fill: parent
                                            anchors.topMargin: 8
                                            anchors.bottomMargin: 8
                                            spacing: 2
                                            Text {
                                                Layout.fillWidth: true
                                                text: (isLoaded ? "\u25b6 " : "") + (entry.title || entry.mediaId || "")
                                                color: primaryText
                                                font.bold: true
                                                font.pixelSize: 14
                                                elide: Text.ElideRight
                                            }
                                            Text {
                                                Layout.fillWidth: true
                                                text: historyDetails(entry)
                                                color: secondaryText
                                                font.pixelSize: 12
                                                elide: Text.ElideRight
                                            }
                                        }
                                        MouseArea {
                                            anchors.fill: parent
                                            onClicked: playFromHistory(entry)
                                        }
                                    }
                                    Button {
                                        implicitWidth: 44
                                        text: "\u25b6"
                                        onClicked: playFromHistory(entry)
                                    }
                                    Button {
                                        implicitWidth: 44
                                        text: "\u2715"
                                        onClicked: foopipeApp.removeWatchHistoryItem(entry.serviceId, entry.mediaId)
                                    }
                                }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                Layout.fillWidth: true
                                text: "Search history (" + foopipeApp.recentSearches.length + ")"
                                color: primaryText
                                font.bold: true
                                font.pixelSize: 15
                            }
                            Button {
                                text: "Clear all"
                                enabled: foopipeApp.recentSearches.length > 0
                                onClicked: {
                                    clearHistoryDialog.which = "search"
                                    clearHistoryDialog.open()
                                }
                            }
                        }

                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.preferredHeight: 2
                            clip: true
                            model: foopipeApp.recentSearches.length
                            delegate: ItemDelegate {
                                readonly property string searchText: foopipeApp.recentSearches[index] || ""
                                width: ListView.view.width
                                contentItem: RowLayout {
                                    Text {
                                        Layout.fillWidth: true
                                        text: "\u2315  " + searchText
                                        color: primaryText
                                        elide: Text.ElideRight
                                    }
                                    Button {
                                        implicitWidth: 44
                                        text: "\u2715"
                                        onClicked: foopipeApp.removeRecentSearch(searchText)
                                    }
                                }
                                onClicked: {
                                    searchInput.text = searchText
                                    activeView = 0
                                    runSearch()
                                }
                            }
                        }
                    }
                }

                Item {
                    Flickable {
                        anchors.fill: parent
                        contentWidth: width
                        contentHeight: settingsContent.height + 32
                        clip: true

                        ColumnLayout {
                            id: settingsContent
                            x: root.isCompact ? 12 : 24
                            width: root.width < 568 ? root.width - 24 : Math.min(720, root.width - 48)
                            y: 16
                            spacing: 12

                            Text {
                                text: "Settings"
                                color: primaryText
                                font.pixelSize: 24
                                font.bold: true
                            }

                            Text {
                                text: foopipeApp.appName + " version " + foopipeApp.version
                                color: secondaryText
                            }

                            Frame {
                                Layout.fillWidth: true
                                padding: 14
                                background: Rectangle { radius: 8; color: surfaceBackground; border.color: isDarkTheme ? "#334155" : "#dde6e1" }

                                ColumnLayout {
                                    anchors.fill: parent
                                    spacing: 8

                                    Text { text: "Appearance"; color: primaryText; font.bold: true }
                                    Repeater {
                                        model: ["Light", "Dark", "True Black"]
                                        delegate: RadioButton {
                                            Layout.fillWidth: true
                                            text: modelData
                                            checked: (modelData === "Light" && themeMode === "light") || (modelData === "Dark" && themeMode === "dark") || (modelData === "True Black" && themeMode === "true_black")
                                            onClicked: setTheme(modelData === "Light" ? "light" : (modelData === "Dark" ? "dark" : "true_black"))
                                            contentItem: Text { text: parent.text; color: primaryText; leftPadding: parent.indicator.width + 8; verticalAlignment: Text.AlignVCenter }
                                        }
                                    }
                                }
                            }

                            Frame {
                                Layout.fillWidth: true
                                padding: 14
                                background: Rectangle { radius: 8; color: surfaceBackground; border.color: isDarkTheme ? "#334155" : "#dde6e1" }

                                ColumnLayout {
                                    anchors.fill: parent
                                    spacing: 8

                                    Text { text: "Content"; color: primaryText; font.bold: true }
                                    ComboBox {
                                        Layout.fillWidth: true
                                        palette.text: primaryText
                                        palette.button: surfaceBackground
                                        palette.buttonText: primaryText
                                        palette.base: surfaceBackground
                                        palette.highlight: serviceAccent
                                        background: Rectangle { radius: 6; color: surfaceBackground; border.color: isDarkTheme ? "#475569" : "#d7dfdb" }
                                        model: ["youtube", "soundcloud", "peertube", "bandcamp", "mediaccc"]
                                        Component.onCompleted: currentIndex = Math.max(0, model.indexOf(foopipeApp.getSetting("defaultService", "youtube").toString()))
                                        onActivated: setPreference("defaultService", currentText)
                                    }
                                }
                            }

                            Frame {
                                Layout.fillWidth: true
                                padding: 14
                                background: Rectangle { radius: 8; color: surfaceBackground; border.color: isDarkTheme ? "#334155" : "#dde6e1" }

                                ColumnLayout {
                                    anchors.fill: parent
                                    spacing: 8

                                    Text { text: "Player"; color: primaryText; font.bold: true }
                                    Switch {
                                        text: "Autoplay next item"
                                        Binding on checked { value: autoplayEnabled }
                                        onToggled: setAutoplay(checked)
                                        contentItem: Text { text: parent.text; color: primaryText; leftPadding: parent.indicator.width + 8; verticalAlignment: Text.AlignVCenter }
                                    }
                                    Text { text: "Video quality"; color: secondaryText }
                                    ComboBox {
                                        id: videoQualityBox
                                        Layout.fillWidth: true
                                        palette.text: primaryText
                                        palette.button: surfaceBackground
                                        palette.buttonText: primaryText
                                        palette.base: surfaceBackground
                                        palette.highlight: serviceAccent
                                        background: Rectangle { radius: 6; color: surfaceBackground; border.color: isDarkTheme ? "#475569" : "#d7dfdb" }
                                        // Stored values, see core/playback/StreamSelection.h.
                                        readonly property var values: ["best", "1080", "720", "480", "low"]
                                        model: ["Best available", "Up to 1080p", "Up to 720p", "Up to 480p", "Lowest (data saver)"]
                                        Component.onCompleted: currentIndex = Math.max(0, values.indexOf(foopipeApp.getSetting("videoQuality", "720").toString()))
                                        onActivated: setPreference("videoQuality", values[currentIndex])
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: "For videos offered in several sizes, such as media.ccc talks. Applies from the next video."
                                        color: secondaryText
                                        font.pixelSize: 12
                                        wrapMode: Text.WordWrap
                                    }
                                    Switch {
                                        text: "Audio only (no video)"
                                        checked: foopipeApp.getSetting("audioOnly", "false").toString() === "true"
                                        onToggled: setPreference("audioOnly", checked ? "true" : "false")
                                        contentItem: Text { text: parent.text; color: primaryText; leftPadding: parent.indicator.width + 8; verticalAlignment: Text.AlignVCenter; wrapMode: Text.WordWrap }
                                    }
                                    Switch {
                                        text: "Background playback"
                                        checked: foopipeApp.getSetting("backgroundPlayback", "false").toString() === "true"
                                        onToggled: setPreference("backgroundPlayback", checked ? "true" : "false")
                                        contentItem: Text { text: parent.text; color: primaryText; leftPadding: parent.indicator.width + 8; verticalAlignment: Text.AlignVCenter }
                                    }
                                }
                            }

                            Frame {
                                Layout.fillWidth: true
                                padding: 14
                                background: Rectangle { radius: 8; color: surfaceBackground; border.color: isDarkTheme ? "#334155" : "#dde6e1" }

                                ColumnLayout {
                                    anchors.fill: parent
                                    spacing: 8
                                    Text { text: "Downloads and privacy"; color: primaryText; font.bold: true }
                                    ComboBox {
                                        Layout.fillWidth: true
                                        palette.text: primaryText
                                        palette.button: surfaceBackground
                                        palette.buttonText: primaryText
                                        palette.base: surfaceBackground
                                        palette.highlight: serviceAccent
                                        background: Rectangle { radius: 6; color: surfaceBackground; border.color: isDarkTheme ? "#475569" : "#d7dfdb" }
                                        model: ["Best available", "Audio only", "High quality", "Data saver"]
                                    }
                                    Switch {
                                        text: "Confirm downloads on mobile data"
                                        checked: foopipeApp.getSetting("confirmMobileDownloads", "true").toString() === "true"
                                        onToggled: setPreference("confirmMobileDownloads", checked ? "true" : "false")
                                        contentItem: Text { text: parent.text; color: primaryText; leftPadding: parent.indicator.width + 8; verticalAlignment: Text.AlignVCenter }
                                    }
                                    Switch {
                                        text: "Save watch history"
                                        checked: foopipeApp.getSetting("saveWatchHistory", "true").toString() === "true"
                                        onToggled: setPreference("saveWatchHistory", checked ? "true" : "false")
                                        contentItem: Text { text: parent.text; color: primaryText; leftPadding: parent.indicator.width + 8; verticalAlignment: Text.AlignVCenter }
                                    }
                                    Switch {
                                        text: "Save search history"
                                        checked: foopipeApp.getSetting("saveSearchHistory", "true").toString() === "true"
                                        onToggled: setPreference("saveSearchHistory", checked ? "true" : "false")
                                        contentItem: Text { text: parent.text; color: primaryText; leftPadding: parent.indicator.width + 8; verticalAlignment: Text.AlignVCenter }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        Item {
            id: playerScreen
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: activeView === 6

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: playerFullScreen ? 0 : (root.isCompact ? 12 : 24)
                spacing: playerFullScreen ? 0 : 10

                RowLayout {
                    visible: !playerFullScreen
                    Layout.fillWidth: true

                    Button {
                        text: "Back"
                        onClicked: activeView = 0
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1   // take the space left, not the title's length
                        spacing: 2
                        Text {
                            Layout.fillWidth: true
                            text: selectedResult ? selectedResult.title : "Now playing"
                            color: primaryText
                            font.pixelSize: 17
                            font.bold: true
                            wrapMode: Text.Wrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                        }
                        Text {
                            Layout.fillWidth: true
                            text: selectedResult ? (selectedResult.author || selectedResult.type) : ""
                            color: secondaryText
                            font.pixelSize: 12
                            elide: Text.ElideRight
                        }
                    }

                }

                // Playlist playback: position and previous/next.
                RowLayout {
                    Layout.fillWidth: true
                    visible: queueActive && !playerFullScreen
                    spacing: 8
                    AccentButton {
                        primary: false
                        implicitHeight: 40
                        font.pixelSize: 14
                        text: "\u23ee Prev"
                        enabled: playQueueIndex > 0
                        onClicked: playQueueAt(playQueueIndex - 1)
                    }
                    Text {
                        Layout.fillWidth: true
                        text: "Playlist: " + playQueueName + "  \u00b7  " + (playQueueIndex + 1) + " / " + playQueue.length
                        color: primaryText
                        font.bold: true
                        font.pixelSize: 13
                        horizontalAlignment: Text.AlignHCenter
                        elide: Text.ElideRight
                    }
                    AccentButton {
                        primary: false
                        implicitHeight: 40
                        font.pixelSize: 14
                        text: "Next \u23ed"
                        enabled: playQueueIndex + 1 < playQueue.length
                        onClicked: playQueueAt(playQueueIndex + 1)
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 160
                    Layout.preferredHeight: root.height * 0.52
                    color: "#000000"
                    radius: playerFullScreen ? 0 : 8
                    clip: true

                    // In full screen a tap shows the controls for a few seconds.
                    MouseArea {
                        anchors.fill: parent
                        z: 4
                        enabled: playerFullScreen
                        onClicked: fullScreenControls.show()
                    }

                    // Full-screen toggle in the corner of the video.
                    Rectangle {
                        z: 6
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 8
                        width: fullScreenLabel.implicitWidth + 24
                        height: 36
                        radius: 18
                        color: "#a6000000"
                        visible: !playerFullScreen || fullScreenControls.shown
                        Text {
                            id: fullScreenLabel
                            anchors.centerIn: parent
                            text: playerFullScreen ? "\u2715  Exit full screen" : "Full screen"
                            color: "#ffffff"
                            font.pixelSize: 13
                            font.bold: true
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: setPlayerFullScreen(!playerFullScreen)
                        }
                    }

                    Rectangle {
                        id: fullScreenControls
                        property bool shown: false
                        function show() {
                            shown = true
                            fullScreenHide.restart()
                        }
                        z: 6
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        height: 76
                        color: "#a6000000"
                        visible: playerFullScreen && shown
                        Timer {
                            id: fullScreenHide
                            interval: 4000
                            onTriggered: fullScreenControls.shown = false
                        }
                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 8
                            Text {
                                text: formatPlaybackTime(lastPosition) + " / " + formatPlaybackTime(mediaPlayer.duration)
                                color: "#ffffff"
                                font.pixelSize: 13
                                font.bold: true
                            }
                            Item { Layout.fillWidth: true }
                            AccentButton {
                                primary: false
                                font.pixelSize: 14
                                text: "\u221210s"
                                enabled: canSeek
                                onClicked: {
                                    seekTo(lastPosition - 10000)
                                    fullScreenControls.show()
                                }
                            }
                            AccentButton {
                                glyph: mediaPlayer.playbackState === MediaPlayer.PlayingState ? "\u275a\u275a" : "\u25b6"
                                text: mediaPlayer.playbackState === MediaPlayer.PlayingState ? "Pause" : "Play"
                                onClicked: {
                                    if (mediaPlayer.playbackState === MediaPlayer.PlayingState)
                                        foopipeApp.pausePlayback()
                                    else
                                        foopipeApp.resumePlayback()
                                    fullScreenControls.show()
                                }
                            }
                            AccentButton {
                                primary: false
                                font.pixelSize: 14
                                text: "+10s"
                                enabled: canSeek
                                onClicked: {
                                    seekTo(lastPosition + 10000)
                                    fullScreenControls.show()
                                }
                            }
                        }
                    }

                    // Thumbnail until playback starts. Ubuntu Touch's media-hub plugin
                    // never emits videoAvailableChanged, so mediaPlayer.hasVideo stays
                    // false and cannot be used to decide what to show.
                    Image {
                        anchors.fill: parent
                        source: selectedResult && selectedResult.thumbnailUrl ? selectedResult.thumbnailUrl : ""
                        fillMode: Image.PreserveAspectFit
                        asynchronous: true
                        visible: mediaPlayer.playbackState !== MediaPlayer.PlayingState
                            && mediaPlayer.playbackState !== MediaPlayer.PausedState
                    }

                    // Must exist and stay visible for the whole session: media-hub only
                    // starts playback once this VideoOutput has handed it a GL consumer.
                    VideoOutput {
                        anchors.fill: parent
                        source: mediaPlayer
                        fillMode: VideoOutput.PreserveAspectFit
                    }

                    // Getting a YouTube stream takes 15-20 s on a phone; say so on
                    // the video itself instead of only in the status line.
                    // Opaque while a new media loads, so the old video's last
                    // frame (VideoOutput keeps it) is covered by the new one's
                    // thumbnail.
                    Rectangle {
                        anchors.fill: parent
                        radius: parent.radius
                        z: 3
                        color: "#000000"
                        visible: (foopipeApp.workInProgress || awaitingPlayback) && activeView === 6
                        Image {
                            anchors.fill: parent
                            source: selectedResult && selectedResult.thumbnailUrl ? selectedResult.thumbnailUrl : ""
                            fillMode: Image.PreserveAspectFit
                            asynchronous: true
                            opacity: 0.35
                        }
                        ColumnLayout {
                            anchors.centerIn: parent
                            width: parent.width - 48
                            spacing: 10
                            BusyIndicator {
                                Layout.alignment: Qt.AlignHCenter
                                running: parent.parent.visible
                                palette.dark: "#ffffff"
                            }
                            Text {
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignHCenter
                                text: foopipeApp.workInProgress ? "Loading video…" : "Starting playback…"
                                color: "#ffffff"
                                font.pixelSize: 18
                                font.bold: true
                            }
                            Text {
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignHCenter
                                elide: Text.ElideRight
                                text: loadedTitle
                                color: "#ffffff"
                                font.pixelSize: 14
                            }
                            Text {
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignHCenter
                                wrapMode: Text.Wrap
                                visible: foopipeApp.workInProgress
                                text: "Fetching the stream usually takes 15–20 seconds."
                                color: "#e5e7eb"
                                font.pixelSize: 13
                            }
                            Text {
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignHCenter
                                wrapMode: Text.Wrap
                                text: waitingMessage
                                font.italic: true
                                color: "#e5e7eb"
                                font.pixelSize: 13
                            }
                        }
                    }

                    ProgressBar {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        anchors.margins: 12
                        visible: mediaPlayer.status === MediaPlayer.Loading
                            || mediaPlayer.status === MediaPlayer.Buffering
                            || mediaPlayer.status === MediaPlayer.Stalled
                        indeterminate: true
                    }
                }

                RowLayout {
                    visible: !playerFullScreen
                    Layout.fillWidth: true
                    Text { text: formatPlaybackTime(lastPosition); color: secondaryText }
                    Slider {
                        id: seekSlider
                        Layout.fillWidth: true
                        from: 0
                        to: Math.max(1, mediaPlayer.duration)
                        enabled: canSeek
                        // Seek once on release: media-hub drops seeks that come
                        // less than 250 ms apart, so seeking while dragging
                        // landed at a random point of the drag.
                        property real dragTarget: 0
                        onMoved: dragTarget = value
                        onPressedChanged: if (!pressed) seekTo(dragTarget)
                    }
                    Binding {
                        target: seekSlider
                        property: "value"
                        value: lastPosition
                        when: !seekSlider.pressed
                    }
                    Text { text: formatPlaybackTime(mediaPlayer.duration); color: secondaryText }
                }

                Text {
                    visible: !playerFullScreen
                    Layout.fillWidth: true
                    text: playbackDetails()
                    color: secondaryText
                    font.pixelSize: 12
                    elide: Text.ElideRight
                }

                RowLayout {
                    visible: !playerFullScreen
                    Layout.fillWidth: true
                    // Buttons share the row equally; at their natural widths four
                    // buttons are wider than a phone screen and pushed the whole
                    // player page past the right edge.
                    spacing: 8
                    AccentButton {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 2
                        primary: false
                        font.pixelSize: 14
                        leftPadding: 4
                        rightPadding: 4
                        text: "−10s"
                        enabled: canSeek
                        onClicked: seekTo(lastPosition - 10000)
                    }
                    AccentButton {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 4
                        implicitHeight: 54
                        leftPadding: 4
                        rightPadding: 4
                        font.pixelSize: root.isCompact ? 15 : 16
                        glyph: mediaPlayer.playbackState === MediaPlayer.PlayingState ? "❚❚" : "▶"
                        text: mediaPlayer.playbackState === MediaPlayer.PlayingState ? "Pause" : "Play"
                        enabled: mediaPlayer.source.toString().length > 0
                        onClicked: mediaPlayer.playbackState === MediaPlayer.PlayingState
                            ? foopipeApp.pausePlayback()
                            : foopipeApp.resumePlayback()
                    }
                    AccentButton {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 2
                        primary: false
                        font.pixelSize: 14
                        leftPadding: 4
                        rightPadding: 4
                        text: "+10s"
                        enabled: canSeek
                        onClicked: seekTo(lastPosition + 10000)
                    }
                    AccentButton {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 2
                        primary: false
                        font.pixelSize: 14
                        Layout.maximumWidth: root.isCompact ? 56 : 200
                        leftPadding: 4
                        rightPadding: 4
                        glyph: "■"
                        text: root.isCompact ? "" : "Stop"
                        enabled: mediaPlayer.source.toString().length > 0 || foopipeApp.workInProgress
                        onClicked: {
                            userStopped = true
                            startWatchdog.stop()
                            foopipeApp.cancelPendingPlayback()
                            awaitingPlayback = false
                            foopipeApp.stopPlayback()
                        }
                    }
                }

                // Shown when the video didn't start (#48): play the sound only,
                // once or from now on. When the media service is stuck, say
                // so and that a restart helps.
                Rectangle {
                    Layout.fillWidth: true
                    visible: (videoFailed || mediaServiceStuck) && !playerFullScreen
                    implicitHeight: videoFailedColumn.implicitHeight + 24
                    radius: 8
                    color: surfaceBackground
                    border.color: serviceAccent

                    ColumnLayout {
                        id: videoFailedColumn
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8

                        Text {
                            Layout.fillWidth: true
                            text: !mediaServiceStuck
                                ? "The video did not start. Play the sound instead?"
                                : audioFallbackTried
                                ? "Not even the sound started. The phone's sound service has probably stopped, so other apps can't play either. Restart the phone, then try again."
                                : "Nothing started, although videos have played on this phone before. The phone's sound service has probably stopped, so other apps can't play either. Restart the phone, then try again."
                            color: primaryText
                            wrapMode: Text.WordWrap
                        }
                        GridLayout {
                            Layout.fillWidth: true
                            visible: videoFailed
                            columns: root.isCompact ? 1 : 2
                            columnSpacing: 8
                            rowSpacing: 8
                            AccentButton {
                                Layout.fillWidth: true
                                glyph: "\u266b"
                                text: "Play audio only"
                                onClicked: {
                                    videoFailed = false
                                    mediaServiceStuck = false
                                    audioFallbackTried = true
                                    awaitingPlayback = true
                                    foopipeApp.playAudioOnly()
                                }
                            }
                            AccentButton {
                                Layout.fillWidth: true
                                primary: false
                                text: "Always audio only"
                                onClicked: {
                                    setPreference("audioOnly", "true")
                                    videoFailed = false
                                    mediaServiceStuck = false
                                    audioFallbackTried = true
                                    awaitingPlayback = true
                                    foopipeApp.playAudioOnly()
                                    showToast("Audio only is on. Switch it off in Settings \u203a Player.")
                                }
                            }
                        }
                    }
                }

                // Ubuntu Touch's media plugin ignores per-player volume (its
                // setVolume drops the value) and reports 1.0 as "1%", so the
                // slider could never work there. Point to the volume keys instead.
                Text {
                    Layout.fillWidth: true
                    visible: !playerFullScreen && Qt.platform.pluginName === "ubuntumirclient"
                    text: "Volume: use the phone's volume buttons"
                    color: secondaryText
                }

                // Actions for the media in the player, and autoplay.
                RowLayout {
                    Layout.fillWidth: true
                    visible: !playerFullScreen
                    spacing: 8
                    AccentButton {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 2
                        implicitHeight: 44
                        primary: false
                        font.pixelSize: 14
                        glyph: "+"
                        text: "Playlist"
                        enabled: selectedResult !== null && !selectedResult.local
                        onClicked: addSelectedToPlaylist()
                    }
                    AccentButton {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 2
                        implicitHeight: 44
                        primary: false
                        font.pixelSize: 14
                        glyph: "\u2193"
                        text: "Download"
                        enabled: selectedResult !== null && !selectedResult.local
                        onClicked: downloadSelected()
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: !playerFullScreen
                    spacing: 6
                    Switch {
                        id: autoplaySwitch
                        // A Binding survives the user's own toggles, so the
                        // switch also follows changes made in Settings.
                        Binding on checked { value: autoplayEnabled }
                        onToggled: {
                            setAutoplay(checked)
                            showToast(checked ? "Autoplay on: the next item starts by itself"
                                              : "Autoplay off: playback stops at the end")
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        text: !autoplayEnabled ? "Autoplay off"
                            : (upNext() !== null ? "Autoplay \u00b7 Up next: " + upNext().title
                                                 : "Autoplay on \u00b7 nothing queued next")
                        color: autoplayEnabled ? primaryText : secondaryText
                        font.pixelSize: 13
                        elide: Text.ElideRight
                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                autoplaySwitch.toggle()
                                autoplaySwitch.toggled()
                            }
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: !playerFullScreen && Qt.platform.pluginName !== "ubuntumirclient"
                    Text { text: "Volume"; color: secondaryText }
                    Slider {
                        id: volumeSlider
                        Layout.preferredWidth: root.isCompact ? 140 : 220
                        from: 0
                        to: 1
                        stepSize: 0.05
                        value: mediaPlayer.volume
                        onMoved: mediaPlayer.volume = value
                    }
                    Text {
                        Layout.preferredWidth: 42
                        text: Math.round(mediaPlayer.volume * 100) + "%"
                        color: secondaryText
                    }
                    Item { Layout.fillWidth: true }
                }

                Label {
                    visible: !playerFullScreen
                    Layout.fillWidth: true
                    text: mediaPlayer.error !== MediaPlayer.NoError
                        ? mediaPlayer.errorString
                        : (mediaPlayer.status === MediaPlayer.Buffering || mediaPlayer.status === MediaPlayer.Stalled
                            ? "Buffering..."
                            : foopipeApp.status)
                    color: secondaryText
                    wrapMode: Text.Wrap
                }
            }
        }

        // Download banner: progress of the running download, or a short
        // "saved"/"failed" notice. Tapping it opens the Downloads page.
        Rectangle {
            id: downloadBanner
            readonly property var current: runningDownloads.length > 0 ? runningDownloads[0] : null
            readonly property bool showProgress: current !== null && current.state === "downloading"
            Layout.fillWidth: true
            Layout.preferredHeight: 58
            visible: activeView !== 1 && !playerFullScreen && (showProgress || downloadNotice.length > 0)
            color: downloadNoticeFailed && !showProgress ? "#dc2626" : primaryText

            MouseArea {
                anchors.fill: parent
                onClicked: {
                    downloadNotice = ""
                    activeView = 1
                }
            }
            ColumnLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                anchors.topMargin: 8
                anchors.bottomMargin: 8
                spacing: 6
                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        Layout.fillWidth: true
                        text: downloadBanner.showProgress
                            ? "\u2193  Downloading " + downloadBanner.current.title
                            : downloadNotice
                        color: pageBackground
                        font.bold: true
                        font.pixelSize: 14
                        elide: Text.ElideRight
                    }
                    Text {
                        text: downloadBanner.showProgress
                            ? ((downloadBanner.current.totalBytes || 0) > 0
                                ? downloadBanner.current.progress + "%"
                                : formatBytes(downloadBanner.current.downloadedBytes))
                            : "Show \u203a"
                        color: pageBackground
                        font.bold: true
                        font.pixelSize: 14
                    }
                }
                ProgressBar {
                    Layout.fillWidth: true
                    visible: downloadBanner.showProgress
                    value: downloadBanner.current ? (downloadBanner.current.progress || 0) / 100 : 0
                    indeterminate: downloadBanner.current !== null && (downloadBanner.current.totalBytes || 0) <= 0
                    palette.dark: serviceAccent
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: root.isCompact ? 68 : 72
            visible: activeView !== 6
            color: surfaceBackground

            RowLayout {
                anchors.fill: parent
                spacing: 0

                Repeater {
                    model: [
                        { label: "Feed", icon: "⌂" },
                        { label: "Downloads", icon: "↓" },
                        { label: "Subscriptions", icon: "♥" },
                        { label: "Playlists", icon: "▤" },
                        { label: "Library", icon: "◷" }
                    ]
                    delegate: ItemDelegate {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        onClicked: {
                            activeView = index
                        }
                        contentItem: Column {
                            spacing: 2
                            anchors.centerIn: parent
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: modelData.icon
                                font.pixelSize: root.isCompact ? 19 : 21
                                color: activeView === index ? serviceAccent : secondaryText
                            }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: modelData.label
                                font.pixelSize: root.isCompact ? 10 : 12
                                color: activeView === index ? serviceAccent : secondaryText
                            }
                        }
                        background: Rectangle {
                            radius: 8
                            color: activeView === index ? serviceAccentSoft : "transparent"
                            border.width: activeView === index ? 2 : 0
                            border.color: activeView === index ? serviceAccent : "transparent"
                            scale: activeView === index ? 1.04 : 1.0
                        }
                    }
                }
            }
        }
    }

    }

    // media-hub sometimes drops a new HTTP stream right after a switch
    // (GST_STREAM_ERROR_FAILED in its log, e.g. on Next in a playlist): it
    // resets its pipeline, never tells the app, and the player sits at 0:00
    // showing the old picture. If a new source shows no progress, reload it
    // once; if that fails too, stop and say so instead of looking stuck.
    property int startRetries: 0
    // The watchdog's reload passes through an empty source, which media-hub
    // answers with "Failed to open uri"; ignore errors while it reloads (#49).
    property bool reloadingSource: false
    // The video didn't start even after the reload: offer the audio stream
    // instead (some devices can't decode video at all, #48).
    property bool videoFailed: false
    property bool audioFallbackTried: false
    // Nothing starts although this phone has played video before, or not
    // even the sound starts: the phone's media service is stuck, e.g. after
    // the sound service (PulseAudio) crashed and media-hub kept talking to
    // the dead instance. Only a restart helps; the app can't do it itself.
    property bool mediaServiceStuck: false
    property bool videoPlayedOnDevice: foopipeApp.getSetting("videoPlayedOnDevice", "false").toString() === "true"

    Timer {
        id: reloadGuard
        interval: 3000
        onTriggered: reloadingSource = false
    }

    Timer {
        id: startWatchdog
        interval: 20000
        onTriggered: {
            const source = foopipeApp.playbackSource.toString()
            // Ask the app whether it wants to play, not mediaPlayer: when
            // media-hub hangs (#48) the player's own state is meaningless.
            if (userStopped || source.length === 0 || mediaPlayer.position > 0
                    || foopipeApp.playbackState !== 1)
                return
            if (startRetries < 1) {
                startRetries += 1
                foopipeApp.status = "The stream did not start, trying again..."
                sourceChangedAt = Date.now()
                reloadingSource = true
                reloadGuard.restart()
                mediaPlayer.stop()
                mediaPlayer.source = ""
                mediaPlayer.source = source
                mediaPlayer.play()
                restart()
            } else {
                awaitingPlayback = false
                const audio = foopipeApp.extractedVideo.audioStreams || []
                mediaServiceStuck = audioFallbackTried || videoPlayedOnDevice
                videoFailed = !audioFallbackTried && audio.length > 0
                foopipeApp.status = mediaServiceStuck
                    ? "Nothing started. Restart the phone, then try again."
                    : videoFailed
                    ? "The video did not start on this device."
                    : "Could not start this stream. Press Play to try again."
                foopipeApp.stopPlayback()
            }
        }
    }

    MediaPlayer {
        id: mediaPlayer
        autoPlay: false
        volume: 0.8
        onPositionChanged: {
            if (position < 0 || (duration > 0 && position > duration))
                return
            if (position > 0 && !videoPlayedOnDevice && !audioFallbackTried
                    && foopipeApp.getSetting("audioOnly", "false").toString() !== "true") {
                // This phone can play video; remembered so a later failure
                // points at the media service, not the device.
                videoPlayedOnDevice = true
                setPreference("videoPlayedOnDevice", "true")
            }
            if (position > 0 && mediaServiceStuck)
                mediaServiceStuck = false
            if (position > 0 && startWatchdog.running) {
                startWatchdog.stop()
                // The retry worked: replace "trying again..." with the
                // normal status.
                if (startRetries > 0)
                    foopipeApp.status = "Player ready"
            }
            if (pendingSeek >= 0) {
                // Seek lands on a keyframe, possibly a few seconds early.
                if (Math.abs(position - pendingSeek) > 5000)
                    return
                pendingSeek = -1
            }
            lastPosition = position
            playedPosition = position
            if (duration > 0)
                playedDuration = duration
        }
        onPlaybackStateChanged: {
            if (playbackState === MediaPlayer.StoppedState) {
                pendingSeek = -1
                lastPosition = 0
                // At a real end media-hub stops first and reports
                // EndOfMedia afterwards (or not at all); check once both
                // have arrived.
                Qt.callLater(handleMediaEnd)
            }
            if (playbackState === MediaPlayer.PlayingState) {
                awaitingPlayback = false
                userStopped = false
            }
        }
        onSourceChanged: {
            pendingSeek = -1
            lastPosition = 0
            playedPosition = 0
            playedDuration = 0
            endHandled = false
            userStopped = false
        }
        onError: {
            if (reloadingSource)
                return
            if (error !== MediaPlayer.NoError) {
                awaitingPlayback = false
                foopipeApp.status = errorString
                foopipeApp.stopPlayback()
            }
        }
        onStatusChanged: {
            if (status === MediaPlayer.EndOfMedia)
                handleMediaEnd()
        }
    }

    Connections {
        target: foopipeApp
        function onExtractedVideoChanged() { refreshDownloadFormats() }
        function onFeedResultsChanged() { searchResults = foopipeApp.feedResults }
        function onWorkInProgressChanged() {
            // Extraction ended without a stream: nothing will start playing.
            // The status is set right after workInProgress, so check later.
            if (!foopipeApp.workInProgress && awaitingPlayback)
                Qt.callLater(function() {
                    if (!foopipeApp.workInProgress && foopipeApp.status !== "Player ready")
                        awaitingPlayback = false
                })
        }
        function onFeedPageLoaded(page, added) {
            loadingMore = false
            if (page > 1 && added > 0)
                feedPage = page
            feedHasMore = added > 0
            if (page > 1 && added === 0)
                showToast("No more results")
        }
        function onPendingDownloadCountChanged() {
            checkFinishedDownloads()
            if (activeView === 1 && !savedFilesRefresh.running)
                savedFilesRefresh.start()
        }
        function onPlaybackSourceChanged() {
            sourceChangedAt = Date.now()
            startRetries = 0
            mediaPlayer.stop()
            mediaPlayer.source = foopipeApp.playbackSource
            if (foopipeApp.playbackSource.toString().length > 0)
                startWatchdog.restart()
            else
                startWatchdog.stop()
        }
        function onPlaybackStateChanged() {
            if (foopipeApp.playbackState === 1)
                mediaPlayer.play()
            else if (foopipeApp.playbackState === 2)
                mediaPlayer.pause()
            else
                mediaPlayer.stop()
        }
    }

    Timer {
        // Save where the media is, every 5 s while it plays (also from
        // other pages), for the watch history.
        interval: 5000
        repeat: true
        running: mediaPlayer.playbackState === MediaPlayer.PlayingState
        onTriggered: {
            if (selectedWatchMediaId.length > 0 && selectedWatchMediaId === loadedMediaId) {
                foopipeApp.saveWatchPosition(watchServiceId, selectedWatchMediaId, loadedTitle,
                                           Math.floor(lastPosition / 1000))
            }
        }
    }

    // Short message near the top of the screen.
    function showToast(message) {
        toastText.text = message
        toast.opacity = 1
        toastTimer.restart()
    }

    Rectangle {
        id: toast
        parent: Overlay.overlay
        z: 1000
        anchors.horizontalCenter: parent.horizontalCenter
        y: 70
        width: Math.min(root.width - 32, toastText.implicitWidth + 32)
        height: toastText.implicitHeight + 22
        radius: height / 2
        color: isDarkTheme ? "#f8fafc" : "#172126"
        opacity: 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 250 } }
        Text {
            id: toastText
            anchors.centerIn: parent
            width: Math.min(implicitWidth, root.width - 64)
            color: isDarkTheme ? "#172126" : "#ffffff"
            font.pixelSize: 14
            font.bold: true
            elide: Text.ElideRight
        }
        MouseArea {
            anchors.fill: parent
            onClicked: {
                toast.opacity = 0
                activeView = 1
            }
        }
    }
    Timer {
        id: toastTimer
        interval: 3000
        onTriggered: toast.opacity = 0
    }

    Dialog {
        id: deleteDialog
        property var file: null
        anchors.centerIn: parent
        width: Math.min(root.width - 24, 520)
        modal: true
        title: "Delete file?"
        standardButtons: Dialog.Yes | Dialog.Cancel
        background: Rectangle { radius: 12; color: isTrueBlack ? "#000000" : surfaceBackground; border.color: isDarkTheme ? "#334155" : "#d7dfdb" }
        Text {
            width: parent.width
            wrapMode: Text.Wrap
            color: primaryText
            text: (deleteDialog.file ? deleteDialog.file.name : "") + "\n\nThe file is removed from the phone. This cannot be undone."
        }
        onAccepted: {
            if (file && foopipeApp.deleteDownloadedFile(file.path))
                foopipeApp.status = "Deleted " + file.name
            refreshSavedFiles()
        }
    }

    Dialog {
        id: playlistPickerDialog
        property var media: null
        anchors.centerIn: parent
        width: Math.min(root.width - 24, 520)
        height: Math.min(root.height - 24, 480)
        modal: true
        title: "Add to playlist"
        standardButtons: Dialog.Cancel
        background: Rectangle { radius: 12; color: isTrueBlack ? "#000000" : surfaceBackground; border.color: isDarkTheme ? "#334155" : "#d7dfdb" }
        onOpened: newPlaylistField.text = ""

        function addTo(playlistId, name) {
            const result = foopipeApp.addToPlaylist(playlistId, media, playlistId < 0 ? name : "")
            if (result === "added")
                showToast("\u2713 Added to " + name)
            else if (result === "duplicate")
                showToast("Already in " + name)
            else
                showToast("\u26a0 Could not add to the playlist")
            close()
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            Text {
                Layout.fillWidth: true
                text: playlistPickerDialog.media ? playlistPickerDialog.media.title : ""
                color: secondaryText
                elide: Text.ElideRight
            }
            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 4
                model: foopipeApp.playlists
                delegate: ItemDelegate {
                    width: ListView.view.width
                    height: 52
                    background: Rectangle {
                        radius: 8
                        color: parent.down ? serviceAccentSoft : panelBackground
                        border.color: isDarkTheme ? "#334155" : "#d7dfdb"
                    }
                    contentItem: RowLayout {
                        Text {
                            Layout.fillWidth: true
                            text: "+  " + modelData.name
                            color: primaryText
                            font.bold: true
                            elide: Text.ElideRight
                        }
                        Text {
                            text: modelData.itemCount === 1 ? "1 item" : modelData.itemCount + " items"
                            color: secondaryText
                            font.pixelSize: 12
                        }
                    }
                    onClicked: playlistPickerDialog.addTo(modelData.id, modelData.name)
                }
            }
            Text {
                Layout.fillWidth: true
                visible: foopipeApp.playlists.length === 0
                text: "No playlists yet. Create one:"
                color: secondaryText
            }
            RowLayout {
                Layout.fillWidth: true
                TextField {
                    id: newPlaylistField
                    Layout.fillWidth: true
                    placeholderText: "New playlist name"
                    placeholderTextColor: secondaryText
                    color: primaryText
                    background: Rectangle {
                        radius: 6
                        color: surfaceBackground
                        border.color: newPlaylistField.activeFocus ? serviceAccent : (isDarkTheme ? "#475569" : "#d7dfdb")
                    }
                }
                AccentButton {
                    glyph: "+"
                    text: "Create"
                    font.pixelSize: 14
                    enabled: newPlaylistField.text.trim().length > 0
                    onClicked: playlistPickerDialog.addTo(-1, newPlaylistField.text.trim())
                }
            }
        }
    }

    Dialog {
        id: clearHistoryDialog
        property string which: "watch"
        anchors.centerIn: parent
        width: Math.min(root.width - 24, 520)
        modal: true
        title: which === "watch" ? "Clear watch history?" : "Clear search history?"
        standardButtons: Dialog.Yes | Dialog.Cancel
        background: Rectangle { radius: 12; color: isTrueBlack ? "#000000" : surfaceBackground; border.color: isDarkTheme ? "#334155" : "#d7dfdb" }
        Text {
            width: parent.width
            wrapMode: Text.Wrap
            color: primaryText
            text: clearHistoryDialog.which === "watch"
                ? "All " + foopipeApp.watchHistory.length + " entries are removed. Playlists and downloaded files are kept."
                : "All " + foopipeApp.recentSearches.length + " searches are removed."
        }
        onAccepted: {
            if (which === "watch") {
                foopipeApp.clearWatchHistory()
                showToast("Watch history cleared")
            } else {
                foopipeApp.clearSearchHistory()
                showToast("Search history cleared")
            }
        }
    }

    Dialog {
        id: deletePlaylistDialog
        anchors.centerIn: parent
        width: Math.min(root.width - 24, 520)
        modal: true
        title: "Delete playlist?"
        standardButtons: Dialog.Yes | Dialog.Cancel
        background: Rectangle { radius: 12; color: isTrueBlack ? "#000000" : surfaceBackground; border.color: isDarkTheme ? "#334155" : "#d7dfdb" }
        Text {
            width: parent.width
            wrapMode: Text.Wrap
            color: primaryText
            text: openPlaylistName + "\n\nThe playlist and its list of videos are removed. Downloaded files are kept."
        }
        onAccepted: {
            const id = openPlaylistId
            const name = openPlaylistName
            if (playQueuePlaylistId === id)
                clearQueue()
            if (foopipeApp.deletePlaylist(id))
                showToast("Deleted playlist " + name)
            openPlaylistId = -1
        }
    }

    Dialog {
        id: downloadDialog
        anchors.centerIn: parent
        width: Math.min(root.width - 24, 620)
        height: Math.min(root.height - 24, 480)
        modal: true
        title: "Download media"
        background: Rectangle { radius: 12; color: isTrueBlack ? "#000000" : surfaceBackground; border.color: isDarkTheme ? "#334155" : "#d7dfdb" }

        ColumnLayout {
            anchors.fill: parent
            spacing: 10

            Text {
                Layout.fillWidth: true
                text: foopipeApp.workInProgress
                    ? "Extracting available formats\u2026\n" + waitingMessage
                    : (downloadFormats.length > 0
                        ? "Choose format"
                        : "No downloadable format: this media is only offered as a stream playlist.")
                color: secondaryText
                wrapMode: Text.Wrap
            }
            ProgressBar { Layout.fillWidth: true; visible: foopipeApp.workInProgress; indeterminate: true }

            ComboBox {
                id: formatPicker
                Layout.fillWidth: true
                enabled: downloadFormats.length > 0
                palette.text: primaryText
                palette.button: surfaceBackground
                palette.buttonText: primaryText
                palette.base: surfaceBackground
                palette.highlight: serviceAccent
                background: Rectangle { radius: 6; color: surfaceBackground; border.color: isDarkTheme ? "#475569" : "#d7dfdb" }
                model: downloadFormats.map(function(format) { return format.label })
                onActivated: selectedFormatIndex = currentIndex
            }

            TextField {
                id: downloadFileName
                Layout.fillWidth: true
                placeholderText: "File name"
                placeholderTextColor: secondaryText
                color: primaryText
                background: Rectangle {
                    radius: 6
                    color: surfaceBackground
                    border.color: downloadFileName.activeFocus ? serviceAccent : (isDarkTheme ? "#475569" : "#d7dfdb")
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Text { text: "Threads"; color: primaryText }
                SpinBox {
                    id: threadCount
                    Layout.fillWidth: true
                    from: 1
                    to: 16
                    value: 4
                }
            }

            Text { Layout.fillWidth: true; text: "Files are saved in FooPipe's own Downloads folder. Progress is shown on the Downloads page."; color: secondaryText; wrapMode: Text.Wrap }
        }

        footer: DialogButtonBox {
            palette.window: pageBackground
            palette.windowText: primaryText
            palette.base: surfaceBackground
            palette.text: primaryText
            palette.button: surfaceBackground
            palette.buttonText: primaryText
            palette.highlight: serviceAccent
            Button {
                text: "Download"
                enabled: downloadFormats.length > 0
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
                onClicked: {
                    const format = downloadFormats[selectedFormatIndex]
                    if (format) {
                        const suffix = format.extension || ""
                        let fileName = downloadFileName.text.trim()
                        if (fileName.length === 0)
                            fileName = "FooPipe download"
                        if (!fileName.toLowerCase().endsWith(suffix.toLowerCase()))
                            fileName += suffix
                        if (foopipeApp.downloadUrl(format.url, fileName)) {
                            if (selectedResult) {
                                const files = Object.assign({}, downloadFileByMedia)
                                files[selectedResult.id] = fileName
                                downloadFileByMedia = files
                            }
                            showToast("\u2193 Download started: " + fileName)
                            foopipeApp.status = "Downloading " + fileName
                        } else {
                            showToast("\u26a0 Could not start the download")
                        }
                    }
                    downloadDialog.close()
                }
            }
            Button { text: "Cancel"; DialogButtonBox.buttonRole: DialogButtonBox.RejectRole }
        }
    }

}

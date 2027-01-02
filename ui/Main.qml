import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import QtQuick.Window 2.12
import QtMultimedia 5.12

ApplicationWindow {
    id: root
    width: 1100
    height: 720
    minimumWidth: 280
    // Phones in landscape offer ~320 px of height; a larger minimum made
    // Lomiri enlarge the window past the screen (tablet layout, bottom bar
    // off screen).
    minimumHeight: 240
    visible: true
    title: foopipeApp.appName + " " + foopipeApp.version
    color: pageBackground

    // Responsive layout, mobile first. The phone layout is the base; wider
    // windows (tablets, desktop, convergence) add to it. Widths in logical px.
    //   compact   < 520        phones
    //   medium    520 – 839    tablets in portrait, small windows
    //   expanded  >= 840       tablets in landscape, desktop monitors
    // See docs/UI_DESIGN.md.
    readonly property int compactMaxWidth: 520
    readonly property int expandedMinWidth: 840
    readonly property bool isCompact: width < compactMaxWidth
    readonly property bool isExpanded: width >= expandedMinWidth
    readonly property string layoutClass: isCompact ? "compact" : (isExpanded ? "expanded" : "medium")

    // The four layouts of docs/UI_DESIGN.md, from width and height.
    // "desktop" (monitors, >= 1440 px wide) extends tablet landscape;
    // notebooks (1024-1439) use tablet landscape.
    readonly property string layoutMode: width < 520 ? "phonePortrait"
        : (height < 480 ? "phoneLandscape"
        : (width >= 1440 ? "desktop"
        : (width >= 1024 ? "tabletLandscape" : "tabletPortrait")))
    readonly property bool isDesktopLayout: layoutMode === "desktop"
    // Landscape: navigation rail on the left instead of the bottom bar;
    // on monitors a wider rail with labels next to the icons.
    readonly property bool useRail: layoutMode === "phoneLandscape" || layoutMode === "tabletLandscape" || isDesktopLayout
    readonly property bool useSidePanel: layoutMode === "tabletLandscape" || isDesktopLayout
    onLayoutModeChanged: console.log("FooPipe layout:", layoutMode, width + "x" + height,
                                      "screen", Screen.width + "x" + Screen.height, "dpr", Screen.devicePixelRatio)
    readonly property bool playerSideBySide: !playerFullScreen && useRail

    // Design tokens.
    readonly property int space1: 4
    readonly property int space2: 8
    readonly property int space3: 12
    readonly property int space4: 16
    readonly property int space5: 24
    readonly property int radiusCard: 12
    readonly property int radiusSheet: 20
    // Player controls; a little smaller on a phone on its side.
    readonly property int controlSize: layoutMode === "phoneLandscape" ? 40 : 44
    readonly property int pageMargin: layoutMode === "phonePortrait" || layoutMode === "phoneLandscape" ? 12
        : (isDesktopLayout ? 32 : 24)
    // Lists and settings never grow wider than 960 px (1200 on monitors).
    readonly property int contentWidth: Math.min(isDesktopLayout ? 1200 : 960, root.width
        - (useRail && !playerFullScreen ? navigationRail.width : 0) - 2 * pageMargin)

    readonly property var navigationItems: [
        { label: "Feed", icon: "\u2302", view: 0 },
        { label: "Downloads", icon: "\u2193", view: 1 },
        { label: "Subscriptions", icon: "\u2665", view: 2 },
        { label: "Playlists", icon: "\u25a4", view: 3 },
        { label: "Library", icon: "\u25f7", view: 4 },
        { label: "Settings", icon: "\u2699", view: 5 }
    ]

    function serviceDisplayName(serviceId) {
        const catalog = foopipeApp.serviceCatalog
        for (let i = 0; i < catalog.length; ++i)
            if (catalog[i].id === serviceId)
                return catalog[i].name
        return serviceId
    }
    function serviceShortName(serviceId) {
        if (serviceId === "youtube") return "YouTube"
        if (serviceId === "youtube_music") return "YT Music"
        if (serviceId === "mediaccc") return "media.ccc"
        return serviceDisplayName(serviceId)
    }

    property string themeMode: foopipeApp.getSetting("theme", "light").toString()
    property bool isTrueBlack: themeMode === "true_black"
    property bool isDarkTheme: themeMode === "dark" || isTrueBlack
    property color pageBackground: isTrueBlack ? "#000000" : (isDarkTheme ? "#111827" : "#f3f6f4")
    property color surfaceBackground: isTrueBlack ? "#000000" : (isDarkTheme ? "#1f2937" : "#ffffff")
    property color panelBackground: isTrueBlack ? "#000000" : (isDarkTheme ? "#18212f" : "#f8faf9")
    property color primaryText: isDarkTheme ? "#f8fafc" : "#172126"
    property color secondaryText: isDarkTheme ? "#cbd5e1" : "#65766f"
    property color outlineColor: isDarkTheme ? "#334155" : "#dde6e1"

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
        // The old results go away right away instead of staying under the
        // "Loading" text (#46).
        searchResults = []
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
        // An album: its next track first, then autoplay as usual.
        if (foopipeApp.playTrack(foopipeApp.currentTrack + 1))
            return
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

    // Where the playing video was started: "feed" or "subscriptions".
    // Up next and autoplay continue in that list.
    property string playContext: "feed"
    readonly property var contextResults: playContext === "subscriptions" ? filteredSubscriptionFeed : searchResults

    // What autoplay would play next, or null.
    function upNext() {
        if (queueActive)
            return playQueueIndex + 1 < playQueue.length ? playQueue[playQueueIndex + 1] : null
        const list = contextResults
        for (let i = 0; i < list.length; ++i) {
            if (list[i].id === loadedMediaId)
                return i + 1 < list.length ? list[i + 1] : null
        }
        return null
    }

    function playNextAutomatically() {
        const stayHere = activeView !== 6
        if (queueActive) {
            playQueueAt(playQueueIndex + 1, stayHere)
            return
        }
        const next = upNext()
        if (next) {
            selectedResult = next
            playSelected(false, stayHere)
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

    // ---- Keyboard (#22): desktop, convergence, tablets with a keyboard.
    // Text fields keep their keys (they consume printable keys and arrows).
    function togglePlayPause() {
        if (mediaPlayer.source.toString().length === 0)
            return
        if (mediaPlayer.playbackState === MediaPlayer.PlayingState)
            foopipeApp.pausePlayback()
        else
            foopipeApp.resumePlayback()
    }
    Shortcut { sequences: ["Space", "K"]; enabled: playerBusy || activeView === 6; onActivated: togglePlayPause() }
    Shortcut { sequences: ["Left", "J"]; enabled: canSeek; onActivated: seekTo(lastPosition - 10000) }
    Shortcut { sequences: ["Right", "L"]; enabled: canSeek; onActivated: seekTo(lastPosition + 10000) }
    Shortcut { sequence: "F"; enabled: activeView === 6; onActivated: setPlayerFullScreen(!playerFullScreen) }
    Shortcut {
        sequence: "Escape"
        onActivated: {
            if (playerFullScreen)
                setPlayerFullScreen(false)
            else if (activeView === 6)
                activeView = 0
            else if (selectedResult !== null)
                selectedResult = null
        }
    }
    Shortcut {
        sequences: ["/", "Ctrl+F"]
        onActivated: {
            if (activeView === 6 || activeView > 0)
                activeView = 0
            searchInput.forceActiveFocus()
            searchInput.selectAll()
        }
    }
    Repeater {
        model: 6
        delegate: Item {
            Shortcut { sequence: "Ctrl+" + (index + 1); onActivated: activeView = index }
        }
    }

    // Start fetching the selected video's streams if it stays selected for
    // a moment, so Play starts faster (#54).
    Timer {
        id: prefetchTimer
        interval: 1500
        onTriggered: {
            const result = selectedResult
            if (result && !result.local && !selectedIsLoaded)
                foopipeApp.prefetchMedia(mediaService(result), result.id, result.url || "")
        }
    }
    onSelectedResultChanged: prefetchTimer.restart()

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

    // stayHere: autoplay while another page is open keeps that page (the
    // mini player shows what plays) instead of pulling the player up.
    function playSelected(keepQueue, stayHere) {
        if (!selectedResult)
            return
        if (mediaSessionLost) {
            showToast("Media service restarted \u2013 close and reopen FooPipe to play again")
            return
        }
        videoFailed = false
        mediaServiceStuck = false
        audioFallbackTried = false

        if (!keepQueue)
            clearQueue()
        // Autoplay keeps the list it was started from.
        if (activeView === 0 || activeView === 2)
            playContext = activeView === 2 ? "subscriptions" : "feed"
        selectedWatchMediaId = selectedResult.id
        watchServiceId = mediaService(selectedResult)
        resumeAtMs = selectedResult.local ? 0 : savedPositionMs(watchServiceId, selectedResult.id)
        awaitingPlayback = true
        loadedMediaId = selectedResult.id
        loadedTitle = selectedResult.title || ""
        loadedResult = selectedResult
        if (!stayHere)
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

    function playQueueAt(index, stayHere) {
        if (index < 0 || index >= playQueue.length)
            return
        playQueueIndex = index
        selectedResult = playQueue[index]
        playSelected(true, stayHere)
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

    // Resume where you left off (#10): the saved position of a half-watched
    // video, in ms, or 0. Not for the first 15 s or the last 30 s.
    property real resumeAtMs: 0
    function savedPositionMs(serviceId, mediaId) {
        const history = foopipeApp.watchHistory
        for (let i = 0; i < history.length; ++i) {
            const entry = history[i]
            if (entry.mediaId !== mediaId || entry.serviceId !== serviceId)
                continue
            const position = entry.positionSeconds || 0
            const duration = entry.durationSeconds || 0
            if (position > 15 && (duration === 0 || position < duration - 30))
                return position * 1000
            return 0
        }
        return 0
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
        // The previous video's formats must not be offered while the new
        // ones load (#50).
        downloadFormats = []
        selectedFormatIndex = 0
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
        // A mirror serves the CDN's path, sometimes below a prefix
        // (e.g. /projects/media.ccc.de/events/... or /contributors/...).
        const scheme = streamUrl.indexOf("://")
        const pathStart = scheme > 0 ? streamUrl.indexOf("/", scheme + 3) : -1
        const path = pathStart > 0 ? streamUrl.substring(pathStart) : ""
        return path.length > 1 && source.endsWith(path)
    }

    // True while the source is a sound-only stream or file: VideoOutput then
    // keeps the previous video's last frame (flipped, #41), so the player
    // covers it with the thumbnail.
    function isAudioOnlySource(source) {
        if (!source)
            return false
        if (/\.(m4a|mp3|opus|ogg|oga|aac|flac|wav|weba)$/i.test(source.split("?")[0]))
            return true
        if (source.indexOf("file:") === 0)
            return false
        const videoStreams = foopipeApp.extractedVideo.videoStreams || []
        for (let i = 0; i < videoStreams.length; ++i)
            if (isPlayingStream(source, videoStreams[i].url))
                return false
        const audioStreams = foopipeApp.extractedVideo.audioStreams || []
        for (let j = 0; j < audioStreams.length; ++j)
            if (isPlayingStream(source, audioStreams[j].url))
                return true
        return false
    }
    readonly property bool playingAudioOnly: isAudioOnlySource(foopipeApp.playbackSource.toString())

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
    // The result loaded in the player (title, picture, author for the
    // player page and the mini player, independent of the selection).
    property var loadedResult: null
    readonly property string loadedThumbnail: loadedResult && loadedResult.thumbnailUrl ? loadedResult.thumbnailUrl : ""
    readonly property string loadedAuthor: loadedResult ? (loadedResult.author || "") : ""

    // Up next in the player: the next playlist items, or the next results.
    readonly property var upNextItems: {
        const items = []
        if (queueActive) {
            for (let i = playQueueIndex + 1; i < playQueue.length && items.length < 8; ++i)
                items.push({ item: playQueue[i], queueIndex: i })
            return items
        }
        const list = contextResults
        let start = -1
        for (let j = 0; j < list.length; ++j) {
            if (list[j].id === loadedMediaId) {
                start = j
                break
            }
        }
        if (start < 0)
            return items
        for (let k = start + 1; k < list.length && items.length < 8; ++k)
            items.push({ item: list[k], queueIndex: -1 })
        return items
    }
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
        loadedResult = selectedResult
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

    // ---- Subscriptions (docs/SUBSCRIPTIONS.md) ----
    // "" = all channels, else "serviceId/channelId".
    property string subscriptionFilter: ""
    // Bumped when subscriptions change, so isSubscribedTo() re-evaluates.
    property int subscriptionsRevision: 0
    property int previousView: 0
    // The last list page (0 feed, 2 subscriptions) the user was on; the
    // selection belongs to it, even across a visit to the player or Library.
    property int lastListView: 0
    readonly property var selectedChannel: {
        if (subscriptionFilter.length === 0)
            return null
        const channels = foopipeApp.subscriptions
        for (let i = 0; i < channels.length; ++i)
            if (channels[i].serviceId + "/" + channels[i].channelId === subscriptionFilter)
                return channels[i]
        return null
    }
    readonly property var filteredSubscriptionFeed: subscriptionFilter.length === 0
        ? foopipeApp.subscriptionFeed
        : foopipeApp.subscriptionFeed.filter(function(item) {
              return item.serviceId + "/" + item.channelId === subscriptionFilter
          })

    function newCountFor(key) {
        let count = 0
        const items = foopipeApp.subscriptionFeed
        for (let i = 0; i < items.length; ++i)
            if (items[i].isNew && (key.length === 0 || items[i].serviceId + "/" + items[i].channelId === key))
                ++count
        return count
    }
    function canSubscribe(result) {
        return result !== null && result !== undefined && !result.local
            && (result.channelId || "").length > 0
            && foopipeApp.supportsSubscriptions(mediaService(result))
    }
    function isSubscribedTo(result) {
        subscriptionsRevision // re-evaluate when subscriptions change
        return canSubscribe(result) && foopipeApp.isSubscribed(mediaService(result), result.channelId)
    }
    function channelLabel(result) {
        return result ? (result.channelName || result.author || result.channelId || "") : ""
    }
    function toggleSubscription(result) {
        if (!canSubscribe(result))
            return
        const name = channelLabel(result)
        if (isSubscribedTo(result)) {
            if (foopipeApp.unsubscribe(mediaService(result), result.channelId))
                showToast("Unsubscribed from " + name)
        } else if (foopipeApp.subscribe(mediaService(result), result.channelId, name,
                                        result.channelUrl || "", "")) {
            showToast("\u2665 Subscribed to " + name + ". New videos appear under Subscriptions.")
        }
    }
    // "5 min ago", "yesterday", "3 days ago" for Unix seconds.
    function timeAgo(seconds) {
        if (!(seconds > 0))
            return ""
        const delta = Math.max(0, Date.now() / 1000 - seconds)
        if (delta < 90) return "just now"
        if (delta < 3600) return Math.round(delta / 60) + " min ago"
        if (delta < 86400) return Math.round(delta / 3600) + " h ago"
        const days = Math.floor(delta / 86400)
        if (days === 1) return "yesterday"
        if (days < 30) return days + " days ago"
        if (days < 365) return Math.floor(days / 30) + " months ago"
        return Math.floor(days / 365) + " years ago"
    }
    Connections {
        target: foopipeApp
        function onSubscriptionsChanged() { subscriptionsRevision += 1 }
    }

    onActiveViewChanged: {
        // Leaving Subscriptions: what was shown no longer counts as new.
        if (previousView === 2 && activeView !== 2)
            foopipeApp.markSubscriptionsSeen()
        if (activeView === 2)
            foopipeApp.refreshSubscriptions(false)
        // The selection belongs to the list it was made in, also when the
        // user went through another page (player, Library) in between.
        if (activeView === 0 || activeView === 2) {
            if (activeView !== lastListView)
                selectedResult = null
            lastListView = activeView
        }
        previousView = activeView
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

    // Developer previews (app/main.cpp, scripts/ui-screenshots.sh).
    readonly property var previewOptions: typeof devOptions !== "undefined" ? devOptions : ({})
    Connections {
        target: foopipeApp
        enabled: previewOptions.select === true
        function onFeedResultsChanged() {
            if (selectedResult === null && foopipeApp.feedResults.length > 0)
                selectedResult = foopipeApp.feedResults[0]
        }
    }

    // A YouTube/media.ccc/PeerTube… link from another app (#57).
    function openLink(link) {
        const media = foopipeApp.mediaForUrl(link)
        if (!media.id) {
            showToast("FooPipe can't play this link")
            return
        }
        selectedResult = media
        playSelected()
    }

    Component.onCompleted: {
        if (previewOptions.width > 0) {
            root.width = previewOptions.width
            root.height = previewOptions.height
        }
        if (previewOptions.view > 0)
            activeView = previewOptions.view
        themeMode = foopipeApp.getSetting("theme", "light").toString()
        selectedService = foopipeApp.getSetting("activeService", "youtube").toString()
        // Hidden until it has a live feed (#12).
        if (selectedService === "youtube_music")
            selectedService = "youtube"
        searchInput.text = defaultFeedQuery(selectedService)
        runSearch()
        if (typeof launchUrl !== "undefined" && launchUrl.length > 0)
            Qt.callLater(openLink, launchUrl)
    }

    // ---------------------------------------------------------------
    // Reusable pieces (docs/UI_DESIGN.md §3)
    // ---------------------------------------------------------------

    // Round icon button with a fixed size, for row actions and player
    // controls. "filled" marks the main action.
    component IconButton: AbstractButton {
        id: iconButton
        property string glyph: ""
        property bool filled: false
        property int size: 44
        implicitWidth: size
        implicitHeight: size
        Layout.preferredWidth: size
        Layout.preferredHeight: size
        contentItem: Text {
            text: iconButton.glyph
            color: iconButton.filled ? "#ffffff" : primaryText
            font.pixelSize: Math.round(iconButton.size * 0.38)
            font.bold: true
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            radius: width / 2
            opacity: iconButton.enabled ? 1.0 : 0.35
            color: iconButton.filled
                ? (iconButton.down ? Qt.darker(serviceAccent, 1.2) : serviceAccent)
                : (iconButton.down ? serviceAccentSoft : surfaceBackground)
            border.width: iconButton.filled ? 0 : 1
            border.color: outlineColor
        }
    }

    // Page heading with an optional action on the right.
    component PageTitle: RowLayout {
        property alias text: pageTitleText.text
        Layout.fillWidth: true
        spacing: space2
        Text {
            id: pageTitleText
            Layout.fillWidth: true
            color: primaryText
            font.pixelSize: 20
            font.bold: true
            elide: Text.ElideRight
        }
    }

    // One row for downloads, playlists and history: picture or symbol, two
    // lines of text, and icon buttons on the right (children of the row).
    component ListRow: Rectangle {
        id: listRow
        property string title: ""
        property string subtitle: ""
        property string thumbnail: ""
        property string symbol: ""
        property bool highlighted: false
        // What the row shows (a playlist item, history entry, search text).
        // Delegates set this instead of declaring their own properties: in
        // Qt 5.15 an inline-component instance with its own properties puts
        // its children into the wrong parent.
        property var entry: ({})
        default property alias trailing: trailingButtons.data
        signal tapped()
        implicitHeight: 72
        radius: radiusCard
        color: highlighted ? serviceAccentSoft : surfaceBackground
        border.width: highlighted ? 2 : 1
        border.color: highlighted ? serviceAccent : outlineColor

        MouseArea {
            anchors.fill: parent
            onClicked: listRow.tapped()
        }
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: space3
            anchors.rightMargin: space2
            spacing: space3
            Rectangle {
                visible: listRow.thumbnail.length > 0 || listRow.symbol.length > 0
                Layout.preferredWidth: listRow.thumbnail.length > 0 ? 80 : 44
                Layout.preferredHeight: listRow.thumbnail.length > 0 ? 45 : 44
                radius: listRow.thumbnail.length > 0 ? 8 : 22
                color: serviceAccentSoft
                clip: true
                Image {
                    anchors.fill: parent
                    source: listRow.thumbnail
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    visible: status === Image.Ready
                }
                Text {
                    anchors.centerIn: parent
                    visible: listRow.thumbnail.length === 0
                    text: listRow.symbol
                    color: serviceAccent
                    font.pixelSize: 18
                    font.bold: true
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Text {
                    Layout.fillWidth: true
                    text: listRow.title
                    color: listRow.highlighted && isDarkTheme ? "#111827" : primaryText
                    font.pixelSize: 14
                    font.bold: true
                    elide: Text.ElideRight
                    maximumLineCount: 2
                    wrapMode: Text.Wrap
                }
                Text {
                    Layout.fillWidth: true
                    visible: text.length > 0
                    text: listRow.subtitle
                    color: listRow.highlighted && isDarkTheme ? "#334155" : secondaryText
                    font.pixelSize: 12
                    elide: Text.ElideRight
                }
            }
            RowLayout {
                id: trailingButtons
                spacing: space1
            }
        }
    }

    // A labelled group of settings.
    component SettingsGroup: Rectangle {
        id: settingsGroup
        property alias title: settingsGroupTitle.text
        default property alias content: settingsGroupColumn.data
        Layout.fillWidth: true
        Layout.alignment: Qt.AlignTop
        implicitHeight: settingsGroupColumn.implicitHeight + 2 * space4
        radius: radiusCard
        color: surfaceBackground
        border.color: outlineColor
        ColumnLayout {
            id: settingsGroupColumn
            x: space4
            y: space4
            width: settingsGroup.width - 2 * space4
            spacing: space2
            Text {
                id: settingsGroupTitle
                color: primaryText
                font.bold: true
                font.pixelSize: 16
            }
        }
    }

    component SettingSwitch: Switch {
        id: settingSwitch
        Layout.fillWidth: true
        contentItem: Text {
            text: settingSwitch.text
            color: primaryText
            leftPadding: settingSwitch.indicator.width + 8
            verticalAlignment: Text.AlignVCenter
            wrapMode: Text.WordWrap
        }
    }

    component SettingCombo: ComboBox {
        Layout.fillWidth: true
        palette.text: primaryText
        palette.button: surfaceBackground
        palette.buttonText: primaryText
        palette.base: surfaceBackground
        palette.highlight: serviceAccent
        background: Rectangle { radius: 8; color: surfaceBackground; border.color: outlineColor }
    }

    // The selected result: picture, title, state and its actions. Used as
    // a bottom sheet (phones, tablet portrait) and as the side panel
    // (tablet landscape, "large").
    component SelectionDetails: ColumnLayout {
        id: selectionDetails
        property bool large: false
        spacing: space3

        Rectangle {
            visible: selectionDetails.large
            Layout.fillWidth: true
            Layout.preferredHeight: width * 9 / 16
            radius: radiusCard
            color: "#111827"
            clip: true
            Image {
                anchors.fill: parent
                source: selectedResult && selectedResult.thumbnailUrl ? selectedResult.thumbnailUrl : ""
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: space3
            Rectangle {
                visible: !selectionDetails.large
                Layout.preferredWidth: 96
                Layout.preferredHeight: 54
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
                    Layout.fillWidth: true
                    text: selectedResult ? selectedResult.title : ""
                    color: primaryText
                    font.bold: true
                    font.pixelSize: selectionDetails.large ? 18 : 15
                    wrapMode: Text.Wrap
                    maximumLineCount: selectionDetails.large ? 3 : 2
                    elide: Text.ElideRight
                }
                Text {
                    Layout.fillWidth: true
                    text: selectedResult ? (selectedResult.author || selectedResult.type || "") : ""
                    color: secondaryText
                    font.pixelSize: 13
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
            IconButton {
                visible: !selectionDetails.large
                Layout.alignment: Qt.AlignTop
                size: 36
                glyph: "✕"
                onClicked: selectedResult = null
            }
        }

        // Follow the channel / conference.
        AccentButton {
            Layout.fillWidth: true
            visible: canSubscribe(selectedResult)
            implicitHeight: 36
            primary: false
            font.pixelSize: 13
            glyph: isSubscribedTo(selectedResult) ? "\u2713" : "\u2665"
            text: (isSubscribedTo(selectedResult) ? "Subscribed: " : "Subscribe to ")
                + channelLabel(selectedResult)
            onClicked: toggleSubscription(selectedResult)
        }

        // Download state of this video.
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 32
            radius: 8
            visible: selectedDownload !== null
            color: selectedDownload && selectedDownload.state === "failed" ? "#fee2e2" : serviceAccentSoft
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: space2
                anchors.rightMargin: space2
                Text {
                    Layout.fillWidth: true
                    text: selectedDownload ? downloadBadgeText(selectedDownload) : ""
                    color: selectedDownload && selectedDownload.state === "failed" ? "#b91c1c" : (isDarkTheme ? "#111827" : primaryText)
                    font.pixelSize: 12
                    font.bold: true
                    elide: Text.ElideRight
                }
                Text {
                    text: "Downloads ›"
                    color: serviceAccent
                    font.pixelSize: 12
                    font.bold: true
                }
            }
            MouseArea { anchors.fill: parent; onClicked: activeView = 1 }
        }

        // Phones: Play across the full width, Download and Playlist below,
        // so no label is cut off (#45). The large panel stacks all three.
        GridLayout {
            Layout.fillWidth: true
            columns: selectionDetails.large ? 1 : (layoutMode === "tabletPortrait" ? 3 : 2)
            columnSpacing: space2
            rowSpacing: space2
            AccentButton {
                Layout.fillWidth: true
                Layout.columnSpan: !selectionDetails.large && layoutMode !== "tabletPortrait" ? 2 : 1
                Layout.preferredWidth: 3
                implicitHeight: 48
                glyph: "▶"
                font.pixelSize: 15
                text: selectedIsLoaded ? "Open player"
                    : (playerBusy ? "Play this instead" : "Play")
                onClicked: selectedIsLoaded ? activeView = 6 : playSelected()
            }
            AccentButton {
                Layout.fillWidth: true
                Layout.preferredWidth: 2
                implicitHeight: 44
                primary: false
                font.pixelSize: 14
                glyph: selectedDownload && selectedDownload.state === "finished" ? "✓" : "↓"
                text: selectedDownload && selectedDownload.state === "finished" ? "Saved" : "Download"
                onClicked: downloadSelected()
            }
            AccentButton {
                Layout.fillWidth: true
                Layout.preferredWidth: 2
                implicitHeight: 44
                primary: false
                visible: selectedResult !== null && !selectedResult.local
                font.pixelSize: 14
                glyph: "+"
                text: "Playlist"
                onClicked: addSelectedToPlaylist()
            }
        }
    }

    // One feed result. "card": picture on top (grids on tablets);
    // otherwise a row with the picture on the left.
    component ResultCard: ItemDelegate {
        id: resultCard
        property var result: ({})
        property bool card: false
        readonly property bool isSelected: selectedResult !== null && result !== null
            && selectedResult.id === result.id
        padding: 0
        onClicked: selectedResult = result

        contentItem: GridLayout {
            columns: resultCard.card ? 1 : 2
            columnSpacing: space3
            rowSpacing: space2

            Rectangle {
                id: resultPicture
                Layout.fillWidth: resultCard.card
                Layout.preferredWidth: resultCard.card ? -1 : 128
                Layout.preferredHeight: resultCard.card ? width * 9 / 16 : 72
                Layout.alignment: Qt.AlignTop
                radius: 8
                color: serviceAccentSoft
                clip: true

                Image {
                    id: resultThumbnail
                    anchors.fill: parent
                    source: resultCard.result.thumbnailUrl || ""
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    cache: true
                    visible: status === Image.Ready
                }
                Text {
                    anchors.centerIn: parent
                    visible: !resultCard.result.thumbnailUrl || resultThumbnail.status !== Image.Ready
                    text: resultCard.result.title ? resultCard.result.title.charAt(0).toUpperCase() : "?"
                    color: serviceAccent
                    font.pixelSize: 24
                    font.bold: true
                }
                // Marks the media currently in the player.
                Rectangle {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.margins: 4
                    width: nowPlayingBadge.implicitWidth + 10
                    height: nowPlayingBadge.implicitHeight + 4
                    radius: 4
                    visible: playerBusy && resultCard.result.id === loadedMediaId
                    color: serviceAccent
                    Text {
                        id: nowPlayingBadge
                        anchors.centerIn: parent
                        text: mediaPlayer.playbackState === MediaPlayer.PausedState ? "❚❚ PAUSED" : "▶ PLAYING"
                        color: "#ffffff"
                        font.pixelSize: 9
                        font.bold: true
                    }
                }
                // Subscriptions: not seen yet.
                Rectangle {
                    anchors.left: parent.left
                    anchors.bottom: parent.bottom
                    anchors.margins: 4
                    width: newBadge.implicitWidth + 10
                    height: newBadge.implicitHeight + 4
                    radius: 4
                    visible: resultCard.result.isNew === true
                    color: serviceAccent
                    Text {
                        id: newBadge
                        anchors.centerIn: parent
                        text: "NEW"
                        color: "#ffffff"
                        font.pixelSize: 9
                        font.bold: true
                    }
                }
                // Duration badge, like on video sites.
                Rectangle {
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.margins: 4
                    visible: (resultCard.result.durationSeconds || 0) > 0
                    width: durationBadge.implicitWidth + 8
                    height: durationBadge.implicitHeight + 2
                    radius: 4
                    color: "#cc000000"
                    Text {
                        id: durationBadge
                        anchors.centerIn: parent
                        text: formatPlaybackTime((resultCard.result.durationSeconds || 0) * 1000)
                        color: "#ffffff"
                        font.pixelSize: 11
                        font.bold: true
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                Layout.leftMargin: resultCard.card ? space1 : 0
                Layout.rightMargin: space1
                spacing: 2
                Text {
                    Layout.fillWidth: true
                    text: resultCard.result.title || ""
                    color: primaryText
                    font.pixelSize: 14
                    font.bold: true
                    elide: Text.ElideRight
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                }
                Text {
                    Layout.fillWidth: true
                    text: (resultCard.result.author || resultCard.result.type || "")
                        + ((resultCard.result.publishedAt || 0) > 0 ? "  \u00b7  " + timeAgo(resultCard.result.publishedAt) : "")
                    color: secondaryText
                    font.pixelSize: 12
                    elide: Text.ElideRight
                }
            }
            // Cards: spare height goes below the text, not between rows.
            Item {
                visible: resultCard.card
                Layout.fillHeight: true
            }
        }

        background: Rectangle {
            radius: radiusCard
            color: resultCard.isSelected ? serviceAccentSoft
                : (resultCard.down || resultCard.hovered ? panelBackground : "transparent")
            border.width: resultCard.isSelected ? 2 : 0
            border.color: serviceAccent
        }
    }

    // The selection as a side panel (tablet landscape, monitors).
    component SelectionSidePanel: Rectangle {
        visible: useSidePanel && selectedResult !== null
        Layout.fillHeight: true
        Layout.preferredWidth: isDesktopLayout ? 440 : Math.min(380, root.width * 0.32)
        color: surfaceBackground
        Rectangle { width: 1; height: parent.height; color: outlineColor }
        Flickable {
            id: sidePanelFlick
            anchors.fill: parent
            anchors.margins: space4
            contentWidth: width
            contentHeight: sidePanelColumn.implicitHeight
            clip: true
            ColumnLayout {
                id: sidePanelColumn
                width: sidePanelFlick.width
                spacing: space2
                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        Layout.fillWidth: true
                        text: "SELECTED"
                        color: serviceAccent
                        font.pixelSize: 11
                        font.bold: true
                        font.letterSpacing: 1
                    }
                    IconButton {
                        size: 32
                        glyph: "✕"
                        onClicked: selectedResult = null
                    }
                }
                SelectionDetails {
                    id: sidePanelDetails
                    Layout.fillWidth: true
                    large: true
                }
            }
        }
    }

    // The selection as a bottom sheet (phones, tablet portrait). Phone
    // landscape: the right half, so the list stays visible.
    component SelectionSheet: Rectangle {
        // Hidden when the selection is what plays: the mini
        // player below shows it already.
        visible: selectedResult !== null && !useSidePanel
            && !(selectedIsLoaded && miniPlayer.visible)
        anchors.bottom: parent.bottom
        anchors.bottomMargin: space2
        width: layoutMode === "phoneLandscape" ? Math.min(420, parent.width * 0.55)
             : Math.min(parent.width - 2 * space2, 720)
        x: layoutMode === "phoneLandscape" ? parent.width - width - space2 : (parent.width - width) / 2
        height: sheetDetails.implicitHeight + 2 * space3
        radius: radiusSheet
        color: surfaceBackground
        border.width: 1
        border.color: outlineColor

        // Taps on the sheet's empty parts must not reach the
        // list below it.
        MouseArea {
            anchors.fill: parent
        }

        // Soft shadow line above the sheet.
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            anchors.topMargin: 6
            width: 36
            height: 4
            radius: 2
            color: outlineColor
        }

        SelectionDetails {
            id: sheetDetails
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: space3
            anchors.topMargin: space4
        }
    }

    // ---------------------------------------------------------------
    // Window content
    // ---------------------------------------------------------------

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

        contentItem: RowLayout {
            spacing: 0

        // Navigation rail (landscape layouts).
        Rectangle {
            id: navigationRail
            visible: useRail && !playerFullScreen
            Layout.fillHeight: true
            Layout.preferredWidth: isDesktopLayout ? 220 : (layoutMode === "phoneLandscape" ? 80 : 84)
            // Phones on their side have ~320 px: entries share the height.
            readonly property int itemHeight: layoutMode === "phoneLandscape"
                ? Math.min(52, Math.floor((height - 2 * space2) / (navigationItems.length + (playerBusy ? 1 : 0))))
                : 64
            color: surfaceBackground

            Rectangle {
                anchors.right: parent.right
                width: 1
                height: parent.height
                color: outlineColor
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.topMargin: space2
                anchors.bottomMargin: space2
                spacing: layoutMode === "phoneLandscape" ? 0 : space1

                // Monitors: app name above the entries.
                Text {
                    visible: isDesktopLayout
                    Layout.leftMargin: space5
                    Layout.topMargin: space2
                    Layout.bottomMargin: space3
                    text: foopipeApp.appName
                    color: primaryText
                    font.pixelSize: 22
                    font.bold: true
                }
                Repeater {
                    model: isDesktopLayout ? navigationItems : []
                    delegate: ItemDelegate {
                        id: wideNavItem
                        Layout.fillWidth: true
                        Layout.leftMargin: space3
                        Layout.rightMargin: space3
                        Layout.preferredHeight: 48
                        onClicked: activeView = modelData.view
                        contentItem: RowLayout {
                            spacing: space3
                            Text {
                                Layout.preferredWidth: 24
                                Layout.leftMargin: space3
                                horizontalAlignment: Text.AlignHCenter
                                text: modelData.icon
                                font.pixelSize: 18
                                color: activeView === modelData.view ? serviceAccent : secondaryText
                            }
                            Text {
                                Layout.fillWidth: true
                                text: modelData.label
                                font.pixelSize: 15
                                font.bold: activeView === modelData.view
                                color: activeView === modelData.view ? serviceAccent : primaryText
                            }
                            Rectangle {
                                visible: modelData.view === 2 && foopipeApp.newSubscriptionCount > 0
                                Layout.preferredWidth: Math.max(22, wideCountLabel.implicitWidth + 10)
                                Layout.preferredHeight: 22
                                Layout.rightMargin: space2
                                radius: 11
                                color: "#dc2626"
                                Text {
                                    id: wideCountLabel
                                    anchors.centerIn: parent
                                    text: foopipeApp.newSubscriptionCount > 99 ? "99+" : foopipeApp.newSubscriptionCount
                                    color: "#ffffff"
                                    font.pixelSize: 11
                                    font.bold: true
                                }
                            }
                        }
                        background: Rectangle {
                            radius: 24
                            color: activeView === modelData.view ? serviceAccentSoft
                                : (wideNavItem.hovered ? panelBackground : "transparent")
                        }
                    }
                }
                Repeater {
                    model: isDesktopLayout ? [] : navigationItems
                    delegate: ItemDelegate {
                        Layout.fillWidth: true
                        Layout.preferredHeight: navigationRail.itemHeight
                        onClicked: activeView = modelData.view
                        contentItem: Column {
                            spacing: 2
                            Rectangle {
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: 48
                                height: 28
                                radius: 14
                                color: activeView === modelData.view ? serviceAccentSoft : "transparent"
                                Text {
                                    anchors.centerIn: parent
                                    text: modelData.icon
                                    font.pixelSize: 17
                                    color: activeView === modelData.view ? serviceAccent : secondaryText
                                }
                                // New videos in subscriptions.
                                Rectangle {
                                    visible: modelData.view === 2 && foopipeApp.newSubscriptionCount > 0
                                    anchors.right: parent.right
                                    anchors.top: parent.top
                                    anchors.rightMargin: -2
                                    anchors.topMargin: -4
                                    width: Math.max(18, newCountLabel.implicitWidth + 8)
                                    height: 18
                                    radius: 9
                                    color: "#dc2626"
                                    Text {
                                        id: newCountLabel
                                        anchors.centerIn: parent
                                        text: foopipeApp.newSubscriptionCount > 99 ? "99+" : foopipeApp.newSubscriptionCount
                                        color: "#ffffff"
                                        font.pixelSize: 10
                                        font.bold: true
                                    }
                                }
                            }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: modelData.label
                                font.pixelSize: 10
                                font.bold: activeView === modelData.view
                                color: activeView === modelData.view ? serviceAccent : secondaryText
                            }
                        }
                        background: null
                    }
                }
                Item { Layout.fillHeight: true }
                // Now playing: back to the player.
                ItemDelegate {
                    Layout.fillWidth: true
                    Layout.preferredHeight: navigationRail.itemHeight
                    visible: playerBusy
                    onClicked: activeView = 6
                    contentItem: Column {
                        spacing: 2
                        Rectangle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: 48
                            height: 28
                            radius: 14
                            color: activeView === 6 ? serviceAccent : serviceAccentSoft
                            Text {
                                anchors.centerIn: parent
                                text: mediaPlayer.playbackState === MediaPlayer.PlayingState ? "▶" : "❚❚"
                                font.pixelSize: 14
                                color: activeView === 6 ? "#ffffff" : serviceAccent
                            }
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "Player"
                            font.pixelSize: 10
                            color: serviceAccent
                        }
                    }
                    background: null
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

        Rectangle {
            id: appBar
            visible: activeView !== 6
            Layout.fillWidth: true
            Layout.preferredHeight: layoutMode === "phoneLandscape" ? 56 : 64
            color: surfaceBackground

            // Thin accent line: which service is active.
            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: 3
                color: serviceAccent
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: pageMargin
                anchors.rightMargin: pageMargin
                anchors.topMargin: space2
                anchors.bottomMargin: space2 + 3
                spacing: space2

                // Service chip: initials, opens the service menu.
                AbstractButton {
                    id: serviceButton
                    Layout.preferredHeight: 40
                    Layout.preferredWidth: serviceChipLabel.implicitWidth + 28
                    onClicked: serviceMenu.open()
                    contentItem: Text {
                        id: serviceChipLabel
                        text: serviceShortName(selectedService) + "  ▾"
                        color: "#ffffff"
                        font.pixelSize: 13
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        radius: 20
                        color: serviceButton.down ? Qt.darker(serviceAccent, 1.2) : serviceAccent
                    }
                }

                TextField {
                    id: searchInput
                    Layout.fillWidth: true
                    Layout.maximumWidth: isDesktopLayout ? 760 : -1
                    Layout.preferredHeight: 40
                    placeholderText: "Search " + serviceDisplayName(selectedService)
                    placeholderTextColor: secondaryText
                    color: primaryText
                    selectByMouse: true
                    leftPadding: 16
                    rightPadding: 48
                    font.pixelSize: 15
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

                    AbstractButton {
                        anchors.right: searchInput.right
                        anchors.rightMargin: 4
                        anchors.verticalCenter: searchInput.verticalCenter
                        width: 32
                        height: 32
                        onClicked: {
                            suggestionPopup.close()
                            runSearch()
                        }
                        contentItem: Text {
                            text: "⌕"
                            color: "#ffffff"
                            font.pixelSize: 17
                            font.bold: true
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                        background: Rectangle { radius: 16; color: serviceAccent }
                    }

                    background: Rectangle {
                        radius: 20
                        color: panelBackground
                        border.color: searchInput.activeFocus ? serviceAccent : outlineColor
                        border.width: searchInput.activeFocus ? 2 : 1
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
                                    text: "⌕  " + parent.text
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
                            radius: radiusCard
                            color: surfaceBackground
                            border.color: outlineColor
                        }
                    }
                }

                // Monitors: keep the search field at a readable width.
                Item {
                    visible: isDesktopLayout
                    Layout.fillWidth: true
                }

                IconButton {
                    id: settingsButton
                    visible: !useRail
                    size: 40
                    glyph: "⚙"
                    onClicked: activeView = 5
                }
            }

            Menu {
                id: serviceMenu
                x: pageMargin
                y: appBar.height - 4
                width: Math.min(280, appBar.width - 16)
                background: Rectangle {
                    radius: radiusCard
                    color: surfaceBackground
                    border.color: outlineColor
                }

                Repeater {
                    // YouTube Music has no live feed yet (#12).
                    model: foopipeApp.serviceCatalog.filter(function(service) {
                        return service.id !== "youtube_music"
                    })
                    delegate: MenuItem {
                        text: modelData.name
                        enabled: modelData.supportsSearch
                        onTriggered: setService(modelData.id)
                        contentItem: Text {
                            text: (modelData.id === selectedService ? "✓  " : "     ") + modelData.name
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

                // ---------------- Feed ----------------
                Item {
                    ProgressBar {
                        anchors.top: parent.top
                        anchors.left: parent.left
                        anchors.right: parent.right
                        visible: foopipeApp.workInProgress
                        indeterminate: true
                        z: 10
                    }

                    RowLayout {
                        anchors.fill: parent
                        spacing: 0

                        GridView {
                            id: feedGrid
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            leftMargin: pageMargin - space1
                            rightMargin: pageMargin - space1
                            topMargin: space2
                            // Room for the bottom sheet.
                            bottomMargin: selectionSheet.visible ? selectionSheet.height + space4 : space3
                            clip: true
                            model: searchResults
                            readonly property bool cards: layoutMode === "tabletPortrait" || layoutMode === "tabletLandscape" || isDesktopLayout
                            // Cards at least ~300 px wide; rows: two columns on a phone on its side.
                            readonly property int columns: cards
                                ? Math.min(6, Math.max(2, Math.floor((width - leftMargin - rightMargin) / (isDesktopLayout ? 340 : 300))))
                                : (layoutMode === "phoneLandscape" ? 2 : 1)
                            cellWidth: Math.floor((width - leftMargin - rightMargin) / columns)
                            cellHeight: cards ? Math.round((cellWidth - 2 * space2) * 9 / 16) + 76 + 2 * space2 : 88

                            delegate: Item {
                                width: feedGrid.cellWidth
                                height: feedGrid.cellHeight
                                ResultCard {
                                    anchors.fill: parent
                                    anchors.margins: space1
                                    result: modelData
                                    card: feedGrid.cards
                                    topPadding: feedGrid.cards ? space1 : space2
                                    bottomPadding: space1
                                    leftPadding: space1
                                    rightPadding: space1
                                }
                            }

                            footer: Item {
                                width: GridView.view ? GridView.view.width - feedGrid.leftMargin - feedGrid.rightMargin : 0
                                height: searchResults.length > 0 ? 72 : 0
                                visible: searchResults.length > 0
                                AccentButton {
                                    anchors.centerIn: parent
                                    width: Math.min(parent.width - 16, 360)
                                    implicitHeight: 44
                                    primary: false
                                    glyph: loadingMore ? "" : "↓"
                                    text: loadingMore ? waitingMessage
                                        : (feedHasMore ? "More results" : "No more results")
                                    enabled: feedHasMore && !loadingMore
                                    onClicked: loadMoreResults()
                                }
                            }

                            Label {
                                anchors.centerIn: parent
                                visible: searchResults.length === 0
                                text: foopipeApp.workInProgress ? "Loading " + serviceDisplayName(selectedService) + "…\n\n" + waitingMessage : (selectedService === "youtube_music" ? "YouTube Music is not live-supported yet" : foopipeApp.status)
                                color: secondaryText
                                wrapMode: Text.Wrap
                                width: parent.width - 48
                                horizontalAlignment: Text.AlignHCenter
                            }
                        }

                        // Tablet landscape and monitors: the selection in a side panel.
                        SelectionSidePanel {}
                    }

                    // Phones and tablet portrait: bottom sheet.
                    SelectionSheet {
                        id: selectionSheet
                    }
                }

                // ---------------- Downloads ----------------
                Item {
                    ColumnLayout {
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.topMargin: space4
                        width: contentWidth
                        spacing: space2

                        PageTitle { text: "Downloads" }

                        Text {
                            Layout.fillWidth: true
                            visible: runningDownloads.length > 0
                            text: downloadsSummary()
                            color: secondaryText
                            font.pixelSize: 13
                            elide: Text.ElideRight
                        }

                        // Downloads in progress, paused or failed. Finished ones
                        // show up under "Saved files".
                        ListView {
                            Layout.fillWidth: true
                            Layout.preferredHeight: Math.min(contentHeight, root.height * 0.35)
                            visible: runningDownloads.length > 0
                            clip: true
                            spacing: space2
                            // A count as model keeps the delegates (and their buttons)
                            // alive while progress updates; an array model recreated
                            // them on every update and taps on Cancel got lost.
                            model: runningDownloads.length
                            delegate: Rectangle {
                                readonly property var task: runningDownloads[index] || ({})
                                width: ListView.view.width
                                height: 84
                                radius: radiusCard
                                color: surfaceBackground
                                border.color: outlineColor
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: space3
                                    anchors.rightMargin: space2
                                    spacing: space2
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: space1
                                        Text { Layout.fillWidth: true; text: task.title || ""; color: primaryText; font.bold: true; font.pixelSize: 14; elide: Text.ElideRight }
                                        ProgressBar {
                                            Layout.fillWidth: true
                                            value: (task.progress || 0) / 100
                                            indeterminate: task.state === "downloading" && (task.totalBytes || 0) <= 0
                                        }
                                        Text {
                                            Layout.fillWidth: true
                                            text: downloadStateText(task)
                                            color: task.state === "failed" ? "#dc2626" : secondaryText
                                            font.pixelSize: 12
                                            elide: Text.ElideRight
                                        }
                                    }
                                    IconButton {
                                        glyph: task.state === "downloading" ? "❚❚" : (task.state === "failed" ? "↻" : "▶")
                                        onClicked: task.state === "downloading"
                                            ? foopipeApp.pauseDownload(task.id)
                                            : foopipeApp.resumeDownload(task.id)
                                    }
                                    IconButton {
                                        glyph: "✕"
                                        onClicked: {
                                            const title = task.title
                                            if (foopipeApp.cancelDownload(task.id))
                                                showToast("✕ Download cancelled: " + title)
                                        }
                                    }
                                }
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            Layout.topMargin: space2
                            text: "Saved files"
                            color: primaryText
                            font.bold: true
                            font.pixelSize: 16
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
                            spacing: space2
                            model: savedFiles
                            delegate: ListRow {
                                width: ListView.view.width
                                title: modelData.name.replace(/\.[^.]+$/, "")
                                subtitle: formatBytes(modelData.sizeBytes) + " · "
                                    + Qt.formatDate(modelData.modified, Qt.DefaultLocaleShortDate)
                                symbol: "▶"
                                highlighted: playerBusy && loadedMediaId === modelData.path
                                onTapped: playSavedFile(modelData)
                                IconButton {
                                    filled: true
                                    glyph: "▶"
                                    onClicked: playSavedFile(modelData)
                                }
                                IconButton {
                                    glyph: "✕"
                                    onClicked: {
                                        deleteDialog.file = modelData
                                        deleteDialog.open()
                                    }
                                }
                            }
                        }
                    }
                }

                // ---------------- Subscriptions ----------------
                Item {
                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 0

                        // Header: title, last update, refresh.
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.leftMargin: pageMargin
                            Layout.rightMargin: pageMargin
                            Layout.topMargin: space3
                            spacing: space2
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 0
                                Text {
                                    Layout.fillWidth: true
                                    text: "Subscriptions"
                                    color: primaryText
                                    font.pixelSize: 20
                                    font.bold: true
                                }
                                Text {
                                    Layout.fillWidth: true
                                    visible: foopipeApp.subscriptions.length > 0
                                    text: foopipeApp.subscriptionsRefreshing ? "Updating…"
                                        : (foopipeApp.subscriptionsCheckedAt > 0
                                           ? "Updated " + timeAgo(foopipeApp.subscriptionsCheckedAt)
                                           : "Not updated yet")
                                    color: secondaryText
                                    font.pixelSize: 12
                                }
                            }
                            BusyIndicator {
                                visible: foopipeApp.subscriptionsRefreshing
                                running: visible
                                Layout.preferredWidth: 32
                                Layout.preferredHeight: 32
                            }
                            IconButton {
                                visible: foopipeApp.subscriptions.length > 0
                                size: 40
                                glyph: "↻"
                                enabled: !foopipeApp.subscriptionsRefreshing
                                onClicked: foopipeApp.refreshSubscriptions(true)
                            }
                        }

                        // Channel strip: All, then each channel with its new count.
                        ListView {
                            id: channelStrip
                            Layout.fillWidth: true
                            Layout.preferredHeight: 52
                            visible: foopipeApp.subscriptions.length > 0
                            orientation: ListView.Horizontal
                            leftMargin: pageMargin
                            rightMargin: pageMargin
                            spacing: space2
                            clip: true
                            model: [{ key: "", name: "All" }].concat(foopipeApp.subscriptions.map(function(channel) {
                                return { key: channel.serviceId + "/" + channel.channelId, name: channel.name,
                                         channel: channel }
                            }))
                            delegate: AbstractButton {
                                id: channelChip
                                readonly property bool active: subscriptionFilter === modelData.key
                                readonly property int newCount: newCountFor(modelData.key)
                                readonly property bool failed: modelData.channel !== undefined
                                    && (modelData.channel.lastError || "").length > 0
                                anchors.verticalCenter: parent ? parent.verticalCenter : undefined
                                height: 36
                                width: chipLabel.implicitWidth + 28
                                onClicked: subscriptionFilter = modelData.key
                                contentItem: Text {
                                    id: chipLabel
                                    text: (channelChip.failed ? "⚠ " : "") + modelData.name
                                        + (channelChip.newCount > 0 ? "  ·  " + channelChip.newCount : "")
                                    color: channelChip.active ? "#ffffff" : primaryText
                                    font.pixelSize: 13
                                    font.bold: channelChip.active || channelChip.newCount > 0
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                                background: Rectangle {
                                    radius: 18
                                    color: channelChip.active ? serviceAccent : surfaceBackground
                                    border.width: channelChip.active ? 0 : 1
                                    border.color: outlineColor
                                }
                            }
                        }

                        // The chosen channel: its service, problems, Unsubscribe.
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.leftMargin: pageMargin
                            Layout.rightMargin: pageMargin
                            visible: selectedChannel !== null
                            spacing: space2
                            Text {
                                Layout.fillWidth: true
                                text: selectedChannel === null ? ""
                                    : serviceDisplayName(selectedChannel.serviceId)
                                      + ((selectedChannel.lastError || "").length > 0
                                         ? "  ·  ⚠ last update failed: " + selectedChannel.lastError : "")
                                color: secondaryText
                                font.pixelSize: 12
                                elide: Text.ElideRight
                            }
                            AccentButton {
                                implicitHeight: 34
                                primary: false
                                font.pixelSize: 13
                                text: "Unsubscribe"
                                onClicked: {
                                    const channel = selectedChannel
                                    subscriptionFilter = ""
                                    if (foopipeApp.unsubscribe(channel.serviceId, channel.channelId))
                                        showToast("Unsubscribed from " + channel.name)
                                }
                            }
                        }

                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true

                            RowLayout {
                                anchors.fill: parent
                                spacing: 0

                                GridView {
                                    id: subscriptionGrid
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    leftMargin: pageMargin - space1
                                    rightMargin: pageMargin - space1
                                    topMargin: space2
                                    bottomMargin: subscriptionSheet.visible ? subscriptionSheet.height + space4 : space3
                                    clip: true
                                    model: filteredSubscriptionFeed
                                    readonly property bool cards: layoutMode === "tabletPortrait" || layoutMode === "tabletLandscape" || isDesktopLayout
                                    readonly property int columns: cards
                                        ? Math.min(6, Math.max(2, Math.floor((width - leftMargin - rightMargin) / (isDesktopLayout ? 340 : 300))))
                                        : (layoutMode === "phoneLandscape" ? 2 : 1)
                                    cellWidth: Math.floor((width - leftMargin - rightMargin) / columns)
                                    cellHeight: cards ? Math.round((cellWidth - 2 * space2) * 9 / 16) + 76 + 2 * space2 : 88

                                    delegate: Item {
                                        width: subscriptionGrid.cellWidth
                                        height: subscriptionGrid.cellHeight
                                        ResultCard {
                                            anchors.fill: parent
                                            anchors.margins: space1
                                            result: modelData
                                            card: subscriptionGrid.cards
                                            topPadding: subscriptionGrid.cards ? space1 : space2
                                            bottomPadding: space1
                                            leftPadding: space1
                                            rightPadding: space1
                                        }
                                    }

                                    Label {
                                        anchors.centerIn: parent
                                        width: parent.width - 48
                                        visible: filteredSubscriptionFeed.length === 0
                                        horizontalAlignment: Text.AlignHCenter
                                        wrapMode: Text.Wrap
                                        color: secondaryText
                                        text: foopipeApp.subscriptions.length === 0
                                            ? "No subscriptions yet.\n\nSelect a video in the feed and tap ♥ Subscribe to follow its channel (YouTube, PeerTube) or conference (media.ccc.de)."
                                            : (foopipeApp.subscriptionsRefreshing ? "Loading the latest videos…"
                                               : "No videos yet. Tap ↻ to update.")
                                    }
                                }

                                SelectionSidePanel {}
                            }

                            SelectionSheet {
                                id: subscriptionSheet
                            }
                        }
                    }
                }

                // ---------------- Playlists ----------------
                Item {
                    ColumnLayout {
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.topMargin: space4
                        width: contentWidth
                        spacing: space2

                        PageTitle {
                            visible: openPlaylistId < 0
                            text: "Playlists"
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            visible: openPlaylistId < 0
                            spacing: space2
                            TextField {
                                id: playlistNameInput
                                Layout.fillWidth: true
                                Layout.preferredHeight: 44
                                placeholderText: "New playlist name"
                                placeholderTextColor: secondaryText
                                color: primaryText
                                leftPadding: 14
                                background: Rectangle {
                                    radius: 22
                                    color: surfaceBackground
                                    border.color: playlistNameInput.activeFocus ? serviceAccent : outlineColor
                                }
                                onAccepted: createButton.clicked()
                            }
                            AccentButton {
                                id: createButton
                                implicitHeight: 44
                                glyph: "+"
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
                            spacing: space2
                            model: foopipeApp.playlists
                            delegate: ListRow {
                                width: ListView.view.width
                                title: modelData.name
                                subtitle: (modelData.itemCount === 1 ? "1 item" : modelData.itemCount + " items")
                                    + (modelData.id === playQueuePlaylistId && queueActive ? "  ·  ▶ playing" : "")
                                symbol: "▤"
                                highlighted: modelData.id === playQueuePlaylistId && queueActive
                                onTapped: openPlaylist(modelData.id, modelData.name)
                                Text {
                                    text: "›"
                                    color: serviceAccent
                                    font.pixelSize: 26
                                    font.bold: true
                                    Layout.rightMargin: space2
                                }
                            }
                        }

                        Label {
                            Layout.fillWidth: true
                            visible: openPlaylistId < 0 && foopipeApp.playlists.length === 0
                            text: "No playlists yet. Create one above, or tap \"+ Playlist\" on a video."
                            color: secondaryText
                            wrapMode: Text.Wrap
                        }

                        // One playlist: play it, reorder and remove items.
                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            visible: openPlaylistId >= 0
                            spacing: space2

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: space2
                                IconButton {
                                    glyph: "‹"
                                    onClicked: openPlaylistId = -1
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: openPlaylistName
                                    color: primaryText
                                    font.bold: true
                                    font.pixelSize: 20
                                    elide: Text.ElideRight
                                }
                                AccentButton {
                                    implicitHeight: 40
                                    primary: false
                                    font.pixelSize: 14
                                    text: "Delete"
                                    onClicked: deletePlaylistDialog.open()
                                }
                            }

                            AccentButton {
                                Layout.fillWidth: true
                                Layout.maximumWidth: 420
                                glyph: "▶"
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
                                spacing: space2
                                // A count keeps the delegates (and their buttons) alive
                                // across refreshes.
                                model: openPlaylistItems.length
                                delegate: ListRow {
                                    entry: openPlaylistItems[index] || ({})
                                    width: ListView.view.width
                                    title: (highlighted ? "▶ " : (index + 1) + ". ") + (entry.title || "")
                                    subtitle: (entry.author || entry.serviceId || "")
                                        + (entry.durationSeconds > 0 ? "  ·  " + formatPlaybackTime(entry.durationSeconds * 1000) : "")
                                    thumbnail: entry.thumbnailUrl || ""
                                    highlighted: queueActive && playQueuePlaylistId === openPlaylistId
                                        && entry.id === loadedMediaId
                                    // Tapping the row plays from this item on.
                                    onTapped: playPlaylist(openPlaylistId, openPlaylistName, openPlaylistItems, index)
                                    IconButton {
                                        size: 40
                                        glyph: "▲"
                                        enabled: index > 0
                                        onClicked: foopipeApp.movePlaylistItem(openPlaylistId, entry.itemId, -1)
                                    }
                                    IconButton {
                                        size: 40
                                        glyph: "▼"
                                        enabled: index < openPlaylistItems.length - 1
                                        onClicked: foopipeApp.movePlaylistItem(openPlaylistId, entry.itemId, 1)
                                    }
                                    IconButton {
                                        size: 40
                                        glyph: "✕"
                                        onClicked: {
                                            const title = entry.title
                                            if (foopipeApp.removePlaylistItem(openPlaylistId, entry.itemId))
                                                showToast("Removed from " + openPlaylistName + ": " + title)
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // ---------------- Library ----------------
                Item {
                    ColumnLayout {
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.topMargin: space4
                        width: contentWidth
                        spacing: space2

                        PageTitle { text: "Library" }

                        // Tablet landscape: both histories side by side.
                        GridLayout {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            columns: layoutMode === "tabletLandscape" || isDesktopLayout ? 2 : 1
                            columnSpacing: space5
                            rowSpacing: space2

                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                Layout.preferredHeight: 3
                                Layout.preferredWidth: 1
                                spacing: space2
                                RowLayout {
                                    Layout.fillWidth: true
                                    Text {
                                        Layout.fillWidth: true
                                        text: "Watch history (" + foopipeApp.watchHistory.length + ")"
                                        color: primaryText
                                        font.bold: true
                                        font.pixelSize: 16
                                    }
                                    AccentButton {
                                        implicitHeight: 36
                                        primary: false
                                        font.pixelSize: 13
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
                                    visible: foopipeApp.watchHistory.length > 0
                                    clip: true
                                    spacing: space2
                                    model: foopipeApp.watchHistory.length
                                    delegate: ListRow {
                                        entry: foopipeApp.watchHistory[index] || ({})
                                        width: ListView.view.width
                                        title: (highlighted ? "▶ " : "") + (entry.title || entry.mediaId || "")
                                        subtitle: historyDetails(entry)
                                        thumbnail: entry.thumbnailUrl || ""
                                        symbol: "◷"
                                        highlighted: playerBusy && entry.mediaId === loadedMediaId
                                        onTapped: playFromHistory(entry)
                                        IconButton {
                                            size: 40
                                            glyph: "✕"
                                            onClicked: foopipeApp.removeWatchHistoryItem(entry.serviceId, entry.mediaId)
                                        }
                                    }
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                Layout.preferredHeight: 2
                                Layout.preferredWidth: 1
                                spacing: space2
                                RowLayout {
                                    Layout.fillWidth: true
                                    Text {
                                        Layout.fillWidth: true
                                        text: "Search history (" + foopipeApp.recentSearches.length + ")"
                                        color: primaryText
                                        font.bold: true
                                        font.pixelSize: 16
                                    }
                                    AccentButton {
                                        implicitHeight: 36
                                        primary: false
                                        font.pixelSize: 13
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
                                    clip: true
                                    spacing: space1
                                    model: foopipeApp.recentSearches.length
                                    delegate: ListRow {
                                        entry: foopipeApp.recentSearches[index] || ""
                                        width: ListView.view.width
                                        implicitHeight: 52
                                        title: entry
                                        symbol: "⌕"
                                        onTapped: {
                                            searchInput.text = entry
                                            activeView = 0
                                            runSearch()
                                        }
                                        IconButton {
                                            size: 36
                                            glyph: "✕"
                                            onClicked: foopipeApp.removeRecentSearch(entry)
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // ---------------- Settings ----------------
                Item {
                    Flickable {
                        anchors.fill: parent
                        contentWidth: width
                        contentHeight: settingsContent.implicitHeight + 2 * space4
                        clip: true

                        ColumnLayout {
                            id: settingsContent
                            x: (parent.width - width) / 2
                            y: space4
                            width: contentWidth
                            spacing: space3

                            PageTitle { text: "Settings" }

                            Text {
                                text: foopipeApp.appName + " version " + foopipeApp.version
                                color: secondaryText
                            }

                            GridLayout {
                                Layout.fillWidth: true
                                columns: layoutMode === "tabletLandscape" || isDesktopLayout ? 2 : 1
                                columnSpacing: space3
                                rowSpacing: space3

                                SettingsGroup {
                                    title: "Player"
                                    SettingSwitch {
                                        text: "Autoplay next item"
                                        Binding on checked { value: autoplayEnabled }
                                        onToggled: setAutoplay(checked)
                                    }
                                    Text { text: "Video quality"; color: secondaryText }
                                    SettingCombo {
                                        id: videoQualityBox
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
                                    SettingSwitch {
                                        text: "Audio only (no video)"
                                        checked: foopipeApp.getSetting("audioOnly", "false").toString() === "true"
                                        onToggled: setPreference("audioOnly", checked ? "true" : "false")
                                    }
                                }

                                SettingsGroup {
                                    title: "Appearance"
                                    // Desktop monitors only; Ubuntu Touch scales by itself.
                                    Text {
                                        visible: Qt.platform.pluginName !== "ubuntumirclient"
                                        text: "Interface size"
                                        color: secondaryText
                                    }
                                    SettingCombo {
                                        visible: Qt.platform.pluginName !== "ubuntumirclient"
                                        readonly property var values: ["100", "125", "150", "175", "200"]
                                        model: ["Automatic (system scaling)", "125 %", "150 %", "175 %", "200 %"]
                                        Component.onCompleted: currentIndex = Math.max(0, values.indexOf(foopipeApp.getSetting("uiScale", "100").toString()))
                                        onActivated: {
                                            setPreference("uiScale", values[currentIndex])
                                            showToast("Interface size applies after restarting " + foopipeApp.appName)
                                        }
                                    }
                                    Repeater {
                                        model: ["Light", "Dark", "True Black"]
                                        delegate: RadioButton {
                                            id: themeRadio
                                            Layout.fillWidth: true
                                            text: modelData
                                            checked: (modelData === "Light" && themeMode === "light") || (modelData === "Dark" && themeMode === "dark") || (modelData === "True Black" && themeMode === "true_black")
                                            onClicked: setTheme(modelData === "Light" ? "light" : (modelData === "Dark" ? "dark" : "true_black"))
                                            contentItem: Text { text: themeRadio.text; color: primaryText; leftPadding: themeRadio.indicator.width + 8; verticalAlignment: Text.AlignVCenter }
                                        }
                                    }
                                }

                                // Only settings that change something (#8): the format
                                // is chosen in the download dialog.
                                SettingsGroup {
                                    title: "Privacy"
                                    SettingSwitch {
                                        text: "Save watch history"
                                        checked: foopipeApp.getSetting("saveWatchHistory", "true").toString() === "true"
                                        onToggled: setPreference("saveWatchHistory", checked ? "true" : "false")
                                    }
                                    SettingSwitch {
                                        text: "Save search history"
                                        checked: foopipeApp.getSetting("saveSearchHistory", "true").toString() === "true"
                                        onToggled: setPreference("saveSearchHistory", checked ? "true" : "false")
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        // ---------------- Player ----------------
        Item {
            id: playerScreen
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: activeView === 6

            // Portrait: video on top, the panel below. Landscape: video on
            // the left, the panel on the right. The video item is always the
            // first child of this grid and never re-parented: media-hub needs
            // its VideoOutput for the whole session.
            GridLayout {
                anchors.fill: parent
                anchors.margins: playerFullScreen ? 0 : (layoutMode === "phonePortrait" ? 0 : space3)
                columns: playerSideBySide ? 2 : 1
                columnSpacing: space4
                rowSpacing: 0

                Rectangle {
                    id: videoBox
                    Layout.fillWidth: true
                    Layout.fillHeight: playerFullScreen || playerSideBySide
                    Layout.preferredWidth: playerSideBySide ? (layoutMode === "phoneLandscape" ? 50 : (isDesktopLayout ? 70 : 64)) : -1
                    Layout.preferredHeight: playerFullScreen || playerSideBySide ? -1
                        : Math.min(width * 9 / 16, root.height * 0.45)
                    color: "#000000"
                    radius: playerFullScreen || layoutMode === "phonePortrait" ? 0 : radiusCard
                    clip: true

                    // In full screen a tap shows the controls for a few seconds.
                    MouseArea {
                        anchors.fill: parent
                        z: 4
                        enabled: playerFullScreen
                        onClicked: fullScreenControls.show()
                    }

                    // Back (portrait) and full-screen toggle on the video.
                    Rectangle {
                        z: 6
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.margins: space2
                        width: 40
                        height: 40
                        radius: 20
                        color: "#a6000000"
                        visible: !playerFullScreen && !playerSideBySide
                        Text {
                            anchors.centerIn: parent
                            text: "‹"
                            color: "#ffffff"
                            font.pixelSize: 24
                            font.bold: true
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: activeView = 0
                        }
                    }
                    Rectangle {
                        z: 6
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: space2
                        width: fullScreenLabel.implicitWidth + 24
                        height: 36
                        radius: 18
                        color: "#a6000000"
                        visible: !playerFullScreen || fullScreenControls.shown
                        Text {
                            id: fullScreenLabel
                            anchors.centerIn: parent
                            text: playerFullScreen ? "✕  Exit full screen" : "⛶  Full screen"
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
                            anchors.margins: space3
                            spacing: space2
                            Text {
                                text: formatPlaybackTime(lastPosition) + " / " + formatPlaybackTime(mediaPlayer.duration)
                                color: "#ffffff"
                                font.pixelSize: 13
                                font.bold: true
                            }
                            Item { Layout.fillWidth: true }
                            IconButton {
                                glyph: "−10"
                                size: 48
                                enabled: canSeek
                                onClicked: {
                                    seekTo(lastPosition - 10000)
                                    fullScreenControls.show()
                                }
                            }
                            IconButton {
                                filled: true
                                size: 56
                                glyph: mediaPlayer.playbackState === MediaPlayer.PlayingState ? "❚❚" : "▶"
                                onClicked: {
                                    if (mediaPlayer.playbackState === MediaPlayer.PlayingState)
                                        foopipeApp.pausePlayback()
                                    else
                                        foopipeApp.resumePlayback()
                                    fullScreenControls.show()
                                }
                            }
                            IconButton {
                                glyph: "+10"
                                size: 48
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
                        source: loadedThumbnail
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

                    // Sound only: cover the old video's last frame, which
                    // VideoOutput keeps showing (#41). VideoOutput itself stays.
                    Rectangle {
                        anchors.fill: parent
                        radius: parent.radius
                        z: 2
                        color: "#000000"
                        visible: playingAudioOnly
                        Image {
                            anchors.fill: parent
                            source: loadedThumbnail
                            fillMode: Image.PreserveAspectFit
                            asynchronous: true
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: space3
                            text: "♪ Audio only"
                            color: "#ffffff"
                            style: Text.Outline
                            styleColor: "#000000"
                            font.pixelSize: 14
                            font.bold: true
                        }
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
                            source: loadedThumbnail
                            fillMode: Image.PreserveAspectFit
                            asynchronous: true
                            opacity: 0.35
                        }
                        ColumnLayout {
                            anchors.centerIn: parent
                            width: parent.width - 48
                            spacing: space2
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
                                wrapMode: Text.Wrap
                                visible: foopipeApp.workInProgress && videoBox.height > 200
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
                        anchors.margins: space3
                        visible: mediaPlayer.status === MediaPlayer.Loading
                            || mediaPlayer.status === MediaPlayer.Buffering
                            || mediaPlayer.status === MediaPlayer.Stalled
                        indeterminate: true
                    }
                }

                // Title, seek bar, controls, actions and up next.
                Flickable {
                    id: playerPanel
                    visible: !playerFullScreen
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: playerSideBySide ? (layoutMode === "phoneLandscape" ? 50 : (isDesktopLayout ? 30 : 36)) : -1
                    Layout.maximumWidth: isDesktopLayout ? 520 : -1
                    contentHeight: playerColumn.implicitHeight + 2 * space3
                    clip: true

                    ColumnLayout {
                        id: playerColumn
                        x: layoutMode === "phonePortrait" ? space3 : 0
                        y: space3
                        width: playerPanel.width - 2 * x
                        spacing: space2

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: space2
                            IconButton {
                                visible: playerSideBySide
                                size: 40
                                glyph: "‹"
                                onClicked: activeView = 0
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Text {
                                    Layout.fillWidth: true
                                    text: loadedTitle.length > 0 ? loadedTitle : "Nothing playing"
                                    color: primaryText
                                    font.pixelSize: 17
                                    font.bold: true
                                    wrapMode: Text.Wrap
                                    maximumLineCount: 2
                                    elide: Text.ElideRight
                                }
                                Text {
                                    Layout.fillWidth: true
                                    visible: text.length > 0
                                    text: loadedAuthor
                                    color: secondaryText
                                    font.pixelSize: 13
                                    elide: Text.ElideRight
                                }
                            }
                        }

                        // Album: which track plays, previous / next track.
                        RowLayout {
                            readonly property var tracks: foopipeApp.playingTracks
                            readonly property int track: foopipeApp.currentTrack
                            Layout.fillWidth: true
                            visible: tracks.length > 1
                            spacing: space2
                            IconButton {
                                size: 40
                                glyph: "\u00ab"
                                enabled: parent.track > 0
                                opacity: enabled ? 1 : 0.4
                                onClicked: foopipeApp.playTrack(parent.track - 1)
                            }
                            Text {
                                Layout.fillWidth: true
                                text: parent.tracks.length > 1
                                    ? "Track " + (parent.track + 1) + " of " + parent.tracks.length
                                      + "  ·  " + (parent.tracks[parent.track].title || "")
                                    : ""
                                color: primaryText
                                font.pixelSize: 14
                                elide: Text.ElideRight
                            }
                            IconButton {
                                size: 40
                                glyph: "\u00bb"
                                enabled: parent.track + 1 < parent.tracks.length
                                opacity: enabled ? 1 : 0.4
                                onClicked: foopipeApp.playTrack(parent.track + 1)
                            }
                        }

                        AccentButton {
                            Layout.fillWidth: true
                            visible: canSubscribe(loadedResult)
                            implicitHeight: 36
                            primary: !isSubscribedTo(loadedResult)
                            font.pixelSize: 13
                            glyph: isSubscribedTo(loadedResult) ? "\u2713" : "\u2665"
                            text: (isSubscribedTo(loadedResult) ? "Subscribed: " : "Subscribe to ")
                                + channelLabel(loadedResult)
                            onClicked: toggleSubscription(loadedResult)
                        }

                        // Playlist playback: name and position.
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 32
                            visible: queueActive
                            radius: 8
                            color: serviceAccentSoft
                            Text {
                                anchors.fill: parent
                                anchors.leftMargin: space3
                                anchors.rightMargin: space3
                                verticalAlignment: Text.AlignVCenter
                                text: "▤  " + playQueueName + "  ·  " + (playQueueIndex + 1) + " / " + playQueue.length
                                color: isDarkTheme ? "#111827" : primaryText
                                font.bold: true
                                font.pixelSize: 13
                                elide: Text.ElideRight
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: space2
                            Text { text: formatPlaybackTime(lastPosition); color: secondaryText; font.pixelSize: 12 }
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
                            Text { text: formatPlaybackTime(mediaPlayer.duration); color: secondaryText; font.pixelSize: 12 }
                        }

                        // Transport controls, centred.
                        RowLayout {
                            Layout.alignment: Qt.AlignHCenter
                            spacing: layoutMode === "phoneLandscape" ? space1 : (layoutMode === "phonePortrait" ? space2 : space3)
                            IconButton {
                                size: controlSize
                                visible: queueActive
                                glyph: "\u00ab"
                                enabled: playQueueIndex > 0
                                onClicked: playQueueAt(playQueueIndex - 1)
                            }
                            IconButton {
                                size: controlSize
                                glyph: "−10"
                                enabled: canSeek
                                onClicked: seekTo(lastPosition - 10000)
                            }
                            IconButton {
                                filled: true
                                size: controlSize + 16
                                glyph: mediaPlayer.playbackState === MediaPlayer.PlayingState ? "❚❚" : "▶"
                                enabled: mediaPlayer.source.toString().length > 0
                                onClicked: mediaPlayer.playbackState === MediaPlayer.PlayingState
                                    ? foopipeApp.pausePlayback()
                                    : foopipeApp.resumePlayback()
                            }
                            IconButton {
                                size: controlSize
                                glyph: "+10"
                                enabled: canSeek
                                onClicked: seekTo(lastPosition + 10000)
                            }
                            IconButton {
                                size: controlSize
                                glyph: "\u00bb"
                                enabled: upNext() !== null
                                onClicked: playNextAutomatically()
                            }
                            IconButton {
                                size: controlSize
                                glyph: "■"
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

                        Text {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: playbackDetails()
                            color: secondaryText
                            font.pixelSize: 11
                            elide: Text.ElideRight
                        }

                        // Shown when the video didn't start (#48): play the sound only,
                        // once or from now on. When the media service is stuck, say
                        // so and that a restart helps.
                        Rectangle {
                            Layout.fillWidth: true
                            visible: videoFailed || mediaServiceStuck || mediaSessionLost
                            implicitHeight: videoFailedColumn.implicitHeight + 2 * space3
                            radius: radiusCard
                            color: surfaceBackground
                            border.color: serviceAccent

                            ColumnLayout {
                                id: videoFailedColumn
                                anchors.fill: parent
                                anchors.margins: space3
                                spacing: space2

                                Text {
                                    Layout.fillWidth: true
                                    text: mediaSessionLost
                                        ? "The phone's media service was restarted, so FooPipe can't play anything right now. Close FooPipe (swipe it away) and open it again."
                                        : !mediaServiceStuck
                                        ? "The video did not start. Play the sound instead?"
                                        : audioFallbackTried
                                        ? "Not even the sound started. The sound service has probably stopped, so other apps can't play either. Restart the device, then try again."
                                        : "Nothing started, although videos have played on this device before. The sound service has probably stopped, so other apps can't play either. Restart the device, then try again."
                                    color: primaryText
                                    wrapMode: Text.WordWrap
                                }
                                GridLayout {
                                    Layout.fillWidth: true
                                    visible: videoFailed && !mediaSessionLost
                                    columns: playerColumn.width < 420 ? 1 : 2
                                    columnSpacing: space2
                                    rowSpacing: space2
                                    AccentButton {
                                        Layout.fillWidth: true
                                        implicitHeight: 44
                                        glyph: "♫"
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
                                        implicitHeight: 44
                                        primary: false
                                        text: "Always audio only"
                                        onClicked: {
                                            setPreference("audioOnly", "true")
                                            videoFailed = false
                                            mediaServiceStuck = false
                                            audioFallbackTried = true
                                            awaitingPlayback = true
                                            foopipeApp.playAudioOnly()
                                            showToast("Audio only is on. Switch it off in Settings › Player.")
                                        }
                                    }
                                }
                            }
                        }

                        // Actions for the media in the player.
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: space2
                            AccentButton {
                                Layout.fillWidth: true
                                implicitHeight: 40
                                primary: false
                                font.pixelSize: 14
                                glyph: "+"
                                text: "Playlist"
                                enabled: loadedResult !== null && !loadedResult.local
                                onClicked: {
                                    selectedResult = loadedResult
                                    addSelectedToPlaylist()
                                }
                            }
                            AccentButton {
                                Layout.fillWidth: true
                                implicitHeight: 40
                                primary: false
                                font.pixelSize: 14
                                glyph: "↓"
                                text: "Download"
                                enabled: loadedResult !== null && !loadedResult.local
                                onClicked: {
                                    selectedResult = loadedResult
                                    downloadSelected()
                                }
                            }
                        }


                        RowLayout {
                            Layout.fillWidth: true
                            spacing: space2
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
                                text: autoplayEnabled ? "Autoplay on" : "Autoplay off"
                                color: autoplayEnabled ? primaryText : secondaryText
                                font.pixelSize: 13
                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: {
                                        autoplaySwitch.toggle()
                                        autoplaySwitch.toggled()
                                    }
                                }
                            }
                        }

                        // Ubuntu Touch's media plugin ignores per-player volume (its
                        // setVolume drops the value) and reports 1.0 as "1%", so the
                        // slider could never work there. Point to the volume keys instead.
                        Text {
                            Layout.fillWidth: true
                            visible: Qt.platform.pluginName === "ubuntumirclient"
                            text: "Volume: use the device's volume buttons"
                            color: secondaryText
                            font.pixelSize: 12
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            visible: Qt.platform.pluginName !== "ubuntumirclient"
                            Text { text: "Volume"; color: secondaryText }
                            Slider {
                                id: volumeSlider
                                Layout.fillWidth: true
                                Layout.maximumWidth: 240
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
                            Layout.fillWidth: true
                            text: mediaPlayer.error !== MediaPlayer.NoError
                                ? mediaPlayer.errorString
                                : (mediaPlayer.status === MediaPlayer.Buffering || mediaPlayer.status === MediaPlayer.Stalled
                                    ? "Buffering..."
                                    : foopipeApp.status)
                            color: secondaryText
                            font.pixelSize: 12
                            wrapMode: Text.Wrap
                        }

                        // Up next: the next items of the playlist or the feed.
                        Text {
                            Layout.fillWidth: true
                            Layout.topMargin: space2
                            visible: upNextItems.length > 0
                            text: queueActive ? "Next in " + playQueueName : "Up next"
                            color: primaryText
                            font.bold: true
                            font.pixelSize: 16
                        }
                        Repeater {
                            model: upNextItems
                            delegate: ListRow {
                                Layout.fillWidth: true
                                implicitHeight: 64
                                title: modelData.item.title || ""
                                subtitle: (modelData.item.author || "")
                                    + ((modelData.item.durationSeconds || 0) > 0
                                       ? "  ·  " + formatPlaybackTime(modelData.item.durationSeconds * 1000) : "")
                                thumbnail: modelData.item.thumbnailUrl || ""
                                symbol: "▶"
                                onTapped: {
                                    if (modelData.queueIndex >= 0) {
                                        playQueueAt(modelData.queueIndex)
                                    } else {
                                        selectedResult = modelData.item
                                        playSelected()
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        // Mini player: what plays while another page is open.
        Rectangle {
            id: miniPlayer
            Layout.fillWidth: true
            Layout.preferredHeight: 60
            visible: playerBusy && activeView !== 6 && !playerFullScreen && !useRail
            color: surfaceBackground

            Rectangle {
                anchors.top: parent.top
                width: mediaPlayer.duration > 0 ? parent.width * Math.min(1, lastPosition / mediaPlayer.duration) : 0
                height: 2
                color: serviceAccent
            }
            Rectangle {
                anchors.top: parent.top
                anchors.topMargin: 2
                width: parent.width
                height: 1
                color: outlineColor
            }
            MouseArea {
                anchors.fill: parent
                onClicked: activeView = 6
            }
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: space3
                anchors.rightMargin: space2
                anchors.topMargin: 3
                spacing: space3
                Rectangle {
                    Layout.preferredWidth: 72
                    Layout.preferredHeight: 40
                    radius: 6
                    color: "#111827"
                    clip: true
                    Image {
                        anchors.fill: parent
                        source: loadedThumbnail
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Text {
                        Layout.fillWidth: true
                        text: loadedTitle
                        color: primaryText
                        font.pixelSize: 13
                        font.bold: true
                        elide: Text.ElideRight
                    }
                    Text {
                        Layout.fillWidth: true
                        text: foopipeApp.workInProgress || awaitingPlayback ? "Loading…"
                            : (mediaPlayer.duration > 0
                               ? formatPlaybackTime(lastPosition) + " / " + formatPlaybackTime(mediaPlayer.duration)
                               : loadedAuthor)
                        color: secondaryText
                        font.pixelSize: 12
                        elide: Text.ElideRight
                    }
                }
                IconButton {
                    size: 44
                    filled: true
                    glyph: mediaPlayer.playbackState === MediaPlayer.PlayingState ? "❚❚" : "▶"
                    enabled: mediaPlayer.source.toString().length > 0
                    onClicked: mediaPlayer.playbackState === MediaPlayer.PlayingState
                        ? foopipeApp.pausePlayback()
                        : foopipeApp.resumePlayback()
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
            Layout.preferredHeight: 52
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
                anchors.leftMargin: space4
                anchors.rightMargin: space4
                anchors.topMargin: space2
                anchors.bottomMargin: space2
                spacing: space1
                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        Layout.fillWidth: true
                        text: downloadBanner.showProgress
                            ? "↓  Downloading " + downloadBanner.current.title
                            : downloadNotice
                        color: pageBackground
                        font.bold: true
                        font.pixelSize: 13
                        elide: Text.ElideRight
                    }
                    Text {
                        text: downloadBanner.showProgress
                            ? ((downloadBanner.current.totalBytes || 0) > 0
                                ? downloadBanner.current.progress + "%"
                                : formatBytes(downloadBanner.current.downloadedBytes))
                            : "Show ›"
                        color: pageBackground
                        font.bold: true
                        font.pixelSize: 13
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

        // Bottom navigation (portrait layouts).
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 64
            visible: !useRail && activeView !== 6
            color: surfaceBackground

            Rectangle {
                anchors.top: parent.top
                width: parent.width
                height: 1
                color: outlineColor
            }

            RowLayout {
                anchors.fill: parent
                anchors.topMargin: 1
                spacing: 0

                Repeater {
                    model: navigationItems.slice(0, 5)
                    delegate: ItemDelegate {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        onClicked: activeView = modelData.view
                        contentItem: Column {
                            spacing: 2
                            anchors.centerIn: parent
                            Rectangle {
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: 52
                                height: 28
                                radius: 14
                                color: activeView === modelData.view ? serviceAccentSoft : "transparent"
                                Text {
                                    anchors.centerIn: parent
                                    text: modelData.icon
                                    font.pixelSize: 17
                                    color: activeView === modelData.view ? serviceAccent : secondaryText
                                }
                                // New videos in subscriptions.
                                Rectangle {
                                    visible: modelData.view === 2 && foopipeApp.newSubscriptionCount > 0
                                    anchors.right: parent.right
                                    anchors.top: parent.top
                                    anchors.rightMargin: -2
                                    anchors.topMargin: -4
                                    width: Math.max(18, newCountLabel.implicitWidth + 8)
                                    height: 18
                                    radius: 9
                                    color: "#dc2626"
                                    Text {
                                        id: newCountLabel
                                        anchors.centerIn: parent
                                        text: foopipeApp.newSubscriptionCount > 99 ? "99+" : foopipeApp.newSubscriptionCount
                                        color: "#ffffff"
                                        font.pixelSize: 10
                                        font.bold: true
                                    }
                                }
                            }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: modelData.label
                                font.pixelSize: 10
                                font.bold: activeView === modelData.view
                                color: activeView === modelData.view ? serviceAccent : secondaryText
                            }
                        }
                        background: null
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
    // media-hub was restarted while FooPipe ran (#82). Ubuntu Touch's media
    // plugin keeps its old D-Bus session and crashes on the next play(), so
    // the player is left alone until FooPipe is restarted.
    property bool mediaSessionLost: false
    function isMediaSessionLost(error, text) {
        return error === MediaPlayer.ServiceMissing
            || /No such object path|UnknownObject|ServiceUnknown/.test(text || "")
    }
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
                if (mediaSessionLost)
                    return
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
                    ? "Nothing started. Restart the device, then try again."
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
            if (position > 0 && resumeAtMs > 0 && duration > 0) {
                const target = resumeAtMs
                resumeAtMs = 0
                seekTo(target)
                showToast("Continuing at " + formatPlaybackTime(target) + " \u2013 \u221210 to go back")
            }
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
            // media-hub was restarted under us (#82): the plugin's session is
            // gone and another play() crashes the app. Stop using the player.
            if (isMediaSessionLost(error, errorString)) {
                mediaSessionLost = true
                awaitingPlayback = false
                startWatchdog.stop()
                foopipeApp.status = "The media service restarted. Close and reopen FooPipe to play again."
                foopipeApp.stopPlayback()
                return
            }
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
        function onExtractedVideoChanged() {
            refreshDownloadFormats()
            // A link opened from another app has no title yet (#57).
            const video = foopipeApp.extractedVideo
            if (loadedResult && !loadedResult.title && video.title) {
                loadedResult = Object.assign({}, loadedResult, {
                    title: video.title, author: video.author || "",
                    thumbnailUrl: video.thumbnailUrl || "" })
                loadedTitle = video.title
            }
            // A Bandcamp artist plays its newest release: show that title.
            if (loadedResult && loadedResult.type === "artist" && video.title
                    && video.id === loadedResult.id && loadedTitle !== video.title)
                loadedTitle = video.title
            // History entries and opened links carry no channel: take it from
            // the extraction so the player can subscribe. Only YouTube and
            // Bandcamp give the same ID that subscriptions use.
            const service = loadedResult ? mediaService(loadedResult) : ""
            if (loadedResult && !loadedResult.channelId && video.channelId
                    && video.id === loadedResult.id && (service === "youtube" || service === "bandcamp")) {
                loadedResult = Object.assign({}, loadedResult, {
                    channelId: video.channelId,
                    channelName: loadedResult.channelName || video.author || "",
                    channelUrl: service === "youtube" ? "https://www.youtube.com/channel/" + video.channelId : "" })
            }
        }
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
            if (mediaSessionLost) {
                startWatchdog.stop()
                return
            }
            mediaPlayer.source = foopipeApp.playbackSource
            if (foopipeApp.playbackSource.toString().length > 0)
                startWatchdog.restart()
            else
                startWatchdog.stop()
        }
        function onPlaybackStateChanged() {
            if (mediaSessionLost)
                return // #82: no calls into a dead media-hub session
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
        // Centred; while typing a name it moves up, above the keyboard.
        x: (root.width - width) / 2
        y: newPlaylistField.activeFocus ? 12 : (root.height - height) / 2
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
            // At the top, so the on-screen keyboard can't cover it (#44);
            // Enter creates the playlist like the button.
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
                    onAccepted: {
                        if (text.trim().length > 0)
                            playlistPickerDialog.addTo(-1, text.trim())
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
                text: "No playlists yet. Create one above."
                color: secondaryText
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
                // Only with a format to download, and not while formats load.
                enabled: downloadFormats.length > 0 && !foopipeApp.workInProgress
                opacity: enabled ? 1.0 : 0.4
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

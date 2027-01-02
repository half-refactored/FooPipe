cmake_minimum_required(VERSION 3.16)

project(FooPipe VERSION 0.2.3 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt5 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Sql Network Test)
find_package(Threads REQUIRED)

add_library(foopipe_core STATIC
    core/networking/HttpClient.cpp
    core/networking/MirrorResolver.cpp
    core/networking/NetworkErrors.cpp
    core/subscriptions/SubscriptionFeeds.cpp
    core/extraction/ParsingUtils.cpp
    core/extraction/ServiceRegistry.cpp
    core/extraction/YtDlpRunner.cpp
    core/playback/PlaybackEngine.cpp
    core/playback/StreamSelection.cpp
    core/downloads/DownloadManager.cpp
    core/database/DatabaseManager.cpp
    services/soundcloud/SoundCloudService.cpp
    services/peertube/PeerTubeService.cpp
    services/bandcamp/BandcampService.cpp
    services/mediaccc/MediaCCCService.cpp
    services/youtube/YouTubeService.cpp
    services/youtube_music/YouTubeMusicService.cpp
)

target_include_directories(foopipe_core PUBLIC
    ${CMAKE_SOURCE_DIR}
)

target_link_libraries(foopipe_core PUBLIC
    Qt5::Core
    Qt5::Network
    Qt5::Sql
    Threads::Threads
)

add_executable(FooPipe
    app/main.cpp
    app/Application.cpp
    app/Application.h
    services/ServiceInterface.h
    qml.qrc
)

target_include_directories(FooPipe PRIVATE
    ${CMAKE_SOURCE_DIR}
)

target_compile_definitions(FooPipe PRIVATE
    FooPipe_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

target_link_libraries(FooPipe PRIVATE
    foopipe_core
    Qt5::Core
    Qt5::Gui
    Qt5::Qml
    Qt5::Quick
    Qt5::QuickControls2
    Qt5::Sql
    Qt5::Network
    Threads::Threads
)

add_executable(foopipe_tests
    tests/unit/test_soundcloud_service.cpp
)

add_executable(peertube_tests
    tests/unit/test_peertube_service.cpp
)

add_executable(bandcamp_tests
    tests/unit/test_bandcamp_service.cpp
)

add_executable(mediaccc_tests
    tests/unit/test_mediaccc_service.cpp
)

add_executable(mirror_resolver_tests
    tests/unit/test_mirror_resolver.cpp
)

target_include_directories(mirror_resolver_tests PRIVATE
    ${CMAKE_SOURCE_DIR}
)

target_link_libraries(mirror_resolver_tests PRIVATE
    foopipe_core
    Qt5::Core
    Qt5::Network
    Qt5::Test
)

add_executable(network_errors_tests
    tests/unit/test_network_errors.cpp
)

target_include_directories(network_errors_tests PRIVATE
    ${CMAKE_SOURCE_DIR}
)

target_link_libraries(network_errors_tests PRIVATE
    foopipe_core
    Qt5::Core
    Qt5::Network
    Qt5::Test
)

add_executable(subscription_feeds_tests
    tests/unit/test_subscription_feeds.cpp
)

target_include_directories(subscription_feeds_tests PRIVATE
    ${CMAKE_SOURCE_DIR}
)

target_link_libraries(subscription_feeds_tests PRIVATE
    foopipe_core
    Qt5::Core
    Qt5::Network
    Qt5::Sql
    Qt5::Test
)

target_compile_definitions(subscription_feeds_tests PRIVATE
    FooPipe_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

add_executable(stream_selection_tests
    tests/unit/test_stream_selection.cpp
)

target_include_directories(stream_selection_tests PRIVATE
    ${CMAKE_SOURCE_DIR}
)

target_link_libraries(stream_selection_tests PRIVATE
    foopipe_core
    Qt5::Core
    Qt5::Test
)

add_executable(playback_download_tests
    tests/unit/test_playback_download.cpp
)

add_executable(database_tests
    app/Application.cpp
    app/Application.h
    tests/unit/test_database.cpp
)

add_executable(youtube_tests
    tests/unit/test_youtube_service.cpp
)

target_include_directories(foopipe_tests PRIVATE
    ${CMAKE_SOURCE_DIR}
)

target_compile_definitions(foopipe_tests PRIVATE
    FooPipe_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

target_link_libraries(foopipe_tests PRIVATE
    foopipe_core
    Qt5::Core
    Qt5::Network
    Qt5::Test
)

target_include_directories(peertube_tests PRIVATE
    ${CMAKE_SOURCE_DIR}
)

target_compile_definitions(peertube_tests PRIVATE
    FooPipe_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

target_link_libraries(peertube_tests PRIVATE
    foopipe_core
    Qt5::Core
    Qt5::Network
    Qt5::Test
)

target_include_directories(bandcamp_tests PRIVATE
    ${CMAKE_SOURCE_DIR}
)

target_compile_definitions(bandcamp_tests PRIVATE
    FooPipe_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

target_link_libraries(bandcamp_tests PRIVATE
    foopipe_core
    Qt5::Core
    Qt5::Network
    Qt5::Test
)

target_include_directories(mediaccc_tests PRIVATE
    ${CMAKE_SOURCE_DIR}
)

target_compile_definitions(mediaccc_tests PRIVATE
    FooPipe_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

target_link_libraries(mediaccc_tests PRIVATE
    foopipe_core
    Qt5::Core
    Qt5::Network
    Qt5::Test
)

target_include_directories(playback_download_tests PRIVATE
    ${CMAKE_SOURCE_DIR}
)

target_compile_definitions(playback_download_tests PRIVATE
    FooPipe_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

target_link_libraries(playback_download_tests PRIVATE
    foopipe_core
    Qt5::Core
    Qt5::Network
    Qt5::Test
)

target_include_directories(database_tests PRIVATE
    ${CMAKE_SOURCE_DIR}
)

target_include_directories(youtube_tests PRIVATE
    ${CMAKE_SOURCE_DIR}
)

target_compile_definitions(database_tests PRIVATE
    FooPipe_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

target_compile_definitions(youtube_tests PRIVATE
    FooPipe_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

target_link_libraries(database_tests PRIVATE
    foopipe_core
    Qt5::Core
    Qt5::Sql
    Qt5::Network
    Qt5::Test
)

target_link_libraries(youtube_tests PRIVATE
    foopipe_core
    Qt5::Core
    Qt5::Network
    Qt5::Test
)

set_target_properties(FooPipe PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO
)

install(TARGETS FooPipe RUNTIME DESTINATION .)
install(FILES manifest.json foopipe.apparmor foopipe.desktop
    DESTINATION .
)
install(FILES foopipe.url-dispatcher
    DESTINATION .
)
install(FILES assets/foopipe.svg
    DESTINATION assets
)
# License and privacy notes travel with the click (OpenStore, #30)
install(FILES LICENSE THIRD_PARTY_NOTICES.md PRIVACY.md
    DESTINATION licenses
)

# FooPipe's yt-dlp plugin (#24), next to the binary: installed into the click
# and copied into the build folder for desktop runs.
install(DIRECTORY yt-dlp-plugins DESTINATION .)
file(COPY yt-dlp-plugins DESTINATION "${CMAKE_BINARY_DIR}")

# Optional bundled extractor for Ubuntu Touch (the sandbox cannot run system programs).
# Put the official standalone yt-dlp build in bundle/yt-dlp/ (executable named yt-dlp)
# and the deno binary in bundle/deno; see docs/BUILDING.md.
set(FOOPIPE_BUNDLE_DIR "${CMAKE_SOURCE_DIR}/bundle" CACHE PATH "Directory with bundled yt-dlp and deno")
if(EXISTS "${FOOPIPE_BUNDLE_DIR}/yt-dlp/yt-dlp")
    install(DIRECTORY "${FOOPIPE_BUNDLE_DIR}/yt-dlp" DESTINATION . USE_SOURCE_PERMISSIONS)
endif()
if(EXISTS "${FOOPIPE_BUNDLE_DIR}/deno")
    install(PROGRAMS "${FOOPIPE_BUNDLE_DIR}/deno" DESTINATION .)
endif()
if(EXISTS "${FOOPIPE_BUNDLE_DIR}/deno-LICENSE.md")
    install(FILES "${FOOPIPE_BUNDLE_DIR}/deno-LICENSE.md" DESTINATION licenses)
endif()

set_target_properties(foopipe_tests PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO
)

enable_testing()
add_test(NAME foopipe_tests COMMAND foopipe_tests)
add_test(NAME peertube_tests COMMAND peertube_tests)
add_test(NAME bandcamp_tests COMMAND bandcamp_tests)
add_test(NAME mediaccc_tests COMMAND mediaccc_tests)
add_test(NAME stream_selection_tests COMMAND stream_selection_tests)
add_test(NAME mirror_resolver_tests COMMAND mirror_resolver_tests)
add_test(NAME network_errors_tests COMMAND network_errors_tests)
add_test(NAME subscription_feeds_tests COMMAND subscription_feeds_tests)
add_test(NAME playback_download_tests COMMAND playback_download_tests)
add_test(NAME database_tests COMMAND database_tests)
add_test(NAME youtube_tests COMMAND youtube_tests)

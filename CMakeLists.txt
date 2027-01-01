cmake_minimum_required(VERSION 3.24)
project(WallPlayer VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network Test)

set(MPV_DIR "${CMAKE_SOURCE_DIR}/third_party/mpv")
add_library(mpv SHARED IMPORTED)
set_target_properties(mpv PROPERTIES
    IMPORTED_IMPLIB "${MPV_DIR}/mpv.lib"
    IMPORTED_LOCATION "${MPV_DIR}/libmpv-2.dll"
    INTERFACE_INCLUDE_DIRECTORIES "${MPV_DIR}/include")

configure_file(res/version.rc.in "${CMAKE_BINARY_DIR}/version.rc" @ONLY)

add_executable(WallPlayer
    res/app.manifest
    res/app.rc
    "${CMAKE_BINARY_DIR}/version.rc"
    src/app/AdjustPanel.cpp
    src/app/ControlBar.cpp
    src/app/MaskEditor.cpp
    src/app/PanelWindow.cpp
    src/app/PlaylistView.cpp
    src/app/SettingsPanel.cpp
    src/app/ScreensPopup.cpp
    src/core/Displays.cpp
    src/app/Shortcuts.cpp
    src/app/ShortcutsPage.cpp
    src/app/Shots.cpp
    src/app/SingleInstance.cpp
    src/app/Ui.cpp
    src/app/VideoWindow.cpp
    src/app/Widgets.cpp
    src/app/main.cpp
    src/core/AppCore.cpp
    src/core/Engine.cpp
    src/core/FileTypes.cpp
    src/core/Lang.cpp
    src/core/Masks.cpp
    src/core/Settings.cpp
    src/core/Thumbnailer.cpp
    src/media/MpvPlayer.cpp
    src/render/RenderThread.cpp
    src/render/SourceRenderer.cpp
    src/render/TestCard.cpp
    src/render/Warp.cpp)
# A windowed program: no console window behind the picture.
set_target_properties(WallPlayer PROPERTIES WIN32_EXECUTABLE TRUE)
target_include_directories(WallPlayer PRIVATE src)
target_link_libraries(WallPlayer PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network mpv d3d11 dxgi d3dcompiler shlwapi)
target_compile_definitions(WallPlayer PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN
    APP_VERSION="${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}")
target_compile_options(WallPlayer PRIVATE /W4 /utf-8 /permissive-)
add_custom_command(TARGET WallPlayer POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${MPV_DIR}/libmpv-2.dll" $<TARGET_FILE_DIR:WallPlayer>
    # Qt next to the program, so that it also starts from Explorer.
    COMMAND "${QT6_INSTALL_PREFIX}/bin/windeployqt.exe" --no-translations --no-compiler-runtime --verbose 0
            $<TARGET_FILE:WallPlayer>)

enable_testing()
add_executable(geometry_test tests/geometry_test.cpp)
target_include_directories(geometry_test PRIVATE src)
target_link_libraries(geometry_test PRIVATE Qt6::Core Qt6::Test)
target_compile_options(geometry_test PRIVATE /W4 /utf-8 /permissive-)
add_test(NAME geometry COMMAND geometry_test)

add_executable(paths_test tests/paths_test.cpp src/app/Shortcuts.cpp src/core/FileTypes.cpp src/core/Masks.cpp src/core/Settings.cpp)
target_include_directories(paths_test PRIVATE src)
target_link_libraries(paths_test PRIVATE Qt6::Core Qt6::Gui Qt6::Test d3d11 shlwapi)
target_compile_definitions(paths_test PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(paths_test PRIVATE /W4 /utf-8 /permissive-)
add_test(NAME paths COMMAND paths_test)

add_executable(masks_test tests/masks_test.cpp src/core/Masks.cpp)
target_include_directories(masks_test PRIVATE src)
target_link_libraries(masks_test PRIVATE Qt6::Core Qt6::Gui Qt6::Test)
target_compile_options(masks_test PRIVATE /W4 /utf-8 /permissive-)
add_test(NAME masks COMMAND masks_test)

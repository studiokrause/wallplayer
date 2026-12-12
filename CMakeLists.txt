cmake_minimum_required(VERSION 3.24)
project(WallPlayer VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Test)

set(MPV_DIR "${CMAKE_SOURCE_DIR}/third_party/mpv")
add_library(mpv SHARED IMPORTED)
set_target_properties(mpv PROPERTIES
    IMPORTED_IMPLIB "${MPV_DIR}/mpv.lib"
    IMPORTED_LOCATION "${MPV_DIR}/libmpv-2.dll"
    INTERFACE_INCLUDE_DIRECTORIES "${MPV_DIR}/include")

add_executable(WallPlayer
    res/app.rc
    src/app/AdjustPanel.cpp
    src/app/ControlBar.cpp
    src/app/PanelWindow.cpp
    src/app/PlaylistView.cpp
    src/app/Shots.cpp
    src/app/Ui.cpp
    src/app/VideoWindow.cpp
    src/app/Widgets.cpp
    src/app/main.cpp
    src/core/AppCore.cpp
    src/core/Engine.cpp
    src/core/Lang.cpp
    src/core/Settings.cpp
    src/core/Thumbnailer.cpp
    src/media/MpvPlayer.cpp
    src/render/RenderThread.cpp
    src/render/Warp.cpp)
target_include_directories(WallPlayer PRIVATE src)
target_link_libraries(WallPlayer PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets mpv d3d11 dxgi d3dcompiler)
target_compile_definitions(WallPlayer PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(WallPlayer PRIVATE /W4 /utf-8 /permissive-)
add_custom_command(TARGET WallPlayer POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${MPV_DIR}/libmpv-2.dll" $<TARGET_FILE_DIR:WallPlayer>)

enable_testing()
add_executable(geometry_test tests/geometry_test.cpp)
target_include_directories(geometry_test PRIVATE src)
target_link_libraries(geometry_test PRIVATE Qt6::Core Qt6::Test)
target_compile_options(geometry_test PRIVATE /W4 /utf-8 /permissive-)
add_test(NAME geometry COMMAND geometry_test)

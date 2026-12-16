\cmake_minimum_required(VERSION 3.18)
project(modmenu CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(modmenu SHARED
    modmenu.cpp
    and64inlinehook/And64InlineHook.cpp
    imgui/imgui.cpp
    imgui/imgui_draw.cpp
    imgui/imgui_tables.cpp
    imgui/imgui_widgets.cpp
    imgui/backends/imgui_impl_opengl3.cpp
    imgui/backends/imgui_impl_android.cpp
)

target_include_directories(modmenu PRIVATE
    ${CMAKE_SOURCE_DIR}/and64inlinehook
    ${CMAKE_SOURCE_DIR}/imgui
    ${CMAKE_SOURCE_DIR}/imgui/backends
)

target_link_libraries(modmenu
    log
    android
    EGL
    GLESv2
    dl
)

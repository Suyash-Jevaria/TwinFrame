# Copyright (C) 2026 Suyash Jevaria
# SPDX-License-Identifier: GPL-3.0-only
cmake_minimum_required(VERSION 3.20)
project(TwinFrame LANGUAGES CXX RC)
add_executable(TwinFrame WIN32 TwinFrame.cpp TwinFrame.rc)
add_executable(TwinFrameBench EXCLUDE_FROM_ALL bench.cpp TwinFrame.rc)
set_property(SOURCE TwinFrame.rc PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/motion.hlsl;${CMAKE_CURRENT_SOURCE_DIR}/TwinFrame.ico")
foreach(app TwinFrame TwinFrameBench)
    target_include_directories(${app} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_features(${app} PRIVATE cxx_std_17)
    target_link_libraries(${app} PRIVATE d3d11 dxgi windowscodecs ole32 user32 shell32 uuid gdi32 runtimeobject dwmapi winmm comctl32)
    if(MSVC)
        target_compile_options(${app} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/W4;/permissive-;/utf-8>")
        set_property(TARGET ${app} PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
        target_link_libraries(${app} PRIVATE d3dcompiler)
    else()
        target_link_libraries(${app} PRIVATE d3dcompiler_47)
        target_link_options(${app} PRIVATE -static)
    endif()
endforeach()
if(MSVC)
    target_link_options(TwinFrame PRIVATE /ENTRY:mainCRTStartup)
endif()
add_custom_target(runtime_files ALL
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/motion.hlsl"
        "${CMAKE_CURRENT_SOURCE_DIR}/cyberpunk-45.bat"
        "${CMAKE_CURRENT_SOURCE_DIR}/start.bat"
        "${CMAKE_CURRENT_SOURCE_DIR}/selftest.bat"
        "${CMAKE_CURRENT_SOURCE_DIR}/probe.bat"
        "$<TARGET_FILE_DIR:TwinFrame>"
    DEPENDS TwinFrame VERBATIM)

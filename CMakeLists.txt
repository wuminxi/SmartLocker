cmake_minimum_required(VERSION 3.21)

project(SmartLocker
    VERSION 1.0.0
    DESCRIPTION "智能快递柜状态监控与管理系统"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

if(MSVC)
    add_compile_options(/utf-8)
endif()
if(MINGW)
    add_compile_options(-finput-charset=UTF-8 -fexec-charset=UTF-8)
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets Network Sql Charts Svg)
find_package(Qt6 QUIET COMPONENTS Test)

add_subdirectory(src)
add_subdirectory(simulator)

# 可选：证据图生成工具（离屏渲染真实界面并截图，供课程设计报告使用）
option(SMARTLOCKER_BUILD_TOOLS "构建截图等辅助工具" OFF)
if(SMARTLOCKER_BUILD_TOOLS)
    add_subdirectory(tools/shotgen)
endif()

enable_testing()
if(TARGET Qt6::Test)
    add_subdirectory(tests)
else()
    message(WARNING "未找到 Qt6::Test 组件，跳过单元测试构建")
endif()

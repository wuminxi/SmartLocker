set(SHOTGEN_SOURCES main.cpp)

# 复用主程序与模拟器的全部源码，仅替换入口
file(GLOB_RECURSE APP_CORE_SOURCES
    ${CMAKE_SOURCE_DIR}/src/core/*.cpp
    ${CMAKE_SOURCE_DIR}/src/net/*.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/*.cpp
)
list(FILTER APP_CORE_SOURCES EXCLUDE REGEX ".*/main\\.cpp$")

qt_add_executable(ShotGen
    ${SHOTGEN_SOURCES}
    ${APP_CORE_SOURCES}
    ${CMAKE_SOURCE_DIR}/simulator/simulatorwindow.cpp
    ${CMAKE_SOURCE_DIR}/simulator/simulatorwindow.h
    ${CMAKE_SOURCE_DIR}/simulator/virtualdevice.cpp
    ${CMAKE_SOURCE_DIR}/simulator/virtualdevice.h
)

# 与主程序共用同一份界面资源（图标与插图）
qt_add_resources(ShotGen "shotgen_resources"
    PREFIX "/res"
    BASE "${CMAKE_SOURCE_DIR}/resources"
    FILES
        ${CMAKE_SOURCE_DIR}/resources/icons/layout-dashboard.svg
        ${CMAKE_SOURCE_DIR}/resources/icons/grid-2x2.svg
        ${CMAKE_SOURCE_DIR}/resources/icons/key-round.svg
        ${CMAKE_SOURCE_DIR}/resources/icons/bell-ring.svg
        ${CMAKE_SOURCE_DIR}/resources/icons/scroll-text.svg
        ${CMAKE_SOURCE_DIR}/resources/icons/chart-column.svg
        ${CMAKE_SOURCE_DIR}/resources/icons/chart-pie.svg
        ${CMAKE_SOURCE_DIR}/resources/icons/server.svg
        ${CMAKE_SOURCE_DIR}/resources/icons/package.svg
        ${CMAKE_SOURCE_DIR}/resources/icons/package-open.svg
        ${CMAKE_SOURCE_DIR}/resources/icons/package-check.svg
        ${CMAKE_SOURCE_DIR}/resources/icons/door-open.svg
        ${CMAKE_SOURCE_DIR}/resources/icons/clock.svg
        ${CMAKE_SOURCE_DIR}/resources/icons/wifi.svg
        ${CMAKE_SOURCE_DIR}/resources/icons/shield-check.svg
        ${CMAKE_SOURCE_DIR}/resources/icons/circle-alert.svg
        ${CMAKE_SOURCE_DIR}/resources/icons/circle-check-big.svg
        ${CMAKE_SOURCE_DIR}/resources/icons/search.svg
        ${CMAKE_SOURCE_DIR}/resources/icons/download.svg
        ${CMAKE_SOURCE_DIR}/resources/icons/inbox.svg
        ${CMAKE_SOURCE_DIR}/resources/icons/trending-up.svg
        ${CMAKE_SOURCE_DIR}/resources/icons/lock-keyhole.svg
        ${CMAKE_SOURCE_DIR}/resources/images/hero-locker.png
)

target_include_directories(ShotGen PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/core
    ${CMAKE_SOURCE_DIR}/src/ui
    ${CMAKE_SOURCE_DIR}/simulator
)

target_link_libraries(ShotGen PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
    Qt6::Sql
    Qt6::Charts
    Qt6::Svg
)

# 控制台程序，便于观察导出的文件清单
set_target_properties(ShotGen PROPERTIES WIN32_EXECUTABLE FALSE)

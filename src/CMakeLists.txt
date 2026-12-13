set(APP_SOURCES
    main.cpp
    core/protocol.cpp
    core/protocol.h
    core/database.cpp
    core/database.h
    core/devicemodel.cpp
    core/devicemodel.h
    core/lockermodel.cpp
    core/lockermodel.h
    core/eventmodel.cpp
    core/eventmodel.h
    core/logmodel.cpp
    core/logmodel.h
    core/commandmodel.cpp
    core/commandmodel.h
    core/lockerservice.cpp
    core/lockerservice.h
    net/clientsession.cpp
    net/clientsession.h
    net/serverworker.cpp
    net/serverworker.h
    ui/theme.h
    ui/mainwindow.cpp
    ui/mainwindow.h
    ui/pagedashboard.cpp
    ui/pagedashboard.h
    ui/pagelockers.cpp
    ui/pagelockers.h
    ui/pagepickup.cpp
    ui/pagepickup.h
    ui/pageevents.cpp
    ui/pageevents.h
    ui/pagelogs.cpp
    ui/pagelogs.h
    ui/pagestats.cpp
    ui/pagestats.h
)

qt_add_executable(SmartLocker ${APP_SOURCES})

# 界面资源：lucide 图标（ISC 许可）与装饰插图
qt_add_resources(SmartLocker "app_resources"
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

target_include_directories(SmartLocker PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/core
)

target_link_libraries(SmartLocker PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
    Qt6::Sql
    Qt6::Charts
    Qt6::Svg
)

# 编译期由 CMake 生成 application 元信息（可选）
set_target_properties(SmartLocker PROPERTIES
    WIN32_EXECUTABLE $<IF:$<CONFIG:Release>,TRUE,FALSE>
)

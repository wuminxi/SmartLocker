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
)

# 编译期由 CMake 生成 application 元信息（可选）
set_target_properties(SmartLocker PROPERTIES
    WIN32_EXECUTABLE $<IF:$<CONFIG:Release>,TRUE,FALSE>
)

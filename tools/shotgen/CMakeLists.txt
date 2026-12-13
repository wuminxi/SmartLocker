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
)

# 控制台程序，便于观察导出的文件清单
set_target_properties(ShotGen PROPERTIES WIN32_EXECUTABLE FALSE)

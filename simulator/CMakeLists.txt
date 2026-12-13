set(SIM_SOURCES
    main.cpp
    simulatorwindow.cpp
    simulatorwindow.h
    virtualdevice.cpp
    virtualdevice.h
    ${CMAKE_SOURCE_DIR}/src/core/protocol.cpp
    ${CMAKE_SOURCE_DIR}/src/core/protocol.h
)

qt_add_executable(LockerSimulator ${SIM_SOURCES})

target_include_directories(LockerSimulator PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(LockerSimulator PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
)

# 把启动配置复制到可执行文件旁，方便一键演示
add_custom_command(TARGET LockerSimulator POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/simulator.ini
            $<TARGET_FILE_DIR:LockerSimulator>/simulator.ini
    COMMENT "复制 simulator.ini 到输出目录"
)

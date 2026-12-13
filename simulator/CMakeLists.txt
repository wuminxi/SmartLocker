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

add_executable(TestProtocol
    test_protocol.cpp
    ${CMAKE_SOURCE_DIR}/src/core/protocol.cpp
)

target_include_directories(TestProtocol PRIVATE
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(TestProtocol PRIVATE
    Qt6::Core
    Qt6::Test
)

add_test(NAME TestProtocol COMMAND TestProtocol)

# 单元测试保留控制台输出，便于在终端与 CI 中查看断言结果
set_target_properties(TestProtocol PROPERTIES WIN32_EXECUTABLE FALSE)

# ---- 业务层集成测试：直接把协议帧喂给 LockerService ----
add_executable(TestService
    test_service.cpp
    ${CMAKE_SOURCE_DIR}/src/core/protocol.cpp
    ${CMAKE_SOURCE_DIR}/src/core/database.cpp
    ${CMAKE_SOURCE_DIR}/src/core/lockerservice.cpp
)

target_include_directories(TestService PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/core
)

target_link_libraries(TestService PRIVATE
    Qt6::Core
    Qt6::Sql
    Qt6::Test
)

add_test(NAME TestService COMMAND TestService)
set_target_properties(TestService PROPERTIES WIN32_EXECUTABLE FALSE)

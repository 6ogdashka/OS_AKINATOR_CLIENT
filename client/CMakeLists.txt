cmake_minimum_required(VERSION 3.16)

set(CMAKE_AUTORCC ON)

add_executable(akinator-client
    main.cpp
    connection.cpp
    connection.h
    mainwindow.cpp
    mainwindow.h
    resources.qrc
)

target_include_directories(akinator-client PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/protocol
)

target_link_libraries(akinator-client
    PRIVATE
        Qt6::Core
        Qt6::Network
        Qt6::Widgets
        gamecore
)

if(APPLE)
    set_target_properties(akinator-client PROPERTIES BUILD_RPATH "@loader_path" INSTALL_RPATH "@loader_path")
elseif(UNIX)
    set_target_properties(akinator-client PROPERTIES BUILD_RPATH "$ORIGIN" INSTALL_RPATH "$ORIGIN")
endif()

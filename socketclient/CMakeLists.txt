cmake_minimum_required(VERSION 3.16)
project(socketclient VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network)

qt_standard_project_setup(REQUIRES 6.6)

qt_add_executable(socketclient
    main.cpp
    login.h
    login.cpp
    login.ui
    client.h
    client.cpp
    client.ui
    mainwindow.h
    mainwindow.cpp
    mainwindow.ui
)

# 显式嵌入 CA 证书，路径与 qrc 保持一致：:/certs/certs/ca.crt
qt_add_resources(socketclient "app_resources"
    PREFIX "/certs"
    FILES certs/ca.crt
)

target_link_libraries(socketclient PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
)

set_target_properties(socketclient PROPERTIES
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

install(TARGETS socketclient
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

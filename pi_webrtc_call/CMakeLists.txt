# CMakeLists.txt
cmake_minimum_required(VERSION 3.16)
project(pi_webrtc_call VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Quick WebSockets Network)
find_package(PkgConfig REQUIRED)

pkg_check_modules(GST REQUIRED IMPORTED_TARGET
    gstreamer-1.0
    gstreamer-app-1.0
    gstreamer-webrtc-1.0
    gstreamer-sdp-1.0
)

qt_standard_project_setup(REQUIRES 6.5)

qt_add_executable(apppi_webrtc_call
    main.cpp
    callcontroller.h
    callcontroller.cpp
    signalingclient.h
    signalingclient.cpp
    aicontroller.h
    aicontroller.cpp
)

include(GNUInstallDirs)

install(TARGETS apppi_webrtc_call
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

qt_add_qml_module(apppi_webrtc_call
    URI pi_webrtc_call
    QML_FILES
        Main.qml
        WebRtcCallPage.qml
        AiDetectionPage.qml
        SOURCES aicontroller.h aicontroller.cpp
)

target_link_libraries(apppi_webrtc_call
    PRIVATE
        Qt6::Quick
        Qt6::WebSockets
        PkgConfig::GST
        /path/to/libtensorflowlite.so
)

# Điều chỉnh đường dẫn trỏ đúng tới thư mục header & libtensorflowlite.so (aarch64) trên máy Host
target_include_directories(apppi_webrtc_call PRIVATE /path/to/tensorflow_src)
target_link_libraries(apppi_webrtc_call PRIVATE /path/to/libtensorflowlite.so)
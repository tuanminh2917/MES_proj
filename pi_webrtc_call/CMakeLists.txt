# CMakeLists.txt
cmake_minimum_required(VERSION 3.16)
project(pi_webrtc_call VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(TFLITE_SRC_DIR "$ENV{HOME}/tflite_workspace/tensorflow_src" CACHE PATH "Đường dẫn mã nguồn TensorFlow")
set(TFLITE_BUILD_DIR "$ENV{HOME}/tflite_workspace/build_arm64" CACHE PATH "Đường dẫn build TFLite")

if(NOT EXISTS "${TFLITE_BUILD_DIR}/libtensorflow-lite.so")
    message(FATAL_ERROR "Không tìm thấy libtensorflow-lite.so tại ${TFLITE_BUILD_DIR}")
endif()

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
    iphelper.h
    optbrowser.h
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
        SOURCES iphelper.h
        QML_FILES OptBrowserPage.qml
        SOURCES optbrowser.h
        SOURCES devicehelper.h
)

target_link_libraries(apppi_webrtc_call
    PRIVATE
        Qt6::Quick
        Qt6::WebSockets
        Qt6::Network
        PkgConfig::GST
        ${TFLITE_BUILD_DIR}/libtensorflow-lite.so
)

# Điều chỉnh đường dẫn trỏ đúng tới thư mục header & libtensorflowlite.so (aarch64) trên máy Host
target_include_directories(apppi_webrtc_call PRIVATE
    ${TFLITE_SRC_DIR}
    ${TFLITE_BUILD_DIR}/flatbuffers/include
)

target_link_options(apppi_webrtc_call PRIVATE
    "-Wl,-rpath-link,${TFLITE_BUILD_DIR}/libs"
)
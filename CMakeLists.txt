cmake_minimum_required(VERSION 3.16)
project(FaceOrganizer VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 6.4 COMPONENTS Quick REQUIRED)
qt_standard_project_setup(REQUIRES 6.4)

# ONNX Runtime
set(ORT_ROOT "${CMAKE_SOURCE_DIR}/third_party/onnxruntime")
set(ORT_INCLUDE "${ORT_ROOT}/include")
set(ORT_LIB "${ORT_ROOT}/lib/libonnxruntime.so")

# LibRaw via pkg-config
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBRAW REQUIRED libraw_r)

# Executable target (nama beda dari URI QML module biar ga tabrakan)
qt_add_executable(FaceOrganizerApp
    src/main.cpp
)

# QML module (URI tetap FaceOrganizer)
qt_add_qml_module(FaceOrganizerApp
    URI FaceOrganizer
    VERSION 1.0
    QML_FILES
        src/main.qml
)

# Include dirs
target_include_directories(FaceOrganizerApp PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${ORT_INCLUDE}
    ${LIBRAW_INCLUDE_DIRS}
)

# Link libraries
target_link_libraries(FaceOrganizerApp PRIVATE
    Qt6::Quick
    ${ORT_LIB}
    ${LIBRAW_LIBRARIES}
)

# Copy ONNX Runtime shared lib next to binary
add_custom_command(TARGET FaceOrganizerApp POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${ORT_LIB}
        $<TARGET_FILE_DIR:FaceOrganizerApp>/libonnxruntime.so
)
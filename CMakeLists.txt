cmake_minimum_required(VERSION 3.16)
project(FaceOrganizer VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 6.4 COMPONENTS Quick QuickControls2 Sql Widgets Test REQUIRED)
qt_standard_project_setup(REQUIRES 6.4)

# ONNX Runtime
set(ORT_ROOT "${CMAKE_SOURCE_DIR}/third_party/onnxruntime")
set(ORT_INCLUDE "${ORT_ROOT}/include")
if(WIN32)
    set(ORT_LIB "${ORT_ROOT}/lib/onnxruntime.lib")
    set(ORT_DLL "${ORT_ROOT}/lib/onnxruntime.dll")
else()
    set(ORT_LIB "${ORT_ROOT}/lib/libonnxruntime.so")
endif()

# LibRaw via pkg-config
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBRAW REQUIRED libraw_r)

# Core static library (shared by FaceOrganizerApp and unit tests)
add_library(FaceOrganizerCore STATIC
    include/app_paths.h
    include/database.h
    include/image_loader.h
    include/thumbnail_cache.h
    include/photo_image_provider.h
    include/face_engine.h
    include/cluster_engine.h
    include/indexer.h
    include/photo_model.h
    include/person_model.h
    include/face_model.h
    include/app_controller.h
    src/app_paths.cpp
    src/database.cpp
    src/image_loader.cpp
    src/thumbnail_cache.cpp
    src/photo_image_provider.cpp
    src/face_engine.cpp
    src/cluster_engine.cpp
    src/indexer.cpp
    src/photo_model.cpp
    src/person_model.cpp
    src/face_model.cpp
    src/app_controller.cpp
)

target_include_directories(FaceOrganizerCore PUBLIC
    ${CMAKE_SOURCE_DIR}/include
    ${ORT_INCLUDE}
    ${LIBRAW_INCLUDE_DIRS}
)

target_link_libraries(FaceOrganizerCore PUBLIC
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Sql
    Qt6::Widgets
    ${ORT_LIB}
    ${LIBRAW_LIBRARIES}
)

# Executable target (distinct from QML module URI FaceOrganizer)
qt_add_executable(FaceOrganizerApp
    src/main.cpp
)

qt_add_qml_module(FaceOrganizerApp
    URI FaceOrganizer
    VERSION 1.0
    QML_FILES
        src/main.qml
        src/qml/Theme.qml
        src/qml/I18n.qml
        src/qml/GalleryView.qml
        src/qml/PeopleView.qml
        src/qml/PhotoPreviewOverlay.qml
)

target_link_libraries(FaceOrganizerApp PRIVATE
    FaceOrganizerCore
)

if(UNIX AND NOT APPLE)
    set_target_properties(FaceOrganizerApp PROPERTIES
        BUILD_RPATH "${ORT_ROOT}/lib;$ORIGIN"
        INSTALL_RPATH "$ORIGIN"
    )
endif()

# Copy ONNX Runtime shared lib next to binary
if(WIN32)
    add_custom_command(TARGET FaceOrganizerApp POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${ORT_DLL}
            $<TARGET_FILE_DIR:FaceOrganizerApp>/onnxruntime.dll
    )
else()
    add_custom_command(TARGET FaceOrganizerApp POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${ORT_LIB}
            $<TARGET_FILE_DIR:FaceOrganizerApp>/libonnxruntime.so
    )
endif()

# Unit tests
enable_testing()
add_executable(FaceOrganizerTests
    tests/test_core.cpp
)
target_compile_definitions(FaceOrganizerTests PRIVATE
    SOURCE_MODELS_DIR="${CMAKE_SOURCE_DIR}/models/buffalo_l"
)
target_link_libraries(FaceOrganizerTests PRIVATE
    FaceOrganizerCore
    Qt6::Test
)
if(UNIX AND NOT APPLE)
    set_target_properties(FaceOrganizerTests PROPERTIES
        BUILD_RPATH "${ORT_ROOT}/lib;$ORIGIN"
    )
endif()
add_test(NAME FaceOrganizerTests COMMAND FaceOrganizerTests)

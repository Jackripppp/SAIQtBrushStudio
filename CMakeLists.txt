cmake_minimum_required(VERSION 3.21)
project(SAIQtBrushStudio VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.2 REQUIRED COMPONENTS Core Gui Widgets)

include(FetchContent)
FetchContent_Declare(psd_sdk
    GIT_REPOSITORY https://github.com/MolecularMatters/psd_sdk.git
    GIT_TAG bfa117317e8bb15bfc9f76bad5800da603fddd1d
    GIT_SHALLOW FALSE
)
FetchContent_GetProperties(psd_sdk)
if(NOT psd_sdk_POPULATED)
    FetchContent_Populate(psd_sdk)
    add_subdirectory(${psd_sdk_SOURCE_DIR}/src/Psd ${psd_sdk_BINARY_DIR}/Psd)
endif()

add_executable(SAIQtBrushStudio
    src/main.cpp
    src/MainWindow.h src/MainWindow.cpp
    src/CanvasWidget.h src/CanvasWidget.cpp
    src/BrushEngine.h src/BrushEngine.cpp
    src/BrushPreset.h src/BrushPreset.cpp
    src/StrokeProcessor.h src/StrokeProcessor.cpp
    src/PsdDocumentIO.h src/PsdDocumentIO.cpp
)
set_property(TARGET SAIQtBrushStudio PROPERTY CXX_STANDARD 17)
target_include_directories(SAIQtBrushStudio PRIVATE ${psd_sdk_SOURCE_DIR}/src/Psd)
target_link_libraries(SAIQtBrushStudio PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets Psd)

add_custom_command(TARGET SAIQtBrushStudio POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/presets $<TARGET_FILE_DIR:SAIQtBrushStudio>/presets
    COMMAND ${CMAKE_COMMAND} -E make_directory
            $<TARGET_FILE_DIR:SAIQtBrushStudio>/resources
    COMMAND ${CMAKE_COMMAND} -E make_directory
            $<TARGET_FILE_DIR:SAIQtBrushStudio>/licenses
    COMMAND ${CMAKE_COMMAND} -E copy
            ${CMAKE_CURRENT_SOURCE_DIR}/third_party/psd_sdk/LICENSE
            $<TARGET_FILE_DIR:SAIQtBrushStudio>/licenses/psd_sdk_LICENSE.txt
)

if(MSVC)
    target_compile_options(SAIQtBrushStudio PRIVATE /W4 /permissive-)
else()
    target_compile_options(SAIQtBrushStudio PRIVATE -Wall -Wextra -Wpedantic)
endif()

install(TARGETS SAIQtBrushStudio RUNTIME DESTINATION bin)

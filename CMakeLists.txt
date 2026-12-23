cmake_minimum_required(VERSION 3.21)
project(SAIQtBrushStudio VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.2 REQUIRED COMPONENTS Core Gui Widgets)

add_executable(SAIQtBrushStudio
    src/main.cpp
    src/MainWindow.h src/MainWindow.cpp
    src/CanvasWidget.h src/CanvasWidget.cpp
    src/BrushEngine.h src/BrushEngine.cpp
    src/BrushPreset.h src/BrushPreset.cpp
    src/StrokeProcessor.h src/StrokeProcessor.cpp
)
target_link_libraries(SAIQtBrushStudio PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets)

# Keep presets/resources beside the executable for both single- and multi-config generators.
add_custom_command(TARGET SAIQtBrushStudio POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/presets $<TARGET_FILE_DIR:SAIQtBrushStudio>/presets
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/resources $<TARGET_FILE_DIR:SAIQtBrushStudio>/resources
)

if(MSVC)
    target_compile_options(SAIQtBrushStudio PRIVATE /W4 /permissive-)
else()
    target_compile_options(SAIQtBrushStudio PRIVATE -Wall -Wextra -Wpedantic)
endif()

install(TARGETS SAIQtBrushStudio RUNTIME DESTINATION bin)

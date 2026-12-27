cmake_minimum_required(VERSION 3.16)
project(MusicPlayerGui LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)
qt_standard_project_setup()

qt_add_executable(MusicPlayerGui
    WIN32
    main.cpp
    mainwindow.h
    mainwindow.cpp
    audio.h
    audio.cpp
)

target_link_libraries(MusicPlayerGui PRIVATE Qt6::Widgets winmm)

set_target_properties(MusicPlayerGui PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)

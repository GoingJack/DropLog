cmake_minimum_required(VERSION 3.21)
project(DropLog VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(MSVC)
    add_compile_options(/utf-8 /W4 /permissive- /Zc:__cplusplus)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()
find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Network Sql)

add_library(droplog_core STATIC
    src/records.cpp src/records.h
    src/archive.cpp src/archive.h
    src/sync.cpp src/sync.h
    src/instance.cpp src/instance.h
)
target_link_libraries(droplog_core PUBLIC Qt6::Network Qt6::Sql)
target_include_directories(droplog_core PUBLIC src)
target_compile_definitions(droplog_core PUBLIC DROPLOG_VERSION="${PROJECT_VERSION}")

add_library(droplog_ui STATIC
    src/desktop.cpp src/desktop.h
    src/dialogs.cpp src/dialogs.h
    src/art.cpp src/art.h
    src/window.cpp src/window.h
    src/widgets.cpp src/widgets.h
)
target_link_libraries(droplog_ui PUBLIC droplog_core Qt6::Widgets)
qt_add_resources(droplog_ui "interface" PREFIX "/" FILES assets/interface.qss)
if(WIN32)
    target_link_libraries(droplog_ui PRIVATE dwmapi)
endif()

qt_add_executable(DropLog WIN32 MACOSX_BUNDLE src/main.cpp)
if(WIN32)
    configure_file(assets/windows.rc.in windows.rc @ONLY)
    target_sources(DropLog PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/windows.rc)
    target_include_directories(DropLog PRIVATE assets)
endif()
target_link_libraries(DropLog PRIVATE droplog_ui)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    foreach(suite IN ITEMS core sync gui instance)
        add_executable(test_${suite} tests/test_${suite}.cpp)
        target_link_libraries(test_${suite} PRIVATE Qt6::Test droplog_ui)
        add_test(NAME ${suite} COMMAND test_${suite})
        set_tests_properties(${suite} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)
    endforeach()
    foreach(scale IN ITEMS 1.25 1.5 2)
        add_test(NAME dpi_${scale} COMMAND test_gui rowHover layoutAndActivation demoNavigation)
        set_tests_properties(dpi_${scale} PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_SCALE_FACTOR=${scale};DROPLOG_SCREENSHOTS="
            TIMEOUT 60)
    endforeach()
endif()

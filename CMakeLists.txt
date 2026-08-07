cmake_minimum_required(VERSION 4.1)
project(PortShift)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)


find_package(Qt6 COMPONENTS
        Core
        Gui
        Widgets
        REQUIRED)

include(FetchContent)

FetchContent_Declare(
        QHotkey
        GIT_REPOSITORY https://github.com/Skycoder42/QHotkey.git
        GIT_TAG        34330d6ff5d2ca111c376f6d7da66be9d1817430 # 1.5.0
)

FetchContent_MakeAvailable(QHotkey)



add_executable(PortShift
        main.cpp
        mainwindow.h
        mainwindow.cpp
        settingsdialog.h
        settingsdialog.cpp
        monitorcontrol.h
        monitorcontrol.cpp
        monitorcontrol_win.h
        monitorcontrol_win.cpp
        monitorcontrol_linux.h
        monitorcontrol_linux.cpp
        displaywakeup.h
        displaywakeup.cpp
)

target_link_libraries(PortShift
        Qt::Core
        Qt::Gui
        Qt::Widgets
        qhotkey
)

if (WIN32)
    target_link_libraries(PortShift Dxva2)
else()
    # Linux display wake-up fakes a key press via the X11 XTEST extension.
    find_package(X11 REQUIRED)
    target_link_libraries(PortShift ${X11_LIBRARIES} ${X11_XTest_LIB})
    target_include_directories(PortShift PRIVATE ${X11_INCLUDE_DIR})
endif()

if (WIN32)
    # Use windeployqt to deploy Qt dependencies
    get_target_property(_qmake_executable Qt6::qmake IMPORTED_LOCATION)
    get_filename_component(_qt_bin_dir "${_qmake_executable}" DIRECTORY)
    find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${_qt_bin_dir}")

    if(WINDEPLOYQT_EXECUTABLE)
        add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
            COMMAND "${WINDEPLOYQT_EXECUTABLE}"
                --no-translations
                --no-system-d3d-compiler
                --no-opengl-sw
                "$<TARGET_FILE:${PROJECT_NAME}>"
            COMMENT "Running windeployqt..."
        )
    endif()
endif ()

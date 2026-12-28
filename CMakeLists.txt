
cmake_minimum_required(VERSION 3.16)

project(Kursovaya VERSION 0.1 LANGUAGES CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets LinguistTools)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets LinguistTools)

set(TS_FILES Kursovaya_ru_RU.ts)

set(PROJECT_SOURCES
    main.cpp
    main.h
    mainwindow.cpp
    mainwindow.h
    mainwindow.ui
    ${TS_FILES}

    player.h
    player.cpp

    character.h
    character.cpp

    constants.h
    constants.cpp

    playercontroller.h
    playercontroller.cpp

    textures.h
    textures.cpp

    game.h
    game.cpp

    puzzlemanager.h

    play_music.h
    play_music.cpp

    miniaudio.h

    resources.qrc
)

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)

    qt_add_executable(Kursovaya
        MANUAL_FINALIZATION
        ${PROJECT_SOURCES}
        menu.h menu.cpp
    )

    qt_create_translation(QM_FILES ${CMAKE_SOURCE_DIR} ${TS_FILES})

else()

    if(ANDROID)
        add_library(Kursovaya SHARED
            ${PROJECT_SOURCES}
        )
    else()
        add_executable(Kursovaya
            ${PROJECT_SOURCES}
        )
    endif()

    qt5_create_translation(QM_FILES ${CMAKE_SOURCE_DIR} ${TS_FILES})

endif()

target_link_libraries(Kursovaya PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
)

if(${QT_VERSION} VERSION_LESS 6.1.0)
    set(BUNDLE_ID_OPTION MACOSX_BUNDLE_GUI_IDENTIFIER com.example.Kursovaya)
endif()

set_target_properties(Kursovaya PROPERTIES
    ${BUNDLE_ID_OPTION}
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

include(GNUInstallDirs)

install(TARGETS Kursovaya
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(Kursovaya)
endif()

cmake_minimum_required(VERSION 3.16)
project(Tetris LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Нужен SFML 2.5/2.6. С SFML 3.x этот код несовместим (другой API).
find_package(SFML 2.5 COMPONENTS graphics window system audio REQUIRED)

add_executable(tetris
    src/main.cpp
    src/Game.cpp
    src/Game.h
    src/Board.cpp
    src/Board.h
    src/Piece.cpp
    src/Piece.h
    src/SoundPlayer.cpp
    src/SoundPlayer.h
)

target_link_libraries(tetris PRIVATE sfml-graphics sfml-window sfml-system sfml-audio)

if(WIN32)
    # sfml-main нужен, если проект собирается с подсистемой Windows.
    target_link_libraries(tetris PRIVATE sfml-main)
endif()

if(MSVC)
    # Исходники в UTF-8, в коде есть кириллица — включаем /utf-8.
    target_compile_options(tetris PRIVATE /utf-8 /W4)
else()
    target_compile_options(tetris PRIVATE -Wall -Wextra)
endif()

# Копируем DLL SFML рядом с exe, чтобы игра запускалась двойным щелчком.
if(WIN32)
    get_filename_component(SFML_BIN_DIR "${SFML_DIR}/../../../bin" ABSOLUTE)
    if(EXISTS "${SFML_BIN_DIR}")
        file(GLOB SFML_DLLS "${SFML_BIN_DIR}/*.dll")
        if(SFML_DLLS)
            add_custom_command(TARGET tetris POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        ${SFML_DLLS} "$<TARGET_FILE_DIR:tetris>")
        endif()
    endif()
endif()

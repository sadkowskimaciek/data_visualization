cmake_minimum_required(VERSION 3.14)
project(wizualizacja_danych)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

# --- Automatyczne pobranie GLM (header-only) ---
FetchContent_Declare(
        glm
        GIT_REPOSITORY https://github.com/g-truc/glm.git
        GIT_TAG 0.9.9.8
)
FetchContent_MakeAvailable(glm)

# --- Ścieżki do bibliotek lokalnych ---
set(SFML_DIR "${CMAKE_SOURCE_DIR}/Libs/SFML-2.5.1-windows-gcc-7.3.0-mingw-64-bit/SFML-2.5.1")
set(GLEW_DIR "${CMAKE_SOURCE_DIR}/Libs/glew-2.1.0-win32/glew-2.1.0")

# --- Pliki źródłowe projektu ---
add_executable(wizualizacja_danych
        main.cpp
)

# --- Katalogi nagłówków ---
target_include_directories(wizualizacja_danych PRIVATE
        ${SFML_DIR}/include
        ${GLEW_DIR}/include
)

# --- Katalogi bibliotek ---
target_link_directories(wizualizacja_danych PRIVATE
        ${SFML_DIR}/lib
        ${GLEW_DIR}/lib/Release/x64
)

# --- Linkowanie bibliotek ---
target_link_libraries(wizualizacja_danych
        sfml-graphics
        sfml-window
        sfml-system
        sfml-audio
        sfml-network
        glew32
        opengl32
        glm
)

# --- Skopiowanie pliku glew32.dll po kompilacji ---
add_custom_command(TARGET wizualizacja_danych POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${GLEW_DIR}/bin/Release/x64/glew32.dll"
        $<TARGET_FILE_DIR:wizualizacja_danych>
)

add_custom_command(TARGET wizualizacja_danych POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${SFML_DIR}/bin/"
        $<TARGET_FILE_DIR:wizualizacja_danych>
)

# --- Komunikaty pomocnicze ---
message(STATUS "Projekt: wizualizacja_danych")
message(STATUS "SFML dir: ${SFML_DIR}")
message(STATUS "GLEW dir: ${GLEW_DIR}")
message(STATUS "GLM fetched automatically")

cmake_minimum_required(VERSION 3.21)
project(PixaneVideo VERSION 0.8.0 LANGUAGES CXX)

# Pixane Video â€” logiciel de montage vidÃ©o de la Suite Pixane (Licence Pixane 1.3)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# Outils de dÃ©veloppement (voir CLAUDE.md) : Qt, MLT et bibliothÃ¨ques vcpkg (FFmpeg LGPLâ€¦)
set(PIXANE_DEV "D:/dev-pixane" CACHE PATH "Dossier des outils de dÃ©veloppement")
set(PIXANE_QT "${PIXANE_DEV}/Qt/6.10.3/msvc2022_64")
set(PIXANE_MLT "${PIXANE_DEV}/mlt")
set(PIXANE_VCPKG "${PIXANE_DEV}/deps/vcpkg_installed/x64-windows")
list(APPEND CMAKE_PREFIX_PATH "${PIXANE_QT}" "${PIXANE_MLT}")

find_package(Qt6 REQUIRED COMPONENTS Widgets Svg)
find_package(Mlt7 REQUIRED)

# moteur de montage (partagÃ© par le logiciel et les essais automatiques)
set(PIXANE_MOTEUR
    src/moteur.cpp src/moteur.h
    src/titres.cpp src/titres.h
    src/transitions.cpp src/transitions.h
    src/filtres_pixane.cpp src/filtres_pixane.h
    src/dossiers.cpp src/dossiers.h)

add_executable(PixaneVideo WIN32
    src/main.cpp
    src/theme.cpp src/theme.h
    src/langue.cpp src/langue.h
    src/icones.cpp src/icones.h
    src/temps.h
    ${PIXANE_MOTEUR}
    src/moniteur.cpp src/moniteur.h
    src/medias.cpp src/medias.h
    src/ligne_temps.cpp src/ligne_temps.h
    src/fenetre.cpp src/fenetre_projet.cpp src/fenetre.h
    src/preferences.cpp src/preferences.h
    src/exportation.cpp src/exportation.h
    src/dialogue_export.cpp src/dialogue_export.h
    src/panneau_exports.cpp src/panneau_exports.h
    src/editeur_titre.cpp src/editeur_titre.h
    src/panneau_transitions.cpp src/panneau_transitions.h
    src/proprietes_clip.cpp src/proprietes_clip.h
    ressources/ressources.qrc
    ressources/pixane-video.rc
)
set_target_properties(PixaneVideo PROPERTIES OUTPUT_NAME "Pixane Video")
target_compile_definitions(PixaneVideo PRIVATE
    PIXANE_VERSION="${PROJECT_VERSION}" NOMINMAX UNICODE _UNICODE)
if(MSVC)
    target_compile_options(PixaneVideo PRIVATE /utf-8 /W3)
endif()
# les en-tÃªtes de MLT demandent pthread.h (PThreads4W, fourni par vcpkg)
target_include_directories(PixaneVideo PRIVATE "${PIXANE_VCPKG}/include")
target_link_libraries(PixaneVideo PRIVATE Qt6::Widgets Qt6::Svg Mlt7::mlt++ advapi32 dbghelp)

# AprÃ¨s compilation : mettre Ã  cÃ´tÃ© du programme tout ce qu'il faut pour le lancer
# (MLT et ses modules, bibliothÃ¨ques vcpkg, Qt).
add_custom_command(TARGET PixaneVideo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${PIXANE_MLT}/mlt-7.dll" "${PIXANE_MLT}/mlt++-7.dll" "$<TARGET_FILE_DIR:PixaneVideo>"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${PIXANE_MLT}/lib/mlt" "$<TARGET_FILE_DIR:PixaneVideo>/lib/mlt"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${PIXANE_MLT}/share/mlt" "$<TARGET_FILE_DIR:PixaneVideo>/share/mlt"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${PIXANE_VCPKG}/bin" "$<TARGET_FILE_DIR:PixaneVideo>"
    COMMAND "${PIXANE_QT}/bin/windeployqt.exe" --translations fr,en --no-system-d3d-compiler --no-opengl-sw
        --no-compiler-runtime "$<TARGET_FILE:PixaneVideo>"
    COMMENT "Copie de MLT, des bibliothÃ¨ques et de Qt Ã  cÃ´tÃ© du programme"
    VERBATIM)

# Essai automatique du moteur de montage (sans fenÃªtre) : build\essai_montage.exe <vidÃ©o de test>
add_executable(essai_montage tests/essai_montage.cpp ${PIXANE_MOTEUR})
target_compile_definitions(essai_montage PRIVATE NOMINMAX UNICODE _UNICODE)
if(MSVC)
    target_compile_options(essai_montage PRIVATE /utf-8)
endif()
target_include_directories(essai_montage PRIVATE "${PIXANE_VCPKG}/include")
target_link_libraries(essai_montage PRIVATE Qt6::Gui Mlt7::mlt++)
add_dependencies(essai_montage pixane_export)

# Programme d'exportation, lancÃ© par la file d'exportation dans un processus sÃ©parÃ© (n'utilise que MLT, LGPL)
add_executable(pixane_export src/pixane_export.cpp src/filtres_pixane.cpp src/filtres_pixane.h)
set_target_properties(pixane_export PROPERTIES OUTPUT_NAME "pixane-export")
target_compile_definitions(pixane_export PRIVATE NOMINMAX UNICODE _UNICODE)
if(MSVC)
    target_compile_options(pixane_export PRIVATE /utf-8 /W3)
endif()
target_include_directories(pixane_export PRIVATE "${PIXANE_VCPKG}/include")
target_link_libraries(pixane_export PRIVATE Mlt7::mlt++)
add_dependencies(PixaneVideo pixane_export)

# Essai automatique de l'exportation : build\essai_export.exe <vidÃ©o de test> <dossier de sortie>
add_executable(essai_export tests/essai_export.cpp ${PIXANE_MOTEUR} src/exportation.cpp src/exportation.h)
target_compile_definitions(essai_export PRIVATE NOMINMAX UNICODE _UNICODE)
if(MSVC)
    target_compile_options(essai_export PRIVATE /utf-8)
endif()
target_include_directories(essai_export PRIVATE "${PIXANE_VCPKG}/include")
target_link_libraries(essai_export PRIVATE Qt6::Gui Mlt7::mlt++)
add_dependencies(essai_export PixaneVideo)

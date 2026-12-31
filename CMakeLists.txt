cmake_minimum_required(VERSION 3.21)
project(PixaneVideo VERSION 0.36.0 LANGUAGES CXX)

# Pixane Video — logiciel de montage vidéo de la Suite Pixane (Licence Pixane 1.3)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# Outils de développement (voir CLAUDE.md) : Qt, MLT et bibliothèques vcpkg (FFmpeg LGPL…)
set(PIXANE_DEV "D:/dev-pixane" CACHE PATH "Dossier des outils de développement")
set(PIXANE_QT "${PIXANE_DEV}/Qt/6.10.3/msvc2022_64")
set(PIXANE_MLT "${PIXANE_DEV}/mlt")
set(PIXANE_VCPKG "${PIXANE_DEV}/deps/vcpkg_installed/x64-windows")
set(PIXANE_WHISPER "${PIXANE_DEV}/whisper")  # whisper.cpp (MIT), compilé par dependances/build-whisper.cmd
# ONNX Runtime DirectML 1.24.4 (MIT) et DirectML 1.15.4 (Microsoft, redistribuable) : paquets NuGet ouverts dans
# D:/dev-pixane/onnx (ort, dml)
set(PIXANE_ORT "${PIXANE_DEV}/onnx/ort")
set(PIXANE_DML "${PIXANE_DEV}/onnx/dml")
# OpenCV 4 (Apache-2.0), modules calib3d / features2d / imgproc / imgcodecs (JPEG) : vcpkg, liste D:/dev-pixane/deps-ia
set(PIXANE_VCPKG_IA "${PIXANE_DEV}/deps-ia/vcpkg_installed/x64-windows")
list(APPEND CMAKE_PREFIX_PATH "${PIXANE_QT}" "${PIXANE_MLT}")

find_package(Qt6 REQUIRED COMPONENTS Widgets Svg Network Multimedia CorePrivate)
find_package(Mlt7 REQUIRED)

# Clé publique des mises à jour de la Suite Pixane (pas secrète ; la clé privée reste chez l'auteur, voir
# outils/signature_pixane.py) : intégrée au programme. Sans elle (copie modifiée), pas de vérification de signature.
set(PIXANE_CLE_MAJ_FICHIER "${CMAKE_SOURCE_DIR}/ressources/cle-publique-maj.pem")
set(PIXANE_CLE_MAJ "")
if(EXISTS "${PIXANE_CLE_MAJ_FICHIER}")
    file(READ "${PIXANE_CLE_MAJ_FICHIER}" PIXANE_CLE_MAJ)
    string(REPLACE "\r" "" PIXANE_CLE_MAJ "${PIXANE_CLE_MAJ}")
    string(REPLACE "\n" "\\n" PIXANE_CLE_MAJ "${PIXANE_CLE_MAJ}")
endif()
# refaire ce fichier quand la clé apparaît ou change
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/ressources")
configure_file(src/cle_maj.h.in "${CMAKE_BINARY_DIR}/cle_maj.h" @ONLY)
include_directories("${CMAKE_BINARY_DIR}")
link_libraries(bcrypt crypt32) # vérification des signatures (Windows)

# Plugins OpenFX : bibliothèque HostSupport de l'OpenFX SDK (BSD-3, D:/dev-pixane/openfx-src) + expat (MIT, vcpkg),
# et notre hôte (src/ofx_hote.*). Compilée sans UNICODE (HostSupport utilise les fonctions Windows en « char »).
# plugins audio : VST3 (kit de Steinberg, MIT ; bibliothèques compilées par scriptsuild-vst3-exemples.cmd) et CLAP (MIT)
set(PIXANE_VST3 "${PIXANE_DEV}/vst3sdk")
set(PIXANE_VST3_LIB "${PIXANE_DEV}/vst3-build/lib")
set(PIXANE_CLAP "${PIXANE_DEV}/clap")
add_library(essai_gain_clap MODULE tests/clap_essai.cpp) # plugin CLAP d'essai (jamais livré)
set_target_properties(essai_gain_clap PROPERTIES OUTPUT_NAME "essai-gain" SUFFIX ".clap" PREFIX ""
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins-essai")
target_include_directories(essai_gain_clap PRIVATE "${PIXANE_CLAP}/include")
set(PIXANE_VST3_HOTE module.cpp module_win32.cpp plugprovider.cpp hostclasses.cpp processdata.cpp parameterchanges.cpp
    connectionproxy.cpp pluginterfacesupport.cpp eventlist.cpp)
list(TRANSFORM PIXANE_VST3_HOTE PREPEND "${PIXANE_VST3}/public.sdk/source/vst/hosting/")
add_library(pixane_son STATIC src/hote_son.cpp src/hote_son.h src/hote_vst3.cpp src/hote_clap.cpp ${PIXANE_VST3_HOTE}
    "${PIXANE_VST3}/public.sdk/source/common/memorystream.cpp" "${PIXANE_VST3}/public.sdk/source/vst/utility/stringconvert.cpp"
    "${PIXANE_VST3}/public.sdk/source/vst/vstinitiids.cpp" "${PIXANE_VST3}/public.sdk/source/common/threadchecker_win32.cpp"
    "${PIXANE_VST3}/public.sdk/source/common/commonstringconvert.cpp" "${PIXANE_VST3}/public.sdk/source/common/commoniids.cpp")
target_include_directories(pixane_son PRIVATE "${PIXANE_VST3}" "${PIXANE_CLAP}/include")
target_compile_definitions(pixane_son PRIVATE NOMINMAX RELEASE=1 _UNICODE UNICODE)
if(MSVC)
    target_compile_options(pixane_son PRIVATE /utf-8 /W0 /Zc:char8_t-)
endif()
target_link_libraries(pixane_son PUBLIC "${PIXANE_VST3_LIB}/base.lib" "${PIXANE_VST3_LIB}/pluginterfaces.lib" ole32 shell32)
link_libraries(pixane_son "${PIXANE_VCPKG}/lib/avformat.lib" "${PIXANE_VCPKG}/lib/avcodec.lib" "${PIXANE_VCPKG}/lib/avutil.lib")
set(PIXANE_OFX "${PIXANE_DEV}/openfx-src")
file(GLOB PIXANE_OFX_SOURCES "${PIXANE_OFX}/HostSupport/src/*.cpp")
add_library(pixane_ofx STATIC ${PIXANE_OFX_SOURCES} src/ofx_hote.cpp src/ofx_hote.h)
target_include_directories(pixane_ofx PUBLIC "${PIXANE_OFX}/include" "${PIXANE_OFX}/HostSupport/include" "${PIXANE_VCPKG}/include")
target_compile_definitions(pixane_ofx PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
if(MSVC)
    target_compile_options(pixane_ofx PRIVATE /utf-8 /W0)
endif()
target_link_libraries(pixane_ofx PUBLIC "${PIXANE_VCPKG}/lib/libexpat.lib" shell32)
link_libraries(pixane_ofx)

# moteur de montage (partagé par le logiciel et les essais automatiques)
set(PIXANE_MOTEUR
    src/journal_bord.cpp src/journal_bord.h
    src/signature_maj.cpp src/signature_maj.h
    src/moteur.cpp src/moteur.h
    src/images_reelles.cpp src/images_reelles.h
    src/titres.cpp src/logo3d.cpp src/titres.h src/bandeaux_clip.cpp src/bandeaux_clip.h
    src/modeles_titres.cpp src/modeles_titres.h src/texte_anime.cpp src/texte_anime.h ressources/modeles.qrc
    src/sauvegarde_auto.cpp src/sauvegarde_auto.h
    src/transitions.cpp src/transitions.h
    src/filtres_pixane.cpp src/filtres_pixane.h src/lottie_mlt.cpp src/lottie_mlt.h src/couleurs_calcul.cpp src/couleurs_calcul.h src/son_calcul.cpp src/son_calcul.h src/image_calcul.cpp src/image_calcul.h src/effets_image.cpp src/effets_image.h src/particules.cpp src/particules.h
    src/dossiers.cpp src/dossiers.h src/menage.cpp src/menage.h
    src/projets_motion.cpp src/projets_motion.h
    src/packs.cpp src/packs.h
    src/plugins_audio.cpp src/plugins_audio.h
    src/infos_fichier.cpp src/infos_fichier.h
    src/hdr.cpp src/hdr.h
    src/polices_chaud.cpp src/polices_chaud.h
    src/import_montage.cpp src/import_montage.h
    src/export_montage.cpp src/export_montage.h
    src/rassembler.cpp src/rassembler.h
    src/rythme.cpp src/rythme.h
    src/sous_titres.cpp src/sous_titres.h src/traduction.cpp src/traduction.h
    src/cartes_ia.cpp src/cartes_ia.h src/carte_ia.h
    src/modeles_ia.cpp src/modeles_ia.h src/moteur_ia.cpp src/moteur_ia.h src/installation_moteur.cpp src/installation_moteur.h
    src/detourage.cpp src/detourage.h src/recadrage_auto.cpp src/recadrage_auto.h src/cache_apercu.cpp src/cache_apercu.h src/multicam.cpp src/multicam.h
    src/texte_efface.cpp src/texte_efface.h
    src/visu_dessin.cpp src/visu_dessin.h
    src/spectres.cpp src/spectres.h src/separation.cpp src/separation.h
    src/pistes_son.cpp src/pistes_son.h src/volume_r128.cpp src/volume_r128.h src/ducking.cpp src/ducking.h)

add_executable(PixaneVideo WIN32
    src/journal_bord_qt.cpp src/journal_bord_qt.h
    src/rapport.cpp src/rapport.h
    src/essai_singe.cpp src/singe.h
    src/main.cpp
    src/theme.cpp src/theme.h
    src/puissance.cpp src/puissance.h src/fenetres_travail.cpp src/fenetres_travail.h
    src/etalonnage.cpp src/etalonnage.h
    src/voix_off.cpp src/voix_off.h src/capture.cpp src/capture.h src/editeur_particules.cpp src/editeur_particules.h src/cadreur.cpp src/cadreur.h src/dialogue_multicam.cpp src/dialogue_multicam.h src/dialogue_son_piste.cpp src/dialogue_son_piste.h
    src/installation_polices.cpp src/installation_polices.h
    src/langue.cpp src/langue.h src/classeur_traduction.cpp src/classeur_traduction.h src/aidants.cpp src/aidants.h src/dialogue_traduire.cpp src/dialogue_traduire.h src/pages_options.cpp src/pages_options.h
    src/barre_perso.cpp src/barre_perso.h
    src/icones.cpp src/icones.h
    src/temps.h
    ${PIXANE_MOTEUR}
    src/moniteur.cpp src/moniteur.h
    src/medias.cpp src/medias.h
    src/autres_logiciels.cpp src/autres_logiciels.h
    src/pixane_photo.cpp src/pixane_photo.h
    src/zoom_souris.cpp src/zoom_souris.h
    src/panneau_projet.cpp src/panneau_projet.h
    src/ligne_temps.cpp src/ligne_temps.h
    src/fenetre.cpp src/fenetre_projet.cpp src/fenetre_assistant.cpp src/fenetre_panneaux.cpp src/fenetre_motion.cpp src/fenetre.h src/assistant.cpp src/assistant.h
    src/preferences.cpp src/preferences.h
    src/dialogue_moteur.cpp src/dialogue_moteur.h src/pastille_moteur.h src/pastille_couleur.h src/occupation.cpp src/occupation.h
    src/cadrage.cpp src/cadrage.h
    src/aide.cpp src/aide.h
    src/tutos_captures.cpp src/tutos_captures.h
    src/proxys.cpp src/proxys.h
    src/ondes.cpp src/ondes.h src/vignettes.cpp src/vignettes.h
    src/vumetre.cpp src/vumetre.h
    src/exportation.cpp src/exportation.h
    src/dialogue_ajout51.cpp src/dialogue_ajout51.h src/dialogue_export.cpp src/dialogue_export.h src/controle_pistes.h
    src/dialogue_texte.cpp src/dialogue_texte.h
    src/recherche_textes.cpp src/recherche_textes.h
    src/avant_apres.cpp src/avant_apres.h
    src/veille.cpp src/veille.h
    src/panneau_exports.cpp src/panneau_exports.h
    src/editeur_titre.cpp src/editeur_titre.h
    src/dialogue_bandeau.cpp src/dialogue_bandeau.h
    src/dialogue_titre_motion.cpp src/dialogue_titre_motion.h
    src/dialogue_modeles.cpp src/dialogue_modeles.h src/champs_modele.cpp src/champs_modele.h
    src/panneau_transitions.cpp src/panneau_transitions.h
    src/panneau_effets.cpp src/panneau_effets.h
    src/vignettes_panneaux.cpp src/vignettes_panneaux.h
    src/bouton_couleur.cpp src/bouton_couleur.h
    src/titre_panneau.cpp src/titre_panneau.h
    src/instance_unique.cpp src/instance_unique.h
    src/carte_proprietes.cpp src/carte_proprietes.h
    src/proprietes_clip.cpp src/proprietes_clip.h src/effets_noms.cpp src/effets_noms.h src/pile_effets.cpp src/pile_effets.h
    src/editeur_visualiseur.cpp src/editeur_visualiseur.h
    src/dialogue_sous_titres.cpp src/dialogue_sous_titres.h src/recherche_parole.cpp src/recherche_parole.h
    src/dialogue_traduction.cpp src/dialogue_traduction.h
    src/dialogue_packs.cpp src/dialogue_packs.h
    src/dialogue_infos_fichier.cpp src/dialogue_infos_fichier.h src/etiquettes.cpp src/etiquettes.h
    src/dialogue_logo.cpp src/dialogue_logo.h
    src/dialogue_montage.cpp src/dialogue_montage.h
    src/dialogue_hdr.cpp src/dialogue_hdr.h
    ressources/ressources.qrc
    ressources/pixane-video.rc
)
set_target_properties(PixaneVideo PROPERTIES OUTPUT_NAME "Pixane Video")
target_compile_definitions(PixaneVideo PRIVATE
    PIXANE_VERSION="${PROJECT_VERSION}" PIXANE_RACINE="${CMAKE_SOURCE_DIR}" NOMINMAX UNICODE _UNICODE)
if(MSVC)
    target_compile_options(PixaneVideo PRIVATE /utf-8 /W3)
endif()
# les en-têtes de MLT demandent pthread.h (PThreads4W, fourni par vcpkg)
target_include_directories(PixaneVideo PRIVATE "${PIXANE_VCPKG}/include")
target_link_libraries(PixaneVideo PRIVATE Qt6::Widgets Qt6::CorePrivate Qt6::Svg Qt6::Network Qt6::Multimedia Mlt7::mlt++ "${PIXANE_VCPKG}/lib/libz.lib" "${PIXANE_VCPKG}/lib/thorvg-1.lib" "${PIXANE_VCPKG}/lib/ebur128.lib" "${PIXANE_VCPKG}/lib/avformat.lib" "${PIXANE_VCPKG}/lib/avcodec.lib" "${PIXANE_VCPKG}/lib/avutil.lib" advapi32 dbghelp winmm pdh)

# Après compilation : mettre à côté du programme tout ce qu'il faut pour le lancer
# (MLT et ses modules, bibliothèques vcpkg, Qt).
add_custom_command(TARGET PixaneVideo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${PIXANE_MLT}/mlt-7.dll" "${PIXANE_MLT}/mlt++-7.dll" "$<TARGET_FILE_DIR:PixaneVideo>"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${PIXANE_MLT}/lib/mlt" "$<TARGET_FILE_DIR:PixaneVideo>/lib/mlt"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${PIXANE_MLT}/share/mlt" "$<TARGET_FILE_DIR:PixaneVideo>/share/mlt"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${PIXANE_VCPKG}/bin" "$<TARGET_FILE_DIR:PixaneVideo>"
    COMMAND "${PIXANE_QT}/bin/windeployqt.exe" --translations fr,en --no-system-d3d-compiler --no-opengl-sw
        --exclude-plugins ffmpegmediaplugin
        --no-compiler-runtime "$<TARGET_FILE:PixaneVideo>"
    COMMENT "Copie de MLT, des bibliothèques et de Qt à côté du programme"
    VERBATIM)

# Essai automatique du moteur de montage (sans fenêtre) : build\essai_montage.exe <vidéo de test>
add_executable(essai_montage tests/essai_montage.cpp ${PIXANE_MOTEUR} src/ondes.cpp src/ondes.h src/vignettes.cpp src/vignettes.h
    src/exportation.cpp src/exportation.h src/zoom_souris.cpp src/zoom_souris.h)
target_compile_definitions(essai_montage PRIVATE NOMINMAX UNICODE _UNICODE)
if(MSVC)
    target_compile_options(essai_montage PRIVATE /utf-8)
endif()
target_include_directories(essai_montage PRIVATE "${PIXANE_VCPKG}/include")
target_link_libraries(essai_montage PRIVATE Qt6::Gui Qt6::Widgets Qt6::Network Mlt7::mlt++ "${PIXANE_VCPKG}/lib/libz.lib" "${PIXANE_VCPKG}/lib/thorvg-1.lib" "${PIXANE_VCPKG}/lib/ebur128.lib" "${PIXANE_VCPKG}/lib/avformat.lib" "${PIXANE_VCPKG}/lib/avcodec.lib" "${PIXANE_VCPKG}/lib/avutil.lib")
add_dependencies(essai_montage pixane_export)

# Programme d'exportation, lancé par la file d'exportation dans un processus séparé (n'utilise que MLT et FFmpeg, LGPL)
# pixane-plugins.exe : recherche des plugins audio et fenêtre de réglage, dans un processus à part
add_executable(pixane_plugins WIN32 src/pixane_plugins.cpp)
set_target_properties(pixane_plugins PROPERTIES OUTPUT_NAME "pixane-plugins")
target_compile_definitions(pixane_plugins PRIVATE NOMINMAX UNICODE _UNICODE)
if(MSVC)
    target_compile_options(pixane_plugins PRIVATE /utf-8)
endif()
target_link_libraries(pixane_plugins PRIVATE Qt6::Widgets user32 gdi32)
add_executable(pixane_export src/pixane_export.cpp src/journal_bord.cpp src/journal_bord.h src/filtres_pixane.cpp src/filtres_pixane.h src/lottie_mlt.cpp src/lottie_mlt.h src/couleurs_calcul.cpp src/couleurs_calcul.h src/son_calcul.cpp src/son_calcul.h src/image_calcul.cpp src/image_calcul.h src/effets_image.cpp src/effets_image.h src/particules.cpp src/particules.h
    src/visu_dessin.cpp src/visu_dessin.h src/copie_son.cpp src/copie_son.h src/surround.cpp src/surround.h src/copie_transparente.cpp src/copie_transparente.h)
set_target_properties(pixane_export PROPERTIES OUTPUT_NAME "pixane-export")
target_compile_definitions(pixane_export PRIVATE PIXANE_VERSION="${PROJECT_VERSION}" NOMINMAX UNICODE _UNICODE)
if(MSVC)
    target_compile_options(pixane_export PRIVATE /utf-8 /W3)
endif()
target_include_directories(pixane_export PRIVATE "${PIXANE_VCPKG}/include")
target_link_libraries(pixane_export PRIVATE Mlt7::mlt++ "${PIXANE_VCPKG}/lib/libz.lib" "${PIXANE_VCPKG}/lib/thorvg-1.lib" "${PIXANE_VCPKG}/lib/ebur128.lib"
    "${PIXANE_VCPKG}/lib/avformat.lib" "${PIXANE_VCPKG}/lib/avcodec.lib" "${PIXANE_VCPKG}/lib/avutil.lib" "${PIXANE_VCPKG}/lib/swscale.lib"
    "${PIXANE_VCPKG}/lib/swresample.lib")
add_dependencies(PixaneVideo pixane_export)

# Planches d'exemples des effets Pixane : build\essai_effets.exe <vidéo ou image> <seconde> <dossier>
add_executable(essai_effets tests/essai_effets.cpp src/effets_image.cpp src/effets_image.h src/image_calcul.cpp src/image_calcul.h src/effets_noms.cpp src/effets_noms.h)
target_compile_definitions(essai_effets PRIVATE NOMINMAX UNICODE _UNICODE)
if(MSVC)
    target_compile_options(essai_effets PRIVATE /utf-8)
endif()
target_include_directories(essai_effets PRIVATE "${PIXANE_VCPKG}/include")
target_link_libraries(essai_effets PRIVATE Qt6::Gui Mlt7::mlt++)

# Essai automatique de l'exportation : build\essai_export.exe <vidéo de test> <dossier de sortie>
add_executable(essai_export tests/essai_export.cpp src/ondes.cpp src/ondes.h src/etiquettes.cpp src/etiquettes.h ${PIXANE_MOTEUR} src/exportation.cpp src/exportation.h src/volume_r128.cpp src/volume_r128.h)
target_compile_definitions(essai_export PRIVATE NOMINMAX UNICODE _UNICODE)
if(MSVC)
    target_compile_options(essai_export PRIVATE /utf-8)
endif()
target_include_directories(essai_export PRIVATE "${PIXANE_VCPKG}/include")
target_link_libraries(essai_export PRIVATE Qt6::Gui Qt6::Widgets Qt6::Network Mlt7::mlt++ "${PIXANE_VCPKG}/lib/libz.lib" "${PIXANE_VCPKG}/lib/thorvg-1.lib" "${PIXANE_VCPKG}/lib/ebur128.lib")
add_dependencies(essai_export PixaneVideo)

# Essai du 5.1 créé à partir de la stéréo : build\essai_surround.exe <dossier> [htdemucs.onnx] [vidéo]
add_executable(essai_surround tests/essai_surround.cpp)
target_compile_definitions(essai_surround PRIVATE NOMINMAX UNICODE _UNICODE)
if(MSVC)
    target_compile_options(essai_surround PRIVATE /utf-8)
endif()
target_include_directories(essai_surround PRIVATE "${PIXANE_VCPKG}/include")
target_link_libraries(essai_surround PRIVATE "${PIXANE_VCPKG}/lib/avformat.lib" "${PIXANE_VCPKG}/lib/avcodec.lib"
    "${PIXANE_VCPKG}/lib/avutil.lib" "${PIXANE_VCPKG}/lib/swresample.lib")
add_dependencies(essai_surround pixane_export)

# Essai automatique du HDR10 / HLG : build\essai_hdr.exe <dossier de sortie>
add_executable(essai_hdr tests/essai_hdr.cpp ${PIXANE_MOTEUR} src/exportation.cpp src/exportation.h)
target_compile_definitions(essai_hdr PRIVATE NOMINMAX UNICODE _UNICODE)
if(MSVC)
    target_compile_options(essai_hdr PRIVATE /utf-8)
endif()
target_include_directories(essai_hdr PRIVATE "${PIXANE_VCPKG}/include")
target_link_libraries(essai_hdr PRIVATE "${PIXANE_VCPKG}/lib/swscale.lib" Qt6::Gui Qt6::Widgets Qt6::Network Mlt7::mlt++ "${PIXANE_VCPKG}/lib/libz.lib" "${PIXANE_VCPKG}/lib/thorvg-1.lib" "${PIXANE_VCPKG}/lib/ebur128.lib" "${PIXANE_VCPKG}/lib/avformat.lib" "${PIXANE_VCPKG}/lib/avcodec.lib" "${PIXANE_VCPKG}/lib/avutil.lib")
add_dependencies(essai_hdr PixaneVideo)

# Essai de la recherche des textes, de l'avant / après, de « Plus tard » et de la durée d'exportation :
# build\essai_effacements.exe <vidéo avec des textes> <dossier de sortie>
add_executable(essai_effacements tests/essai_effacements.cpp ${PIXANE_MOTEUR} src/dialogue_texte.cpp src/dialogue_texte.h
    src/recherche_textes.cpp src/recherche_textes.h src/avant_apres.cpp src/avant_apres.h src/veille.cpp src/veille.h
    src/exportation.cpp src/exportation.h)
target_compile_definitions(essai_effacements PRIVATE NOMINMAX UNICODE _UNICODE)
if(MSVC)
    target_compile_options(essai_effacements PRIVATE /utf-8)
endif()
target_include_directories(essai_effacements PRIVATE "${PIXANE_VCPKG}/include")
target_link_libraries(essai_effacements PRIVATE Qt6::Gui Qt6::Widgets Qt6::Network Mlt7::mlt++ "${PIXANE_VCPKG}/lib/libz.lib" "${PIXANE_VCPKG}/lib/thorvg-1.lib" "${PIXANE_VCPKG}/lib/ebur128.lib")
add_dependencies(essai_effacements PixaneVideo pixane_ia)

# Essai des copies allégées (proxys) : build\essai_proxys.exe <vidéo plus haute que 1080 lignes>
add_executable(essai_proxys tests/essai_proxys.cpp ${PIXANE_MOTEUR} src/proxys.cpp src/proxys.h
    src/exportation.cpp src/exportation.h)
target_compile_definitions(essai_proxys PRIVATE NOMINMAX UNICODE _UNICODE)
if(MSVC)
    target_compile_options(essai_proxys PRIVATE /utf-8)
endif()
target_include_directories(essai_proxys PRIVATE "${PIXANE_VCPKG}/include")
target_link_libraries(essai_proxys PRIVATE Qt6::Gui Qt6::Widgets Qt6::Network Mlt7::mlt++ "${PIXANE_VCPKG}/lib/libz.lib" "${PIXANE_VCPKG}/lib/thorvg-1.lib" "${PIXANE_VCPKG}/lib/ebur128.lib")
add_dependencies(essai_proxys PixaneVideo)

# Programme d'intelligence artificielle (sous-titres automatiques), lancé dans un processus séparé.
# whisper.cpp et ggml (MIT) ; moteurs de calcul (Vulkan, processeur) chargés à la demande, à côté du programme.
add_executable(pixane_ia src/pixane_ia.cpp src/ia_ameliorer.cpp src/ia_ameliorer.h src/journal_bord.cpp src/journal_bord.h src/ia_cadrage.cpp src/ia_cadrage.h src/ia_detourage.cpp src/ia_detourage.h src/ia_separation.cpp
    src/ia_separation.h src/ia_texte.cpp src/ia_texte.h src/ia_affinage.cpp src/ia_affinage.h
    src/ia_suivi.cpp src/ia_suivi.h src/suivi_constantes.inc src/ia_flot.inc src/ia_masque_fin.inc src/ia_traduction.cpp src/ia_traduction.h)
set_target_properties(pixane_ia PROPERTIES OUTPUT_NAME "pixane-ia")
# les fichiers inclus (.inc, .h) ne relancent pas toujours la compilation avec un MSVC français : dit explicitement
file(GLOB PIXANE_IA_INCLUS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.inc" "${CMAKE_CURRENT_SOURCE_DIR}/src/ia_*.h")
set_source_files_properties(src/ia_texte.cpp src/ia_affinage.cpp src/pixane_ia.cpp PROPERTIES OBJECT_DEPENDS "${PIXANE_IA_INCLUS}")
target_compile_definitions(pixane_ia PRIVATE PIXANE_VERSION="${PROJECT_VERSION}" NOMINMAX UNICODE _UNICODE)
if(MSVC)
    target_compile_options(pixane_ia PRIVATE /utf-8 /W3)
endif()
target_include_directories(pixane_ia PRIVATE "${PIXANE_WHISPER}/include" "${PIXANE_ORT}/build/native/include"
    "${PIXANE_VCPKG}/include" "${PIXANE_VCPKG_IA}/include/opencv4" "${PIXANE_VCPKG_IA}/include")
# traduction des sous-titres : sentencepiece (Google, Apache-2.0) + protobuf-lite (BSD-3) + abseil (Apache-2.0)
file(GLOB PIXANE_ABSL_FLAGS "${PIXANE_VCPKG_IA}/lib/absl_flags_*.lib")
target_link_libraries(pixane_ia PRIVATE "${PIXANE_VCPKG_IA}/lib/sentencepiece.lib" "${PIXANE_VCPKG_IA}/lib/libprotobuf-lite.lib"
    ${PIXANE_ABSL_FLAGS} "${PIXANE_VCPKG_IA}/lib/abseil_dll.lib")
set(PIXANE_OPENCV core imgproc imgcodecs features2d calib3d flann video)
foreach(m ${PIXANE_OPENCV})
    target_link_libraries(pixane_ia PRIVATE "${PIXANE_VCPKG_IA}/lib/opencv_${m}4.lib")
    list(APPEND PIXANE_OPENCV_DLL "${PIXANE_VCPKG_IA}/bin/opencv_${m}4.dll")
endforeach()
target_link_libraries(pixane_ia PRIVATE "${PIXANE_WHISPER}/lib/whisper.lib" "${PIXANE_WHISPER}/lib/ggml.lib"
    "${PIXANE_WHISPER}/lib/ggml-base.lib" "${PIXANE_ORT}/runtimes/win-x64/native/onnxruntime.lib"
    "${PIXANE_VCPKG}/lib/avformat.lib" "${PIXANE_VCPKG}/lib/avcodec.lib" "${PIXANE_VCPKG}/lib/avutil.lib"
    "${PIXANE_VCPKG}/lib/swscale.lib" "${PIXANE_VCPKG}/lib/libz.lib" "${PIXANE_VCPKG}/lib/thorvg-1.lib" "${PIXANE_VCPKG}/lib/libpng16.lib" dxgi)
add_custom_command(TARGET pixane_ia POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${PIXANE_WHISPER}/bin" "$<TARGET_FILE_DIR:pixane_ia>"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${PIXANE_ORT}/runtimes/win-x64/native/onnxruntime.dll"
        "${PIXANE_ORT}/runtimes/win-x64/native/onnxruntime_providers_shared.dll"
        "${PIXANE_DML}/bin/x64-win/DirectML.dll" ${PIXANE_OPENCV_DLL} "${PIXANE_VCPKG_IA}/bin/jpeg62.dll"
        "${PIXANE_VCPKG_IA}/bin/libprotobuf-lite.dll" "${PIXANE_VCPKG_IA}/bin/abseil_dll.dll"
        "$<TARGET_FILE_DIR:pixane_ia>"
    COMMENT "Copie de whisper.cpp et de ses moteurs de calcul à côté du programme"
    VERBATIM)
add_dependencies(PixaneVideo pixane_ia)

# Le même moteur, allégé, pour Pixane Motion (build\moteur-motion, repris par son installateur) : détourer et enlever un
# élément seulement ; ni whisper.cpp ni traduction.
add_executable(pixane_ia_motion src/pixane_ia.cpp src/journal_bord.cpp src/journal_bord.h src/ia_texte.cpp src/ia_texte.h
    src/ia_affinage.cpp src/ia_affinage.h src/ia_suivi.cpp src/ia_suivi.h)
set_target_properties(pixane_ia_motion PROPERTIES OUTPUT_NAME "pixane-ia" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/moteur-motion")
target_compile_definitions(pixane_ia_motion PRIVATE PIXANE_IA_LEGER PIXANE_VERSION="${PROJECT_VERSION}" NOMINMAX UNICODE _UNICODE)
if(MSVC)
    target_compile_options(pixane_ia_motion PRIVATE /utf-8 /W3)
endif()
target_include_directories(pixane_ia_motion PRIVATE "${PIXANE_ORT}/build/native/include" "${PIXANE_VCPKG}/include"
    "${PIXANE_VCPKG_IA}/include/opencv4" "${PIXANE_VCPKG_IA}/include")
foreach(m ${PIXANE_OPENCV})
    target_link_libraries(pixane_ia_motion PRIVATE "${PIXANE_VCPKG_IA}/lib/opencv_${m}4.lib")
endforeach()
target_link_libraries(pixane_ia_motion PRIVATE "${PIXANE_ORT}/runtimes/win-x64/native/onnxruntime.lib"
    "${PIXANE_VCPKG}/lib/avformat.lib" "${PIXANE_VCPKG}/lib/avcodec.lib" "${PIXANE_VCPKG}/lib/avutil.lib"
    "${PIXANE_VCPKG}/lib/swscale.lib" "${PIXANE_VCPKG}/lib/libz.lib" "${PIXANE_VCPKG}/lib/libpng16.lib" dxgi)
add_custom_command(TARGET pixane_ia_motion POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${PIXANE_ORT}/runtimes/win-x64/native/onnxruntime.dll"
        "${PIXANE_ORT}/runtimes/win-x64/native/onnxruntime_providers_shared.dll" "${PIXANE_DML}/bin/x64-win/DirectML.dll"
        ${PIXANE_OPENCV_DLL} "${PIXANE_VCPKG_IA}/bin/jpeg62.dll" "$<TARGET_FILE_DIR:pixane_ia_motion>"
    VERBATIM)

# Capture de l'écran et de la webcam (pixane-capture.exe) : FFmpeg LGPL (avdevice : gdigrab, DirectShow).
add_executable(pixane_capture src/pixane_capture.cpp)
set_target_properties(pixane_capture PROPERTIES OUTPUT_NAME "pixane-capture")
target_compile_definitions(pixane_capture PRIVATE NOMINMAX UNICODE _UNICODE)
if(MSVC)
    target_compile_options(pixane_capture PRIVATE /utf-8 /W3)
endif()
target_include_directories(pixane_capture PRIVATE "${PIXANE_VCPKG}/include")
target_link_libraries(pixane_capture PRIVATE "${PIXANE_VCPKG}/lib/avdevice.lib" "${PIXANE_VCPKG}/lib/avformat.lib"
    "${PIXANE_VCPKG}/lib/avcodec.lib" "${PIXANE_VCPKG}/lib/avutil.lib" "${PIXANE_VCPKG}/lib/swscale.lib"
    "${PIXANE_VCPKG}/lib/swresample.lib")
add_dependencies(PixaneVideo pixane_capture)

# Relais du pilotage par un assistant IA (MCP par l'entrée / la sortie standard -> Pixane Video sur 127.0.0.1)
add_executable(essai_journal tests/essai_journal.cpp src/journal_bord.cpp src/journal_bord.h) # essais du journal de fonctionnement
add_executable(essai_polices tests/essai_polices.cpp src/installation_polices.cpp src/installation_polices.h src/polices_chaud.cpp src/polices_chaud.h)
target_link_libraries(essai_polices PRIVATE Qt6::Widgets Qt6::CorePrivate user32 gdi32 advapi32)
add_executable(essai_traduction tests/essai_traduction.cpp tests/essai_traduction.qrc src/langue.cpp src/classeur_traduction.cpp src/aidants.cpp) # langues traduites par les utilisateurs
target_link_libraries(essai_traduction PRIVATE Qt6::Core Qt6::CorePrivate)
target_compile_options(essai_traduction PRIVATE /utf-8)
add_executable(pixane_mcp src/pixane_mcp.cpp)
set_target_properties(pixane_mcp PROPERTIES OUTPUT_NAME "pixane-mcp")
target_compile_definitions(pixane_mcp PRIVATE NOMINMAX UNICODE _UNICODE)
if(MSVC)
    target_compile_options(pixane_mcp PRIVATE /utf-8 /W3)
endif()
target_link_libraries(pixane_mcp PRIVATE Qt6::Core Qt6::Network)
add_dependencies(PixaneVideo pixane_mcp)

# Essai des plugins OpenFX : build\essai_ofx.exe [image] [dossier de sortie]
add_executable(essai_plugins tests/essai_plugins.cpp) # essai de l'hôte des plugins audio
add_executable(essai_ofx tests/essai_ofx.cpp src/effets_image.cpp src/effets_image.h src/image_calcul.cpp src/image_calcul.h)
target_compile_definitions(essai_ofx PRIVATE NOMINMAX UNICODE _UNICODE)
if(MSVC)
    target_compile_options(essai_ofx PRIVATE /utf-8)
endif()
target_include_directories(essai_ofx PRIVATE "${PIXANE_VCPKG}/include")
target_link_libraries(essai_ofx PRIVATE Qt6::Gui)

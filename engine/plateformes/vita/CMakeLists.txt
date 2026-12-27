# Version PS Vita, produit sm2vita.vpk. Il faut VitaSDK ($VITASDK) avec vitaGL, vitaShaRK, SceShaccCgExt, mathneon et taihen.
#   cmake -S engine/plateformes/vita -B build/vita && cmake --build build/vita
cmake_minimum_required(VERSION 3.16)
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "outils Vita")
endif()
project(sm2vita CXX)
include("${VITASDK}/share/vita.cmake" REQUIRED)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_EXTENSIONS ON)
set(E ${CMAKE_CURRENT_SOURCE_DIR}/../..)
file(GLOB COEUR ${E}/core/*.cpp)
add_executable(sm2vita main.cpp film.cpp ${COEUR} ${E}/plateformes/commun/rendu.cpp ${E}/plateformes/commun/texte.cpp ${E}/plateformes/commun/carte_rendu.cpp
  ${E}/plateformes/commun/ecrans_rendu.cpp ${E}/plateformes/commun/menus.cpp)
target_compile_options(sm2vita PRIVATE -O2 -fno-math-errno -fno-trapping-math -ftree-vectorize -Wall -Wextra -ffunction-sections -fdata-sections -mcpu=cortex-a9 -mfpu=neon -fno-strict-aliasing)
# Sans les fonctions inutiles, le programme est plus petit. Si vita-elf-create dit « segment 1 overlaps », la fin du code tombe
# juste avant une limite de 64 Ko : changer un peu la taille du programme suffit.
target_link_options(sm2vita PRIVATE -Wl,-q -Wl,--gc-sections)
target_link_libraries(sm2vita vitaGL vitashark SceShaccCgExt SceShaccCg_stub mathneon taihen_stub
  SceGxm_stub SceDisplay_stub SceAudio_stub SceAvPlayer_stub SceSysmodule_stub SceCtrl_stub SceTouch_stub ScePower_stub SceAppMgr_stub SceAppUtil_stub SceCommonDialog_stub
  -Wl,--whole-archive pthread -Wl,--no-whole-archive
  SceKernelDmacMgr_stub SceKernelThreadMgr_stub SceLibKernel_stub SceSysmem_stub SceProcessmgr_stub m stdc++)
# La bibliothèque pthread en entier : sans elle, std::mutex, les compteurs de shared_ptr et les exceptions se croient seuls au monde et ne
# protègent plus rien (les fils du jeu sont ceux de la console). C'était le cas jusqu'à la 00.26.
set(VITA_MKSFOEX_FLAGS "${VITA_MKSFOEX_FLAGS} -d ATTRIBUTE2=12")
vita_create_self(eboot.bin sm2vita UNSAFE)
vita_create_vpk(sm2vita.vpk SMDV00001 eboot.bin VERSION 01.02 NAME "SM2 Vita"
  FILE sce_sys/icon0.png sce_sys/icon0.png
  FILE sce_sys/livearea/contents/bg.png sce_sys/livearea/contents/bg.png
  FILE sce_sys/livearea/contents/startup.png sce_sys/livearea/contents/startup.png
  FILE sce_sys/livearea/contents/template.xml sce_sys/livearea/contents/template.xml)
# Calcul pur, appelé des milliers de fois par image.
set_source_files_properties(${E}/core/personnage.cpp ${E}/core/masque.cpp ${E}/core/collision.cpp PROPERTIES COMPILE_OPTIONS "-O3")

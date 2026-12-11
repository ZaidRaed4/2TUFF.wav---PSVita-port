include("${VITASDK}/share/vita.cmake" REQUIRED)

set(VITA_APP_NAME "2TUFF.wav")
set(VITA_TITLEID  "TUFF00002")
set(VITA_VERSION  "04.22")

add_executable(tuffwav
  ${APP_SOURCES}
  main.c
  plat_vita.c
  gfx_vita.c
  audio_vita.c
  cover_vita.c
)

target_include_directories(tuffwav PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_compile_options(tuffwav PRIVATE -O2 -Wall -Wextra -Wno-format-truncation -fno-strict-aliasing)

target_link_libraries(tuffwav PRIVATE
  vita2d
  SceDisplay_stub
  SceGxm_stub
  SceSysmodule_stub
  SceCtrl_stub
  SceAudio_stub
  SceAudiodec_stub_weak
  ScePgf_stub
  ScePvf_stub
  SceCommonDialog_stub
  SceAppUtil_stub
  SceAppMgr_stub
  freetype
  jpeg
  png
  z
  m
  c
)

vita_create_self(eboot.bin tuffwav UNSAFE)

vita_create_vpk(2tuff-wav.vpk ${VITA_TITLEID} eboot.bin
  VERSION ${VITA_VERSION}
  NAME ${VITA_APP_NAME}
  FILE
    ${CMAKE_CURRENT_SOURCE_DIR}/sce_sys/icon0.png sce_sys/icon0.png
    ${CMAKE_CURRENT_SOURCE_DIR}/sce_sys/pic0.png sce_sys/pic0.png
    ${CMAKE_CURRENT_SOURCE_DIR}/sce_sys/livearea/contents/bg0.png sce_sys/livearea/contents/bg0.png
    ${CMAKE_CURRENT_SOURCE_DIR}/sce_sys/livearea/contents/startup.png sce_sys/livearea/contents/startup.png
    ${CMAKE_CURRENT_SOURCE_DIR}/sce_sys/livearea/contents/template.xml sce_sys/livearea/contents/template.xml
    ${CMAKE_SOURCE_DIR}/licenses/IBM-Plex-Mono-OFL.txt licenses/IBM-Plex-Mono-OFL.txt
    ${CMAKE_SOURCE_DIR}/licenses/Pixelify-Sans-OFL.txt licenses/Pixelify-Sans-OFL.txt
)

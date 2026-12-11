find_package(Threads REQUIRED)

add_executable(tuffwav-headless
  ${APP_SOURCES}
  main.c
  plat_posix.c
  gfx_soft.c
  audio_null.c
  cover_stb.c
)

target_include_directories(tuffwav-headless PRIVATE
  ${CMAKE_SOURCE_DIR}/src
  ${CMAKE_CURRENT_SOURCE_DIR}
)
target_include_directories(tuffwav-headless SYSTEM PRIVATE
  ${CMAKE_SOURCE_DIR}/third_party/stb
)

target_compile_options(tuffwav-headless PRIVATE -g -O1 -Wall -Wextra -Wno-format-truncation
  -fno-strict-aliasing -fsanitize=address,undefined)
target_link_options(tuffwav-headless PRIVATE -fsanitize=address,undefined)
target_link_libraries(tuffwav-headless PRIVATE Threads::Threads m)

add_executable(mp3stream-check mp3stream_check.c ${CMAKE_SOURCE_DIR}/src/mp3stream.c plat_posix.c)
target_include_directories(mp3stream-check PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_compile_options(mp3stream-check PRIVATE -g -O1 -Wall -Wextra -fsanitize=address,undefined)
target_link_options(mp3stream-check PRIVATE -fsanitize=address,undefined)
target_link_libraries(mp3stream-check PRIVATE Threads::Threads)

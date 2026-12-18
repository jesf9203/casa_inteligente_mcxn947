# Unit tests en el PC (gcc del host, sin la placa) con Unity + CTest.
#
#   cmake -S tests -B build/tests -G Ninja
#   cmake --build build/tests
#   ctest --test-dir build/tests --output-on-failure
#
# Con sanitizers (CI Linux; MinGW no trae ASan):
#   cmake -S tests -B build/tests -G Ninja -DTESTS_SANITIZE=ON
#
# Solo se compila la lógica pura: src/app/*.c y src/lib/*.c, con include src/.
# Nunca src/drv, board ni sdk: un #include "fsl_..." en la lógica no compila
# aquí, y así la separación queda garantizada (NFR-001-5).
#
# Los tests se nombran test_REQ_001_<nn>_<descripcion> cuando verifican un
# criterio de un REQ (scripts/check_req_tags.sh, REQ-001-12) y
# test_NFR_001_<n>_<descripcion> cuando verifican un NFR.
cmake_minimum_required(VERSION 3.20)
project(casa_inteligente_tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)          # -std=c11 (DES-001, Unit tests)

option(TESTS_SANITIZE "Compila los tests con AddressSanitizer y UBSan" OFF)

# Unity fijado por versión y SHA-256 del tarball (NFR-001-8): el tag de git es
# mutable, el hash no. Para actualizarlo: descargar el tarball nuevo,
# calcular su SHA-256 y cambiar ambas líneas en el mismo PR.
include(FetchContent)
FetchContent_Declare(unity
  URL      https://github.com/ThrowTheSwitch/Unity/archive/refs/tags/v2.6.0.tar.gz
  URL_HASH SHA256=aa4c9fb1ae5fc5242f914c65f3557e817e40cb37f04a31e5ff76d1ab89dbf674
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(unity)

set(APP_SRC ${CMAKE_CURRENT_SOURCE_DIR}/../src)

set(TEST_SANITIZE_FLAGS -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)

enable_testing()

# add_unit_test(<nombre> <fuentes...>): un ejecutable Unity por módulo.
function(add_unit_test name)
  add_executable(${name} ${ARGN})
  target_include_directories(${name} PRIVATE ${APP_SRC})
  target_link_libraries(${name} PRIVATE unity)
  target_compile_options(${name} PRIVATE -Wall -Wextra -Werror)
  if(TESTS_SANITIZE)
    target_compile_options(${name} PRIVATE ${TEST_SANITIZE_FLAGS})
    target_link_options(${name} PRIVATE ${TEST_SANITIZE_FLAGS})
  endif()
  add_test(NAME ${name} COMMAND ${name})
endfunction()

# H1: búfer circular y secuencia de arranque.
add_unit_test(test_byte_ring test_byte_ring.c ${APP_SRC}/lib/byte_ring.c)
# test_rooms cubre rooms y boot_sequence; en H1 solo existe boot_sequence.
add_unit_test(test_rooms     test_rooms.c     ${APP_SRC}/app/boot_sequence.c)

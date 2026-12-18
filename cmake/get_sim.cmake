# Descarga el simulador (MCXN947_Visual_SIM) en la versión fijada en sim.json y lo
# deja en build/sim. Si esa versión ya está, no hace nada. Uso, desde cualquier sitio:
#   cmake -P cmake/get_sim.cmake
cmake_minimum_required(VERSION 3.20)

get_filename_component(ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(SIM "${ROOT}/build/sim")

file(READ "${ROOT}/sim.json" CFG)
string(JSON REPO    GET "${CFG}" repo)
string(JSON VERSION GET "${CFG}" version)
string(JSON SHA256  GET "${CFG}" sha256)

# El sello se escribe al final: una descarga a medias se repite.
set(STAMP "${SIM}/.sha256")
if(EXISTS "${STAMP}")
  file(READ "${STAMP}" CURRENT)
  if(CURRENT STREQUAL SHA256)
    message(STATUS "Simulador v${VERSION}: ya está en build/sim")
    return()
  endif()
endif()

set(NAME "mcxn947-visual-sim-v${VERSION}")
set(URL "https://github.com/${REPO}/releases/download/v${VERSION}/${NAME}.tar.gz")
set(TMP "${ROOT}/build/sim-download")
file(REMOVE_RECURSE "${SIM}" "${TMP}")
file(MAKE_DIRECTORY "${TMP}")

message(STATUS "Simulador v${VERSION}: descargando ${URL}")
file(DOWNLOAD "${URL}" "${TMP}/sim.tar.gz" STATUS RESULT TLS_VERIFY ON)
list(GET RESULT 0 CODE)
if(NOT CODE EQUAL 0)
  message(FATAL_ERROR "No se pudo descargar el simulador: ${RESULT}")
endif()
file(SHA256 "${TMP}/sim.tar.gz" ACTUAL)
if(NOT ACTUAL STREQUAL SHA256)
  message(FATAL_ERROR "El SHA-256 no coincide con sim.json:\n  esperado ${SHA256}\n  obtenido ${ACTUAL}")
endif()

file(ARCHIVE_EXTRACT INPUT "${TMP}/sim.tar.gz" DESTINATION "${TMP}")
file(RENAME "${TMP}/${NAME}" "${SIM}")
file(REMOVE_RECURSE "${TMP}")
file(WRITE "${STAMP}" "${SHA256}")
message(STATUS "Simulador v${VERSION}: listo en build/sim")

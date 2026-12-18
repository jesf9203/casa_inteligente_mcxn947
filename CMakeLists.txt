cmake_minimum_required(VERSION 3.27)

if(NOT CMAKE_TOOLCHAIN_FILE)
  set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/cmake/arm-none-eabi.cmake")
endif()

# ---------------------------------------------------------------------------
# Versión (archivo VERSION: semver, p. ej. 1.2.3 o 1.3.0-dev.2)
# ---------------------------------------------------------------------------
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" FW_VERSION LIMIT_COUNT 1)
string(STRIP "${FW_VERSION}" FW_VERSION)
if(NOT FW_VERSION MATCHES "^([0-9]+)\\.([0-9]+)\\.([0-9]+)(-[0-9A-Za-z.-]+)?$")
  message(FATAL_ERROR "VERSION no es semver válido: '${FW_VERSION}'")
endif()
set(FW_VERSION_MAJOR ${CMAKE_MATCH_1})
set(FW_VERSION_MINOR ${CMAKE_MATCH_2})
set(FW_VERSION_PATCH ${CMAKE_MATCH_3})
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS VERSION)

# El nombre del proyecto es el FW_NAME del banner ("casa_inteligente v...").
project(casa_inteligente
  VERSION ${FW_VERSION_MAJOR}.${FW_VERSION_MINOR}.${FW_VERSION_PATCH}
  LANGUAGES C ASM)
message(STATUS "Firmware ${PROJECT_NAME} v${FW_VERSION}")

configure_file(cmake/version.h.in ${CMAKE_CURRENT_BINARY_DIR}/generated/version_generated.h @ONLY)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)   # gnu11: los headers CMSIS usan __asm y atributos de GCC
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug)
endif()

# La optimización y NDEBUG los fija mcu_options; se anulan los valores por
# defecto de CMake (p. ej. "-O3 -DNDEBUG" en Release) para no duplicarlos.
foreach(lang C ASM)
  foreach(cfg DEBUG RELEASE MINSIZEREL RELWITHDEBINFO)
    set(CMAKE_${lang}_FLAGS_${cfg} "")
  endforeach()
endforeach()

set(SDK ${CMAKE_CURRENT_SOURCE_DIR}/sdk)
set(LINKER_SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/linker/MCXN947_cm33_core0_flash.ld)

# Presupuesto de memoria (NFR-001-6), lo aplica cmake/check_size.cmake.
set(FW_FLASH_MAX 32768)
set(FW_RAM_MAX   8192)

# ---------------------------------------------------------------------------
# Opciones comunes del MCU (Cortex-M33 con FPU de precisión simple)
# ---------------------------------------------------------------------------
add_library(mcu_options INTERFACE)

set(CPU_FLAGS -mcpu=cortex-m33 -mthumb -mfpu=fpv5-sp-d16 -mfloat-abi=hard)

target_compile_definitions(mcu_options INTERFACE
  CPU_MCXN947VDF_cm33_core0
  $<$<CONFIG:Release,MinSizeRel>:NDEBUG>
)
# SYSTEM: los headers de terceros no deben disparar los warnings estrictos
# (-Wundef, -Wshadow...) que se aplican al código propio.
target_include_directories(mcu_options SYSTEM INTERFACE
  ${SDK}/CMSIS/Include
  ${SDK}/device
  ${SDK}/device/periph
  ${SDK}/drivers
)
target_compile_options(mcu_options INTERFACE
  ${CPU_FLAGS}
  -ffunction-sections
  -fdata-sections
  -fno-common
  -ffreestanding
  -fno-builtin
  $<$<CONFIG:Debug>:-O0 -g3>
  $<$<CONFIG:Release>:-O2 -g>
  $<$<CONFIG:MinSizeRel>:-Os -g>
)

# ---------------------------------------------------------------------------
# SDK de NXP (código de terceros: -Wall -Wextra sin -Werror; no se modifica)
# ---------------------------------------------------------------------------
add_library(mcux_sdk STATIC
  ${SDK}/device/system_MCXN947_cm33_core0.c
  ${SDK}/device/fsl_clock.c
  ${SDK}/device/fsl_reset.c
  ${SDK}/drivers/fsl_common.c
  ${SDK}/drivers/fsl_common_arm.c
  ${SDK}/drivers/fsl_gpio.c
  ${SDK}/drivers/fsl_lpflexcomm.c
  ${SDK}/drivers/fsl_lpuart.c
)
target_link_libraries(mcux_sdk PUBLIC mcu_options)
target_compile_options(mcux_sdk PRIVATE -Wall -Wextra)
# Warnings conocidos del código NXP (no se modifica; ver README, RK-4):
#  - fsl_clock.c: "static" después del tipo en tablas constantes y un parámetro
#    sin usar en una función de reloj.
#  - fsl_lpuart.c: parámetros sin usar en funciones de IRQ y de handle.
set_source_files_properties(${SDK}/device/fsl_clock.c PROPERTIES
  COMPILE_OPTIONS "-Wno-old-style-declaration;-Wno-unused-parameter")
set_source_files_properties(${SDK}/drivers/fsl_lpuart.c PROPERTIES
  COMPILE_OPTIONS "-Wno-unused-parameter")

# ---------------------------------------------------------------------------
# Fuentes propias del firmware
# ---------------------------------------------------------------------------
file(GLOB FW_DRV_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/drv/*.c)
file(GLOB FW_LIB_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/*.c)
file(GLOB FW_APP_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/app/*.c)

set(FW_SOURCES
  src/main.c
  src/fault.c
  src/version.c
  ${FW_DRV_SOURCES}
  ${FW_LIB_SOURCES}
  ${FW_APP_SOURCES}
  board/board.c
  startup/startup_mcxn947.c
)

# casa_executable(<target> <tick_ms>): un .elf del firmware con el periodo de
# la ventana HOUSE_TICK_MS = <tick_ms> ms, más .hex/.bin, tamaño y control
# del presupuesto de memoria.
function(casa_executable target tick_ms)
  add_executable(${target} ${FW_SOURCES})

  target_compile_definitions(${target} PRIVATE HOUSE_TICK_MS=${tick_ms}U)
  target_include_directories(${target} PRIVATE
    src
    board
    startup
    ${CMAKE_CURRENT_BINARY_DIR}/generated
  )
  target_link_libraries(${target} PRIVATE mcux_sdk)
  target_compile_options(${target} PRIVATE
    -Wall
    -Wextra
    -Wshadow
    -Wundef
    -Wdouble-promotion
    -Werror=implicit-function-declaration
    -Werror
  )

  target_link_options(${target} PRIVATE
    ${CPU_FLAGS}
    -T${LINKER_SCRIPT}
    --specs=nano.specs
    -Wl,--gc-sections
    -Wl,--print-memory-usage
    -Wl,-Map=${target}.map
    -Wl,--no-warn-rwx-segments
    -Wl,--defsym=__heap_size__=0
    -Wl,--defsym=__stack_size__=0x800
    -Wl,--undefined=g_fw_version   # conservar la cadena de versión pese a --gc-sections
  )

  set_target_properties(${target} PROPERTIES
    SUFFIX ".elf"
    LINK_DEPENDS ${LINKER_SCRIPT}
  )

  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O ihex   $<TARGET_FILE:${target}> ${target}.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${target}> ${target}.bin
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${target}>
    COMMAND ${CMAKE_COMMAND}
            -DELF=$<TARGET_FILE:${target}>
            -DSIZE=${CMAKE_SIZE}
            -DFLASH_MAX=${FW_FLASH_MAX}
            -DRAM_MAX=${FW_RAM_MAX}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/check_size.cmake
    COMMENT "Generando ${target}.hex / .bin y comprobando el tamaño"
    VERBATIM
  )
endfunction()

# Firmware real (el que se flashea y se publica).
casa_executable(casa_inteligente 1000)
# Misma fuente con ventana de 3 s (HOUSE_TICK_MS = 100): solo para Renode,
# no se publica en releases (ADR-03).
casa_executable(casa_inteligente_fast 100)

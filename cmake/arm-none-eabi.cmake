# Toolchain GNU Arm Embedded (arm-none-eabi) para Cortex-M33.
#
# Busca el compilador en este orden:
#   1. Variable de entorno ARM_GCC_PATH (carpeta "bin" del toolchain)
#   2. El toolchain que instala la extensión MCUXpresso for VS Code
#   3. El PATH

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

if(CMAKE_HOST_WIN32)
  set(EXE_SUFFIX ".exe")
else()
  set(EXE_SUFFIX "")
endif()

find_program(ARM_GCC arm-none-eabi-gcc${EXE_SUFFIX}
  HINTS
    "$ENV{ARM_GCC_PATH}"
    "$ENV{USERPROFILE}/.mcuxpressotools/arm-gnu-toolchain-14.2.rel1-mingw-w64-x86_64-arm-none-eabi/bin"
  REQUIRED)
get_filename_component(ARM_GCC_BIN "${ARM_GCC}" DIRECTORY)

set(CMAKE_C_COMPILER   "${ARM_GCC_BIN}/arm-none-eabi-gcc${EXE_SUFFIX}")
set(CMAKE_ASM_COMPILER "${ARM_GCC_BIN}/arm-none-eabi-gcc${EXE_SUFFIX}")
set(CMAKE_CXX_COMPILER "${ARM_GCC_BIN}/arm-none-eabi-g++${EXE_SUFFIX}")
set(CMAKE_OBJCOPY      "${ARM_GCC_BIN}/arm-none-eabi-objcopy${EXE_SUFFIX}" CACHE FILEPATH "")
set(CMAKE_SIZE         "${ARM_GCC_BIN}/arm-none-eabi-size${EXE_SUFFIX}" CACHE FILEPATH "")
set(CMAKE_GDB          "${ARM_GCC_BIN}/arm-none-eabi-gdb${EXE_SUFFIX}" CACHE FILEPATH "")

# Sin sistema operativo: probar el compilador generando una librería, no un ejecutable.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)

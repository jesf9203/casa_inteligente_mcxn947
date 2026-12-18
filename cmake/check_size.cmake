# Comprueba el presupuesto de memoria de NFR-001-6 sobre un .elf ya enlazado.
#
# Uso (POST_BUILD):
#   cmake -DELF=<archivo.elf> -DSIZE=<arm-none-eabi-size>
#         -DFLASH_MAX=<bytes> -DRAM_MAX=<bytes> -P cmake/check_size.cmake
#
# Flash = secciones cargadas en FLASH (.isr_vector, .text, .ARM.*, *_array) más
#         la imagen de .data (su LMA está en flash).
# RAM estática = .data + .bss.
# Se usa "size -A" (por sección) y no el formato Berkeley, porque este último
# suma .heap y .stack (NOLOAD) a "bss" y la RAM estática saldría inflada.

foreach(var ELF SIZE FLASH_MAX RAM_MAX)
  if(NOT DEFINED ${var} OR "${${var}}" STREQUAL "")
    message(FATAL_ERROR "check_size: falta -D${var}=...")
  endif()
endforeach()

execute_process(
  COMMAND "${SIZE}" -A "${ELF}"
  OUTPUT_VARIABLE size_out
  ERROR_VARIABLE size_err
  RESULT_VARIABLE size_rc)
if(NOT size_rc EQUAL 0)
  message(FATAL_ERROR "check_size: '${SIZE} -A ${ELF}' falló (${size_rc}): ${size_err}")
endif()

set(flash_bytes 0)
set(data_bytes 0)
set(bss_bytes 0)
set(found_text FALSE)

string(REPLACE "\n" ";" size_lines "${size_out}")
foreach(line IN LISTS size_lines)
  if(line MATCHES "^(\\.[A-Za-z0-9_.]+)[ \t]+([0-9]+)[ \t]+([0-9]+)")
    set(name "${CMAKE_MATCH_1}")
    set(bytes "${CMAKE_MATCH_2}")
    if(name MATCHES "^\\.(isr_vector|text|ARM\\.extab|ARM\\.exidx|preinit_array|init_array|fini_array)$")
      math(EXPR flash_bytes "${flash_bytes} + ${bytes}")
      if(name STREQUAL ".text")
        set(found_text TRUE)
      endif()
    elseif(name STREQUAL ".data")
      math(EXPR flash_bytes "${flash_bytes} + ${bytes}")
      math(EXPR data_bytes "${data_bytes} + ${bytes}")
    elseif(name STREQUAL ".bss")
      math(EXPR bss_bytes "${bss_bytes} + ${bytes}")
    endif()
  endif()
endforeach()

if(NOT found_text)
  message(FATAL_ERROR "check_size: no se encontró la sección .text en la salida de size:\n${size_out}")
endif()

math(EXPR ram_bytes "${data_bytes} + ${bss_bytes}")
get_filename_component(elf_name "${ELF}" NAME)

message(STATUS "check_size ${elf_name}: flash ${flash_bytes} / ${FLASH_MAX} B, "
               "RAM estática ${ram_bytes} / ${RAM_MAX} B (.data ${data_bytes} + .bss ${bss_bytes})")

set(failed FALSE)
if(flash_bytes GREATER FLASH_MAX)
  message(SEND_ERROR "check_size ${elf_name}: flash ${flash_bytes} B supera el máximo de ${FLASH_MAX} B (NFR-001-6)")
  set(failed TRUE)
endif()
if(ram_bytes GREATER RAM_MAX)
  message(SEND_ERROR "check_size ${elf_name}: RAM estática ${ram_bytes} B supera el máximo de ${RAM_MAX} B (NFR-001-6)")
  set(failed TRUE)
endif()
if(failed)
  message(FATAL_ERROR "check_size: presupuesto de memoria excedido")
endif()

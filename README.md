# casa_inteligente_mcxn947

Firmware bare-metal (superloop, sin RTOS) para la FRDM-MCXN947 que simula una casa
inteligente: el operador indica por la consola UART (VCOM, 115200 8N1) en qué habitación
hay ocupación y la placa enciende el LED correspondiente (rojo cocina, azul sala, verde
comedor), cuenta 30 segundos por consola y, durante esa ventana, solo acepta `free`.

## Estado

En desarrollo: hito H1 (plataforma, build y firmware "hola": secuencia de arranque R→G→B,
banner `casa_inteligente v<versión>` y `ready` por la VCOM).

## Compilar

Requisitos: `arm-none-eabi-gcc` 14.2 (el toolchain file lo busca en `ARM_GCC_PATH`, en
`%USERPROFILE%\.mcuxpressotools\arm-gnu-toolchain-14.2.rel1-mingw-w64-x86_64-arm-none-eabi\bin`
o en el `PATH`), CMake >= 3.27 y Ninja.

```sh
cmake --preset debug   && cmake --build --preset debug     # build/debug
cmake --preset release && cmake --build --preset release   # build/release
```

Cada build genera dos firmwares a partir de las mismas fuentes:

| Archivo | `HOUSE_TICK_MS` | Uso |
|---|---|---|
| `casa_inteligente.elf` (+ `.hex`, `.bin`, `.map`) | 1000 | el que se flashea y se publica |
| `casa_inteligente_fast.elf` | 100 (ventana de 3 s) | solo tests de Renode; no se publica |

Al final de cada enlace, `cmake/check_size.cmake` comprueba el presupuesto de NFR-001-6
(flash <= 32 KB, RAM estática `.data` + `.bss` <= 8 KB) y el build falla si se supera.

El código propio compila con `-Wall -Wextra -Wshadow -Wundef -Wdouble-promotion -Werror`. El
código de NXP se compila con `-Wall -Wextra` sin modificarlo; sus warnings conocidos se
suprimen por archivo en `CMakeLists.txt`:

| Archivo NXP | Supresión | Motivo |
|---|---|---|
| `sdk/device/fsl_clock.c` | `-Wno-old-style-declaration`, `-Wno-unused-parameter` | `static` después del tipo en tablas constantes; parámetro sin usar |
| `sdk/drivers/fsl_lpuart.c` | `-Wno-unused-parameter` | parámetros sin usar en funciones de IRQ/handle |

## Plataforma (sdk/, startup/, linker/, board/)

El repo incluye su propia copia de todo lo necesario para correr en la FRDM-MCXN947 (core 0)
y no depende de ningún otro directorio en tiempo de build (REQ-001-11, NFR-001-8). Los
archivos de NXP conservan su cabecera de licencia (BSD-3-Clause en `sdk/LICENSE.BSD-3`;
CMSIS bajo Apache-2.0 en `sdk/CMSIS/LICENSE`).

### Versión del SDK MCUXpresso de origen

Los archivos de `sdk/` proceden de la rama "next generation" del SDK de NXP
(**mcux-sdk-ng**, el mismo árbol que distribuye el módulo `hal_nxp` de Zephyr) y no de un
paquete de release clásico:

- Todos los archivos de `sdk/device/` (incluidos los 78 `periph/PERI_*.h`) y de
  `sdk/drivers/` salvo `fsl_lpuart.{c,h}` son idénticos (salvo fin de línea) a
  `mcux/mcux-sdk-ng` de **hal_nxp @ 76ba66a66** (2026-12-07).
- `fsl_lpuart.{c,h}` (variante LP_FLEXCOMM, driver 2.3.5) es una revisión posterior: hal_nxp
  @ 76ba66a66 y el paquete MCUXpresso SDK **26.09.00** para FRDM-MCXN947 traen la 2.3.4.
- Frente al paquete **MCUXpresso SDK 26.09.00** (FRDM-MCXN947), los headers del dispositivo
  coinciden salvo `MCXN947_cm33_core0_features.h` (build b260908 aquí, b260804 en 26.09.00) y
  algunos drivers son más nuevos (`fsl_common` 2.6.8 frente a 2.6.6, `fsl_gpio` 2.9.0 frente
  a 2.8.6).

En resumen: SDK MCUXpresso **posterior a 26.09.00** (mcux-sdk-ng, finales de 2026), sin un
número de release único. Todos los archivos se copiaron de una única fuente (la plataforma
del proyecto bare-metal de referencia para esta placa, commit `121de47`), así que forman un
conjunto coherente. Si en el futuro hace falta otro driver, debe salir de la misma revisión.

| Componente | Archivo(s) | Versión |
|---|---|---|
| CMSIS-Core(M) | `sdk/CMSIS/Include/*` | 6.1 |
| Header del dispositivo | `MCXN947_cm33_core0.h`, `_COMMON.h`, `periph/PERI_*.h` | rev. 3.0 (2024-10-29), build b260716 |
| Features del dispositivo | `MCXN947_cm33_core0_features.h` | rev. 1.1 (2025-11-17), build b260908 |
| System | `system_MCXN947_cm33_core0.{c,h}` | — |
| Reloj | `fsl_clock.{c,h}` | 2.0.3 |
| Reset | `fsl_reset.{c,h}` | 2.4.2 |
| Common | `fsl_common.{c,h}`, `fsl_common_arm.{c,h}` | 2.6.8 |
| GPIO | `fsl_gpio.{c,h}` | 2.9.0 |
| PORT | `fsl_port.h` | 2.5.1 |
| LP_FLEXCOMM | `fsl_lpflexcomm.{c,h}` | 2.2.1 |
| LPUART | `fsl_lpuart.{c,h}` | 2.3.5 |

No se incluyen drivers de touch, I2C, ADC, SPC ni VREF: el firmware no los usa.

`startup/` (vectores + `Reset_Handler`) y `linker/MCXN947_cm33_core0_flash.ld` (flash 2 MB
@0x0, RAM @0x20000000; heap y pila por `--defsym`) son propios del proyecto de referencia y se
copiaron sin cambios. `board/` está recortado: solo relojes (FRO_HF 48 MHz), LEDs y consola
(LPUART4 en P1_8/P1_9).

## Documentación

- Requerimientos: [`docs/requirements/FEAT-001-casa-inteligente-ocupacion.md`](docs/requirements/FEAT-001-casa-inteligente-ocupacion.md)
- Backlog: [`docs/requirements/backlog.md`](docs/requirements/backlog.md)
- Diseño: [`docs/design/DES-001-casa-inteligente-ocupacion.md`](docs/design/DES-001-casa-inteligente-ocupacion.md)

## Flujo de trabajo

Rama `main` para releases estables y `developer` para pre-releases. Los cambios entran
por PR con Conventional Commits.

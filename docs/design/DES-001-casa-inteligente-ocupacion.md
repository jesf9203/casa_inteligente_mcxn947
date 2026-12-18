# DES-001: Casa inteligente: ocupación por UART, LED y ventana de 30 s (implementa FEAT-001)

> Estado: **En implementación**: H1 y H2 completados y mergeados en `developer` (PR #1 y
> PR #2, CI verde, probados en placa); H3 pendiente.
> Requerimientos: `docs/requirements/FEAT-001-casa-inteligente-ocupacion.md` (Aprobado).

### Notas de cambio

| Versión | Cambio |
|---|---|
| r1 | Diseño original (propuesto). |
| r2 (cierre de H2) | `line_reader_t` gana el campo `bool complete` (desviación aprobada, ADR-10; la API no cambia). Se documentan decisiones de implementación dentro del contrato (`line_reader`, `house`). Se definen los IDs CI-01…CI-07 y los casos RN-10…RN-32. Estado de H1/H2 y revisión de las tareas de H3. Se retiran las notas de ubicación provisional: el documento vive en este repo desde T1.1. |

## Resumen

Firmware bare-metal (superloop, sin RTOS) para el core 0 del MCXN947 en un **repositorio
nuevo e independiente** `casa_inteligente_mcxn947`. El operador envía `ocupado <habitación>`
o `free` por la VCOM (LPUART4, 115200 8N1). La placa enciende un único LED (rojo cocina,
azul sala, verde comedor), imprime `cuenta 1` … `cuenta 30` (una por segundo) y `listo`, y
durante esa ventana responde `Error bloque inminente` a todo salvo `free`.

Puntos clave del diseño:

- **Capas**: plataforma copiada (CMSIS, headers MCXN947, startup, linker, 8 drivers NXP) →
  `board/` (relojes y pines, sin TSI) → `src/drv/` (tick, LEDs, consola) → `src/app/` y
  `src/lib/` (lógica **pura**, sin headers del SDK, probada en PC) → `src/main.c`.
- **Una sola interrupción**: SysTick a 1 kHz. La UART se atiende **por sondeo en ambos
  sentidos y sin bloquear**: RX y TX pasan por búferes circulares en RAM, y el lazo vacía y
  llena las FIFO de hardware (8 bytes) en cada vuelta. El flag de overrun se limpia
  explícitamente. Así se cierra el riesgo R-1 sin añadir IRQ de UART (NFR-001-6).
- **Tiempo sin deriva**: la ventana guarda `window_start_ms` y la línea `cuenta k` se emite
  cuando `now - start >= k * HOUSE_TICK_MS`. Son plazos absolutos, de modo que ni la
  transmisión ni la latencia del lazo se acumulan.
- **Tests rápidos**: el periodo es una macro de compilación (`HOUSE_TICK_MS`, 1000 por
  defecto). Además del `.elf` real se compila `casa_inteligente_fast.elf`
  (`HOUSE_TICK_MS=100`, ventana de 3 s) para la mayoría de escenarios de Renode. Los 30 s
  reales se comprueban en una suite de Renode con el `.elf` real (R-2, REQ-001-12).
- **Simulador**: se consume MCXN947_Visual_SIM v1.0.0 fijado en `sim.json` (versión +
  SHA-256), que descarga `cmake/get_sim.cmake`. Es el mismo mecanismo que el repo de
  referencia, sin rutas a otros repos.

## Estructura del proyecto

```
casa_inteligente_mcxn947/
├── CMakeLists.txt              build cruzado: mcux_sdk + casa_inteligente(.elf) + casa_inteligente_fast(.elf)
├── CMakePresets.json           presets debug / release (SIN include de mcux_include.json)
├── VERSION                     semver del firmware (0.0.0-local en local; CI lo reescribe)
├── README.md                   compilar, flashear, tests, versión del SDK NXP, protocolo de consola
├── .gitignore                  build/, dist/, node_modules/, *.map (copia de referencia)
├── sim.json                    versión + SHA-256 de MCXN947_Visual_SIM (copia: v1.0.0)
├── package.json, package-lock.json, .releaserc.json   semantic-release (copia, nombre del paquete adaptado)
├── cmake/
│   ├── arm-none-eabi.cmake     toolchain (copia sin cambios)
│   ├── version.h.in            plantilla FW_NAME/FW_VERSION_* (copia sin cambios)
│   ├── get_sim.cmake           descarga del simulador (copia sin cambios)
│   └── check_size.cmake        NUEVO: falla el build si flash > 32 KB o .data+.bss > 8 KB
├── scripts/
│   ├── set-version.sh          copia sin cambios
│   ├── build-release.sh        copia; NAME="casa_inteligente"
│   ├── check_req_tags.sh       NUEVO: cada REQ_001_02..REQ_001_10 aparece en tests/*.c
│   └── check_repo_hygiene.sh   NUEVO: CI-04 (sin rutas externas), CI-05 (sin TSI), CI-06 (sin EnableIRQ, pendiente T3.3)
├── sdk/                        subconjunto del SDK MCUXpresso (ver tabla), cabeceras de licencia intactas
├── startup/
│   ├── startup_mcxn947.c       copia sin cambios (vectores + Reset_Handler)
│   └── mcxn947_irq_vectors.h   copia sin cambios
├── linker/
│   └── MCXN947_cm33_core0_flash.ld   copia sin cambios (heap/stack por --defsym, ver Build)
├── board/
│   ├── board.h                 ADAPTADO: solo relojes, LEDs y consola (sin TSI, I2C, ADC, botones)
│   └── board.c                 ADAPTADO: FRO_HF 48 MHz, PORT0/1, LEDs, P1_8/P1_9, reloj FC4
├── src/
│   ├── main.c                  arranque + superloop (nuevo)
│   ├── fault.c / fault.h       fatal_error(), HardFault_Handler, __assert_func (nuevo)
│   ├── version.c / version.h   g_fw_version = "casa_inteligente v<semver>" (nuevo)
│   ├── drv/                    drivers finos sobre el SDK (nuevo)
│   │   ├── tick.c / tick.h         SysTick 1 kHz, tick_now_ms(), tick_delay_ms()
│   │   ├── leds.c / leds.h         LED RGB activo en bajo
│   │   └── console.c / console.h   LPUART4 por sondeo, búferes RX/TX, limpieza de errores
│   ├── lib/                    utilidades puras (nuevo)
│   │   └── byte_ring.c / byte_ring.h   búfer circular de bytes
│   └── app/                    lógica pura de la aplicación (nuevo, sin SDK)
│       ├── led_color.h             tipo led_color_t (compartido con drv/leds.h)
│       ├── rooms.c / rooms.h       habitaciones: nombre, LED, búsqueda por palabra
│       ├── boot_sequence.c / .h    tabla de la secuencia de arranque R→G→B
│       ├── text_norm.c / .h        minúsculas + tildes UTF-8 → ASCII
│       ├── line_reader.c / .h      ensamblado de líneas (\r, \n, \r\n, > 64 B)
│       ├── command.c / .h          parser de comandos
│       └── house.c / house.h       máquina de estados reposo/ventana + contador + free
├── tests/                      unit tests en PC (Unity + CTest) (nuevo; patrón de referencia)
│   ├── CMakeLists.txt
│   ├── test_byte_ring.c  test_text_norm.c  test_line_reader.c
│   ├── test_rooms.c      test_command.c    test_house.c
│   └── hil/                    (se crea en T3.4)
│       ├── HIL-001.md              checklist y resultados de la prueba en placa
│       └── hil_console.py          envío de bytes y marcas de tiempo del host (pyserial)
├── renode/
│   ├── README.md               adaptado de referencia
│   ├── run_tests.ps1           adaptado (comprueba casa_inteligente.elf y casa_inteligente_fast.elf)
│   └── tests/
│       ├── boot.robot          .elf real: arranque y banner
│       ├── window_30s.robot    .elf real: ventana de 30 s con tiempos
│       └── commands.robot      .elf fast: comandos, LEDs, bloqueo, free, touch, robustez
├── docs/
│   ├── requirements/           FEAT-001 + backlog
│   └── design/                 este documento
├── .github/workflows/
│   ├── ci.yml                  unit-tests, build, renode-tests, release (adaptado)
│   └── pr-title.yml            copia sin cambios
└── .vscode/ (opcional)         tasks/launch adaptados a los nuevos nombres de .elf
```

### Qué se copia y de dónde

Todo se copia de `D:\MCU\frdm_mcxn947_baremetal` en el commit `121de47` (rama
`feature/simulador-externo`), para que todos los archivos NXP salgan de **una misma
versión** del SDK (R-5). **No** se copia nada de `src/` ni de `examples/` (REQ-001-11).

| Origen (referencia) | Destino | Cambios |
|---|---|---|
| `startup/*`, `linker/*` | igual | ninguno |
| `cmake/arm-none-eabi.cmake`, `cmake/version.h.in`, `cmake/get_sim.cmake` | igual | ninguno |
| `board/board.{c,h}` | igual | recortar: fuera TSI (`kCLK_IN_to_TSI`, PCR de P1_3, `BOARD_TOUCH_*`), cristal (`CLOCK_SetupExtClocking`), I2C, ADC y botones. Devolver el estado de `CLOCK_SetupFROHFClocking` (ver Interfaces) |
| `CMakePresets.json` | igual | quitar `"include": ["mcux_include.json"]` y los `inherits` (`debug-env`/`release-env`): ese archivo tiene rutas absolutas del PC (NFR-001-8). **No** se copia `mcux_include.json` |
| `sim.json` | igual | ninguno (v1.0.0, mismo SHA-256) |
| `renode/run_tests.ps1`, `renode/README.md` | igual | nombres de los `.elf` y suites |
| `.github/workflows/ci.yml`, `pr-title.yml` | igual | nombres de artefactos y `.elf`, pasos de verificación nuevos (ver Build) |
| `.releaserc.json`, `package.json`, `package-lock.json`, `scripts/*.sh`, `.gitignore` | igual | nombre del paquete y `NAME` en `build-release.sh` |
| `tests/CMakeLists.txt` | igual | solo el patrón (Unity + `add_unit_test`); la lista de tests es nueva |

### Subconjunto del SDK (solo LEDs + LPUART4 + SysTick)

Origen: `frdm_mcxn947_baremetal/sdk/`. Headers de dispositivo `MCXN947_cm33_core0.h`
rev. 3.0 (2024-10-29, build b260716), `MCXN947_cm33_core0_features.h` rev. 1.1
(2025-11-17). La **versión de release del SDK MCUXpresso** no está documentada en el repo de
referencia: ver T1.2 y la observación O-5.

| Archivo | Motivo | Versión del driver |
|---|---|---|
| `sdk/LICENSE.BSD-3`, `sdk/CMSIS/LICENSE` | licencias (REQ-001-11) | — |
| `sdk/CMSIS/Include/core_cm33.h`, `cmsis_version.h`, `cmsis_compiler.h`, `cmsis_gcc.h` | núcleo CMSIS | CMSIS 6 |
| `sdk/CMSIS/Include/m-profile/cmsis_gcc_m.h`, `m-profile/armv8m_mpu.h` | los incluye `core_cm33.h` / `cmsis_gcc.h` | — |
| `sdk/device/fsl_device_registers.h`, `MCXN947_cm33_core0.h`, `MCXN947_cm33_core0_COMMON.h`, `MCXN947_cm33_core0_features.h` | headers del dispositivo | rev. 3.0 |
| `sdk/device/periph/PERI_*.h` (**todos**, ~95) | `MCXN947_cm33_core0.h` incluye todos los `PERI_*.h` de forma incondicional | rev. 3.0 |
| `sdk/device/system_MCXN947_cm33_core0.{c,h}` | `SystemInit` (VTOR, FPU, ECC) | — |
| `sdk/device/fsl_clock.{c,h}` | FRO_HF, `CLOCK_AttachClk`, `CLOCK_SetClkDiv`, `CLOCK_EnableClock` | 2.0.3 |
| `sdk/device/fsl_reset.{c,h}` | liberar el reset de PORT0/1 (y el de FC4 desde `fsl_lpflexcomm`) | 2.4.2 |
| `sdk/drivers/fsl_common.{c,h}`, `fsl_common_arm.{c,h}` | base de todos los drivers | 2.6.8 |
| `sdk/drivers/fsl_gpio.{c,h}` | `GPIO_PinInit`, `GPIO_PinWrite` (activa el reloj de GPIO0/1) | 2.9.0 |
| `sdk/drivers/fsl_port.h` | `PORT_SetPinConfig` / `PORT_SetPinMux` (solo header) | 2.5.1 |
| `sdk/drivers/fsl_lpflexcomm.{c,h}` | `LP_FLEXCOMM_Init` (reloj, reset y PSELID de FC4), lo llama `LPUART_Init` | 2.2.1 |
| `sdk/drivers/fsl_lpuart.{c,h}` | `LPUART_Init`, FIFO, flags, `ReadByte`/`WriteByte` | 2.3.5 |

**No** se copian: `fsl_tsi_v6.*` (REQ-001-08), `fsl_lpi2c.*`, `fsl_lpadc.*`, `fsl_spc.*`,
`fsl_vref.*` (en la referencia solo los necesitaba el ADC; `fsl_clock.c` no depende de SPC),
`tz_context.h` ni los `cmsis_*clang*`/`iccarm` y `armv7m_*`/`armv81m_pac.h`/`armv8m_pmu.h` de CMSIS.
Para comprobar que la lista es suficiente: en H1 se compila con `-Wl,--gc-sections` y
`-Werror=implicit-function-declaration`; si falta un header, el build falla.

## Arquitectura

```mermaid
flowchart TB
  subgraph main_layer["main (superloop)"]
    MAIN["src/main.c<br/>arranque + lazo"]
    FAULT["src/fault.c"]
    VER["src/version.c"]
  end
  subgraph app["Lógica pura (src/app, src/lib) — compila en PC"]
    HOUSE["house<br/>FSM reposo/ventana, contador, free"]
    CMD["command<br/>parser"]
    NORM["text_norm<br/>minúsculas + tildes"]
    LR["line_reader<br/>fin de línea, 64 B"]
    ROOMS["rooms<br/>nombre ↔ LED"]
    BOOT["boot_sequence"]
    RING["byte_ring"]
  end
  subgraph drv["Drivers de la app (src/drv)"]
    TICK["tick<br/>SysTick 1 kHz"]
    LEDS["leds"]
    CON["console<br/>LPUART4 por sondeo"]
  end
  subgraph board["board/"]
    BRD["board.c<br/>relojes + pines"]
  end
  subgraph plat["Plataforma (copiada)"]
    SDK["fsl_clock, fsl_reset, fsl_gpio, fsl_port,<br/>fsl_lpflexcomm, fsl_lpuart, fsl_common"]
    CMSIS["CMSIS core_cm33 + headers MCXN947"]
    ST["startup + linker"]
  end
  MAIN --> HOUSE & CMD & LR & BOOT & ROOMS
  MAIN --> TICK & LEDS & CON & BRD & FAULT & VER
  CMD --> NORM & ROOMS
  CON --> RING
  LEDS --> SDK
  CON --> SDK
  TICK --> CMSIS
  BRD --> SDK
  SDK --> CMSIS
  LEDS -. "solo el tipo led_color_t" .-> ROOMS
```

Regla de dependencias (la verifica la revisión del PR): `src/app/*` y `src/lib/*` incluyen
solo `<stdint.h>`, `<stdbool.h>`, `<stddef.h>`, `<string.h>` y headers de `src/app`/`src/lib`.
Nunca incluyen `fsl_*`, `board.h` ni `src/drv/*`. Los drivers sí pueden incluir
`src/app/led_color.h` (solo un tipo).

| Módulo | Capa | Responsabilidad |
|---|---|---|
| `board` | board | FRO_HF a 48 MHz; reloj y reset de PORT0/1; mux de los pines de LEDs (GPIO) y de P1_8/P1_9 (ALT2, FC4); reloj funcional de FC4 = FRO_12M/1. **No toca P1_3 ni el TSI** |
| `tick` | drv | SysTick a 1 kHz (única ISR), contador de ms de 32 bits, espera bloqueante solo para el arranque |
| `leds` | drv | GPIO de los 3 LEDs (activos en bajo); `leds_show_only` apaga los otros dos **antes** de encender el pedido (nunca hay dos encendidos a la vez, REQ-001-03) |
| `console` | drv | LPUART4 115200 8N1 por sondeo; RX: FIFO HW → anillo de 256 B; TX: anillo de 512 B → FIFO HW; limpia OR/FE/NF/PF; contadores de diagnóstico |
| `byte_ring` | lib | búfer circular de un productor y un consumidor (aquí ambos en el lazo) |
| `text_norm` | app | normaliza in situ: `A-Z` → `a-z`; `C3 A1/A9/AD/B3/BA/81/89/8D/93/9A` → `a e i o u`; el resto de bytes no cambia |
| `line_reader` | app | arma líneas byte a byte; `\r`, `\n` o `\r\n` = un fin de línea; descarta `0x00`; marca las líneas de más de 64 B |
| `command` | app | normaliza, separa en palabras (espacio/tab) y clasifica: `ocupado <hab>`, `free` o errores, con el argumento a repetir |
| `rooms` | app | tabla habitación ↔ palabra ↔ LED (cocina = rojo, sala = azul, comedor = verde) |
| `boot_sequence` | app | tabla constante R → G → B, 250 ms cada uno (S-4) |
| `house` | app | máquina de estados: ocupación, ventana, contador por plazos absolutos, bloqueo y `free`. Produce **todos** los textos del protocolo. Tiempo inyectado (`now_ms`) |
| `main` | main | inicialización, secuencia de arranque, banner, superloop y adaptadores `house_io_t` → `leds`/`console` |
| `fault` | main | `fatal_error()` (LED rojo parpadeando), `HardFault_Handler`, `__assert_func` (evita que el `assert` del SDK arrastre `fprintf`) |

## Interfaces

Convenciones: C11, `snake_case`, sin memoria dinámica, sin `printf`. Las longitudes van
explícitas (`const char *s, size_t len`). Las cadenas de salida **no** incluyen `\r\n`: lo
añade `console_write_line`.

### `src/app/led_color.h`

```c
#include <stdint.h>

typedef enum {
    LED_COLOR_RED = 0,
    LED_COLOR_GREEN,
    LED_COLOR_BLUE,
    LED_COLOR_COUNT
} led_color_t;
```

### `src/app/rooms.h`

```c
#include <stddef.h>
#include "led_color.h"

typedef enum {
    ROOM_NONE = 0,     /* sin ocupación */
    ROOM_COCINA,
    ROOM_SALA,
    ROOM_COMEDOR
} room_t;

/* "cocina" | "sala" | "comedor"; ROOM_NONE -> "". Nunca devuelve NULL. */
const char *room_name(room_t room);

/* Pre: room != ROOM_NONE. cocina -> LED_COLOR_RED, sala -> LED_COLOR_BLUE,
 * comedor -> LED_COLOR_GREEN. Con ROOM_NONE devuelve LED_COLOR_COUNT. */
led_color_t room_led(room_t room);

/* word: palabra YA normalizada (text_norm), sin espacios, len bytes (sin NUL).
 * Comparación exacta byte a byte. Devuelve ROOM_NONE si no coincide. */
room_t room_from_word(const char *word, size_t len);
```

### `src/app/boot_sequence.h`

```c
#include <stdint.h>
#include "led_color.h"

#define BOOT_STEP_COUNT  3U
#define BOOT_STEP_ON_MS  250U          /* S-4: 150..500 ms */

typedef struct {
    led_color_t color;
    uint16_t    on_ms;
} boot_step_t;

/* {RED,250}, {GREEN,250}, {BLUE,250}. main enciende cada color en solitario
 * (leds_show_only) durante on_ms y al final apaga todos. */
extern const boot_step_t g_boot_sequence[BOOT_STEP_COUNT];
```

### `src/app/text_norm.h`

```c
#include <stddef.h>

/* Normaliza in situ los len bytes de buf (no necesita NUL ni lo añade).
 *  - 'A'..'Z' -> 'a'..'z'
 *  - UTF-8 C3 A1|81 -> 'a', C3 A9|89 -> 'e', C3 AD|8D -> 'i', C3 B3|93 -> 'o',
 *    C3 BA|9A -> 'u' (2 bytes -> 1 byte)
 *  - Cualquier otro byte (C3 seguido de otra cosa, C3 al final, Latin-1,
 *    0x80..0xFF sueltos) se copia sin cambios.
 * Devuelve la nueva longitud (<= len). Pre: buf != NULL o len == 0. */
size_t text_norm(char *buf, size_t len);
```

### `src/app/line_reader.h`

```c
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define LINE_READER_MAX_LEN 64U   /* S-5 */

typedef enum {
    LINE_NONE = 0,     /* línea aún incompleta */
    LINE_READY,        /* línea completa de <= 64 bytes (puede estar vacía) */
    LINE_TOO_LONG      /* línea completa de > 64 bytes: solo se guardan los primeros 64 */
} line_status_t;

typedef struct {
    char    buf[LINE_READER_MAX_LEN];
    uint8_t len;          /* bytes válidos en buf */
    bool    overflow;     /* llegó más de LINE_READER_MAX_LEN bytes */
    bool    last_was_cr;  /* para tratar "\r\n" como un único fin de línea */
    bool    complete;     /* la línea en buf está terminada: el próximo feed empieza otra (ADR-10) */
} line_reader_t;

void line_reader_init(line_reader_t *lr);

/* Procesa un byte recibido.
 *  - Si complete == true (la llamada anterior entregó una línea), primero vacía
 *    la línea (len = 0, overflow = false, complete = false) y después procesa el byte.
 *  - '\r': fin de línea.
 *  - '\n': fin de línea, salvo justo después de '\r' (se ignora).
 *  - 0x00: se descarta y NO altera last_was_cr: "\r\0\n" es un único fin de línea.
 *  - Otro byte: se añade si cabe; si no, overflow = true (sin desbordar buf).
 * Si devuelve LINE_READY o LINE_TOO_LONG, la línea queda disponible con
 * line_reader_line() hasta la siguiente llamada a line_reader_feed(), que
 * empieza una línea nueva. */
line_status_t line_reader_feed(line_reader_t *lr, uint8_t byte);

/* Pre: la última llamada a feed devolvió LINE_READY o LINE_TOO_LONG.
 * Devuelve el inicio de la línea (sin NUL) y su longitud en *len. */
const char *line_reader_line(const line_reader_t *lr, size_t *len);
```

Notas:

- La secuencia `\n\r` cuenta como dos fines de línea (el segundo genera una línea vacía, que
  no tiene respuesta).
- Un `0x00` entre `\r` y `\n` es transparente: `\r\0\n` produce una sola línea (decisión de
  implementación de H2, dentro del contrato "0x00 se descarta").
- `complete` es estado interno: el llamador solo usa `line_reader_init`, `line_reader_feed`
  y `line_reader_line`. El campo existe porque con `len`/`overflow`/`last_was_cr` no se podía
  distinguir "línea terminada y ya entregada" de "línea en curso" (ADR-10).

### `src/app/command.h`

```c
#include <stdbool.h>
#include <stddef.h>
#include "rooms.h"

#define CMD_ARG_MAX 32U   /* bytes que se repiten en los mensajes de error (ver O-1) */

typedef enum {
    CMD_EMPTY = 0,          /* línea vacía o solo espacios/tabs */
    CMD_OCUPADO,            /* "ocupado <hab>" válido: room != ROOM_NONE */
    CMD_FREE,               /* "free" sin argumentos */
    CMD_ERR_OCUPADO_USAGE,  /* "ocupado" con 0 o >= 2 argumentos */
    CMD_ERR_UNKNOWN_ROOM,   /* "ocupado <x>", x no es una habitación: arg = x */
    CMD_ERR_FREE_USAGE,     /* "free" con argumentos */
    CMD_ERR_UNKNOWN_CMD     /* primera palabra desconocida o línea > 64 B: arg = 1.ª palabra */
} cmd_kind_t;

typedef struct {
    cmd_kind_t kind;
    room_t     room;                 /* válido solo si kind == CMD_OCUPADO */
    char       arg[CMD_ARG_MAX + 1]; /* NUL-terminado, normalizado, truncado a CMD_ARG_MAX;
                                        "" si el kind no lleva argumento */
} command_t;

/* Clasifica una línea completa.
 *  line/len: bytes de line_reader_line() (se copian; line no se modifica).
 *  too_long: true si line_reader devolvió LINE_TOO_LONG.
 * Algoritmo:
 *  1. Copia a un búfer local de 64 B y aplica text_norm().
 *  2. Separa en palabras por ' ' y '\t' (cualquier cantidad, delante, entre y detrás).
 *  3. 0 palabras -> CMD_EMPTY (también si too_long).
 *  4. too_long -> CMD_ERR_UNKNOWN_CMD con arg = 1.ª palabra (NFR-001-4).
 *  5. 1.ª == "ocupado": 2 palabras -> room_from_word(2.ª): CMD_OCUPADO o
 *     CMD_ERR_UNKNOWN_ROOM (arg = 2.ª); otro número -> CMD_ERR_OCUPADO_USAGE.
 *  6. 1.ª == "free": 1 palabra -> CMD_FREE; si no -> CMD_ERR_FREE_USAGE.
 *  7. Otro caso -> CMD_ERR_UNKNOWN_CMD con arg = 1.ª palabra.
 * Post: out siempre queda completamente inicializado. No falla. */
void command_parse(const char *line, size_t len, bool too_long, command_t *out);
```

### `src/app/house.h`

```c
#include <stdbool.h>
#include <stdint.h>
#include "command.h"
#include "rooms.h"

#ifndef HOUSE_TICK_MS
#define HOUSE_TICK_MS       1000U   /* 100 en casa_inteligente_fast */
#endif
#ifndef HOUSE_WINDOW_TICKS
#define HOUSE_WINDOW_TICKS  30U
#endif
#define HOUSE_LINE_MAX      64U     /* longitud máxima de un texto emitido (sin CRLF) */

typedef struct {
    /* Muestra la habitación: ROOM_NONE = los tres LEDs apagados; si no, solo el
     * LED de room_led(room) encendido. Puede llamarse con la habitación actual
     * (no debe parpadear). */
    void (*show_room)(void *ctx, room_t room);
    /* Emite una línea de texto NUL-terminada, <= HOUSE_LINE_MAX, sin "\r\n". */
    void (*write_line)(void *ctx, const char *text);
    void *ctx;
} house_io_t;

typedef enum {
    HOUSE_IDLE = 0,   /* reposo: acepta comandos (room puede ser ROOM_NONE o no) */
    HOUSE_WINDOW      /* ventana de 30 s activa: room != ROOM_NONE */
} house_state_t;

typedef struct {
    house_state_t state;
    room_t        room;
    uint32_t      window_start_ms;
    uint8_t       count;            /* líneas "cuenta" ya emitidas en la ventana */
    house_io_t    io;
} house_t;

/* Estado inicial: HOUSE_IDLE, ROOM_NONE. No llama a io. Pre: io con punteros no nulos. */
void house_init(house_t *h, const house_io_t *io);

/* Avanza el tiempo. En HOUSE_WINDOW emite "cuenta k" por cada k pendiente
 * (k = count+1 .. mientras (uint32_t)(now_ms - window_start_ms) >= k*HOUSE_TICK_MS),
 * en orden y sin saltos; al emitir "cuenta HOUSE_WINDOW_TICKS" emite "listo" a
 * continuación y pasa a HOUSE_IDLE sin tocar el LED (REQ-001-06).
 * Sin efecto en HOUSE_IDLE. Aritmética modular: soporta el desborde de now_ms. */
void house_tick(house_t *h, uint32_t now_ms);

/* Aplica un comando. Primero llama a house_tick(h, now_ms), de modo que un comando
 * que llega en el mismo instante en que vence la ventana ve "listo" antes.
 * Después, según la tabla de la sección "Máquinas de estados". */
void house_on_command(house_t *h, const command_t *cmd, uint32_t now_ms);

house_state_t house_state(const house_t *h);
room_t        house_room(const house_t *h);
/* Líneas "cuenta" emitidas en la ventana actual o en la última terminada:
 * 0 tras house_init, al aceptar "ocupado" y tras "Liberado"; se queda en
 * HOUSE_WINDOW_TICKS tras "listo" hasta el siguiente "ocupado" o "free". */
uint8_t       house_count(const house_t *h);
```

Decisiones de implementación de H2 (dentro del contrato):

- `house.c` valida en compilación con `_Static_assert`: `HOUSE_WINDOW_TICKS` en 1..255 (cabe en
  `count`), `HOUSE_TICK_MS >= 1` y `HOUSE_TICK_MS * HOUSE_WINDOW_TICKS <= 0x7FFFFFFF` (la
  ventana cabe en la aritmética modular de 32 bits). Un valor inválido de `-DHOUSE_TICK_MS`
  rompe el build, no el comportamiento.
- `CMD_OCUPADO` con `room == ROOM_NONE` (no lo produce `command_parse`, pero el tipo lo permite)
  se trata en reposo como `CMD_ERR_OCUPADO_USAGE`: responde `err uso: ocupado <cocina|sala|comedor>`
  sin cambiar estado ni LED. En ventana responde `Error bloque inminente`, como cualquier otro
  comando que no sea `free`.
- Los textos con argumento se construyen en un búfer acotado a `HOUSE_LINE_MAX` y el argumento
  se acota a `CMD_ARG_MAX` aunque no llegue terminado en NUL.

Textos exactos que emite `house` (y solo `house`):

| Situación | Texto (sin CRLF) |
|---|---|
| ocupación aceptada | `ok cocina` / `ok sala` / `ok comedor` |
| cada segundo de la ventana | `cuenta N` (N = 1..30, decimal sin ceros a la izquierda) |
| fin de la ventana | `listo` |
| línea no vacía en la ventana (excepto `free` exacto) | `Error bloque inminente` |
| `free` con ocupación | `Liberado` |
| `free` sin ocupación (S-7) | `err sin ocupacion` |
| `ocupado` con 0 o ≥ 2 argumentos | `err uso: ocupado <cocina|sala|comedor>` |
| habitación desconocida | `err habitacion desconocida: <arg>` |
| `free` con argumentos en reposo (S-8) | `err uso: free` |
| comando desconocido / línea > 64 B | `err comando desconocido: <arg>` |

`main` emite el banner `casa_inteligente v<semver>` (`g_fw_version`) y `ready`.

### `src/lib/byte_ring.h`

```c
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t *buf;
    uint16_t size;   /* potencia de 2, 2..32768 */
    uint16_t head;   /* índice libre de escritura (contador libre, se enmascara) */
    uint16_t tail;   /* índice libre de lectura */
} byte_ring_t;

/* Pre: storage != NULL, size potencia de 2 en [2, 32768]. Capacidad útil = size. */
void     byte_ring_init(byte_ring_t *r, uint8_t *storage, uint16_t size);
bool     byte_ring_put(byte_ring_t *r, uint8_t b);   /* false si lleno: no sobrescribe */
bool     byte_ring_get(byte_ring_t *r, uint8_t *b);  /* false si vacío */
uint16_t byte_ring_used(const byte_ring_t *r);
uint16_t byte_ring_free(const byte_ring_t *r);
```

Hoy el productor y el consumidor corren en el lazo. Si en el futuro el productor fuera una ISR,
`head` lo escribiría solo el productor y `tail` solo el consumidor, ambos `volatile` y
actualizados después de escribir o leer el dato. La interfaz no cambia.

### `src/drv/tick.h`

```c
#include <stdbool.h>
#include <stdint.h>

/* SysTick = SystemCoreClock/1000 (1 kHz), prioridad mínima. false si SysTick_Config falla. */
bool     tick_init(void);
/* ms desde tick_init; desborda a los ~49,7 días (usar resta sin signo). Lectura atómica. */
uint32_t tick_now_ms(void);
/* Espera activa (__WFI entre ticks). SOLO para la secuencia de arranque (NFR-001-1). */
void     tick_delay_ms(uint32_t ms);
```

### `src/drv/leds.h`

```c
#include <stdbool.h>
#include "app/led_color.h"

void leds_init(void);                        /* GPIO salida, nivel alto = apagado */
void leds_set(led_color_t color, bool on);   /* color < LED_COLOR_COUNT */
void leds_all_off(void);
/* Apaga los otros dos y DESPUÉS enciende color: nunca hay dos encendidos. */
void leds_show_only(led_color_t color);
```

### `src/drv/console.h`

```c
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CONSOLE_RX_RING_SIZE   256U
#define CONSOLE_TX_RING_SIZE   512U
#define CONSOLE_TX_SOFT_LIMIT  256U  /* por encima, main deja de procesar líneas (contrapresión) */
#define CONSOLE_LINE_MAX       96U   /* longitud máxima aceptada por console_write_line */

typedef struct {
    uint32_t rx_overrun;   /* veces que se encontró STAT[OR] activo (y se limpió) */
    uint32_t rx_errors;    /* FE/NF/PF limpiados */
    uint32_t rx_dropped;   /* bytes perdidos por anillo RX lleno */
    uint32_t tx_dropped;   /* líneas descartadas por anillo TX lleno */
} console_stats_t;

/* Pre: BOARD_InitPins() ejecutado. Configura el reloj de FC4 (BOARD_InitConsoleClock),
 * LPUART4 115200 8N1, FIFO TX/RX activas (watermarks 0), sin interrupciones.
 * Vacía los anillos y pone las estadísticas a cero.
 * Devuelve false si LPUART_Init no devuelve kStatus_Success. */
bool console_init(void);

/* Llamar en cada vuelta del lazo. No bloquea (como máximo 8 lecturas + 8 escrituras).
 *  1. Mientras haya datos en la FIFO RX: LPUART_ReadByte -> anillo RX (si está lleno, rx_dropped++).
 *  2. Si STAT tiene OR/FE/NF/PF: los limpia (W1C con LPUART_ClearStatusFlags) y cuenta.
 *     Limpiar OR es obligatorio: mientras OR está activo, el LPUART no guarda más datos.
 *  3. Mientras haya datos en el anillo TX y la FIFO TX tenga < 8 bytes: LPUART_WriteByte. */
void console_service(void);

/* Encola text + "\r\n" (todo o nada). text NUL-terminado, strlen(text) <= CONSOLE_LINE_MAX - 2.
 * Devuelve false (y tx_dropped++) si no cabe. No espera ni transmite: lo hace console_service. */
bool console_write_line(const char *text);

bool   console_read_byte(uint8_t *byte);   /* saca un byte del anillo RX; false si vacío */
size_t console_tx_pending(void);           /* bytes en el anillo TX */
void   console_get_stats(console_stats_t *out);
```

### `board/board.h`

```c
#include <stdbool.h>
#include "fsl_device_registers.h"

#define BOARD_CORE_CLK_HZ        48000000U   /* FRO_HF */

#define BOARD_LED_RED_GPIO       GPIO0
#define BOARD_LED_RED_PORT       PORT0
#define BOARD_LED_RED_PIN        10U         /* P0_10 */
#define BOARD_LED_GREEN_GPIO     GPIO0
#define BOARD_LED_GREEN_PORT     PORT0
#define BOARD_LED_GREEN_PIN      27U         /* P0_27 */
#define BOARD_LED_BLUE_GPIO      GPIO1
#define BOARD_LED_BLUE_PORT      PORT1
#define BOARD_LED_BLUE_PIN       2U          /* P1_2 */

#define BOARD_CONSOLE_UART       LPUART4
#define BOARD_CONSOLE_CLK_HZ     12000000U   /* FRO_12M */
#define BOARD_CONSOLE_BAUD       115200U     /* P1_8 = FC4_P0 RXD, P1_9 = FC4_P1 TXD, ALT2 */

/* FRO_12M -> FRO_HF 48 MHz -> MAIN_CLK, AHB/1. Actualiza SystemCoreClock.
 * Si CLOCK_SetupFROHFClocking falla: deja MAIN_CLK = FRO_12M, SystemCoreClock = 12 MHz
 * y devuelve false. */
bool BOARD_InitClocks(void);
/* Reloj + reset de PORT0/PORT1; PCR de los 3 LEDs (ALT0, IBE=1) y de P1_8/P1_9 (ALT2, IBE=1).
 * No configura P1_3 (touch). */
void BOARD_InitPins(void);
/* FC4: CLOCK_SetClkDiv(kCLOCK_DivFlexcom4Clk, 1) + CLOCK_AttachClk(kFRO12M_to_FLEXCOMM4). */
void BOARD_InitConsoleClock(void);
```

### `src/fault.h` y `src/version.h`

```c
/* fault.h */
/* Deshabilita IRQ y hace parpadear el LED rojo a ~4 Hz para siempre, con espera
 * activa calibrada con SystemCoreClock (no depende de SysTick). Requiere leds_init(). */
void fatal_error(void) __attribute__((noreturn));
/* fault.c define además: void HardFault_Handler(void) -> fatal_error();
 * void __assert_func(const char *, int, const char *, const char *) -> fatal_error(). */

/* version.h */
extern const char g_fw_version[];   /* FW_NAME " v" FW_VERSION_STRING, p. ej. "casa_inteligente v1.0.0" */
```

### `src/main.c` (comportamiento, sin código)

1. `clocks_ok = BOARD_InitClocks(); BOARD_InitPins(); leds_init();`
2. Si `!clocks_ok` o `!tick_init()`, llama a `fatal_error()`.
3. Secuencia de arranque: para cada paso de `g_boot_sequence`, `leds_show_only(color)` y
   `tick_delay_ms(on_ms)`. Después, `leds_all_off()`. Es bloqueante y está permitido
   porque ocurre antes de `ready`.
4. Si `!console_init()`, llama a `fatal_error()`. Luego `console_write_line(g_fw_version)`
   y `console_write_line("ready")`.
5. `house_init(&house, &io)` con `io.show_room`: `ROOM_NONE` llama a `leds_all_off()`; en otro
   caso, a `leds_show_only(room_led(room))`. `io.write_line` llama a `console_write_line`.
   Después, `line_reader_init(&lr)`.
6. Superloop (en este orden, sin esperas):
   1. `console_service()`
   2. `now = tick_now_ms(); house_tick(&house, now);`
   3. Si `console_tx_pending() <= CONSOLE_TX_SOFT_LIMIT`, saca bytes con
      `console_read_byte` y los pasa a `line_reader_feed` **hasta completar como mucho una
      línea**. Con esa línea llama a `command_parse(...)` y a
      `house_on_command(&house, &cmd, now)`.
   4. Diagnóstico: actualiza `g_loop_max_cycles` con DWT->CYCCNT (variable `volatile`
      global que se lee con el depurador en HIL; vale 0 si el DWT no está disponible).

## Máquinas de estados

`house` tiene dos estados en el código (`HOUSE_IDLE`, `HOUSE_WINDOW`) y una variable
ortogonal `room`. Para el análisis se muestran tres estados conceptuales:

```mermaid
stateDiagram-v2
    [*] --> IDLE_EMPTY : house_init
    IDLE_EMPTY --> WINDOW : ocupado r / show_room(r), "ok r", start=now, count=0
    IDLE_EMPTY --> IDLE_EMPTY : free / "err sin ocupacion"
    IDLE_EMPTY --> IDLE_EMPTY : error de sintaxis / "err ..."
    IDLE_OCCUPIED --> WINDOW : ocupado r / show_room(r), "ok r", start=now, count=0
    IDLE_OCCUPIED --> IDLE_EMPTY : free / show_room(NONE), "Liberado"
    IDLE_OCCUPIED --> IDLE_OCCUPIED : error de sintaxis / "err ..."
    WINDOW --> WINDOW : tick k<30 / "cuenta k"
    WINDOW --> IDLE_OCCUPIED : tick k=30 / "cuenta 30", "listo" (LED sin cambios)
    WINDOW --> IDLE_EMPTY : free / show_room(NONE), "Liberado" (cancela la cuenta)
    WINDOW --> WINDOW : otra línea no vacía / "Error bloque inminente"
```

| Estado | Evento (`cmd.kind` o tick) | Acción | Siguiente |
|---|---|---|---|
| cualquiera | `CMD_EMPTY` | ninguna (sin respuesta) | el mismo |
| IDLE_EMPTY | `CMD_OCUPADO` r | `show_room(r)`; `ok <r>`; `room=r`; `start=now`; `count=0` | WINDOW |
| IDLE_OCCUPIED | `CMD_OCUPADO` r (igual o distinta) | ídem (si `r == room`, el LED sigue encendido sin parpadeo) | WINDOW |
| IDLE_EMPTY | `CMD_FREE` | `err sin ocupacion` | IDLE_EMPTY |
| IDLE_OCCUPIED | `CMD_FREE` | `show_room(ROOM_NONE)`; `room=NONE`; `count=0`; `Liberado` | IDLE_EMPTY |
| IDLE_* | `CMD_ERR_OCUPADO_USAGE`, o `CMD_OCUPADO` con `room == ROOM_NONE` (defensivo) | `err uso: ocupado <cocina|sala|comedor>` | el mismo |
| IDLE_* | `CMD_ERR_UNKNOWN_ROOM` x | `err habitacion desconocida: <x>` | el mismo |
| IDLE_* | `CMD_ERR_FREE_USAGE` | `err uso: free` | el mismo |
| IDLE_* | `CMD_ERR_UNKNOWN_CMD` x | `err comando desconocido: <x>` | el mismo |
| WINDOW | tick con `now-start >= (count+1)*TICK`, `count+1 < 30` | `count++`; `cuenta <count>` (se repite si vencieron varios plazos) | WINDOW |
| WINDOW | tick con plazo 30 vencido | `cuenta 30`; `listo` (seguidas); `count` se queda en 30 | IDLE_OCCUPIED |
| WINDOW | `CMD_FREE` | `show_room(ROOM_NONE)`; `room=NONE`; `count=0`; `Liberado`; `start` se descarta | IDLE_EMPTY |
| WINDOW | `CMD_OCUPADO`, `CMD_ERR_*`, incluida `CMD_ERR_FREE_USAGE` y las líneas > 64 B | `Error bloque inminente`; el estado, el LED y la cuenta no cambian; nada queda en cola | WINDOW |

En el orden de las acciones, el LED cambia **antes** de encolar el texto. Las dos cosas ocurren
en la misma vuelta del lazo.

## Temporización y concurrencia

### Qué corre dónde

| Contexto | Código | Datos compartidos |
|---|---|---|
| ISR `SysTick_Handler` (1 kHz) | `s_ms++` y nada más | `static volatile uint32_t s_ms` (escritura solo en la ISR; lectura atómica de 32 bits en el lazo) |
| Lazo | todo lo demás: `console_service`, `house_tick`, lectura de líneas, parser, FSM, LEDs | sin compartir con ISR |

**IRQ habilitadas**: solo SysTick, con la prioridad mínima (`SysTick_Config` usa
`(1 << __NVIC_PRIO_BITS) - 1`). No se llama a `NVIC_EnableIRQ` en código propio ni a
`LPUART_TransferCreateHandle` (la única función de los drivers copiados que habilita la IRQ
de FC4). Esto cumple NFR-001-6 sin excepciones. Lo verificará CI-06 en
`scripts/check_repo_hygiene.sh` (buscar `EnableIRQ` y `TransferCreateHandle` en `src/` y
`board/`). En H1/H2 no se implementó esa comprobación; se añade en T3.3.

### Por qué el sondeo es suficiente (R-1)

- A 115200 8N1 llega un byte cada 86,8 µs. La FIFO RX del LPUART4 tiene 8 bytes
  (`FSL_FEATURE_LPUART_FIFO_SIZEn = 8`), así que el lazo debe llamar a `console_service()`
  al menos cada **694 µs** para no perder datos aunque el operador pegue texto.
- La TX **no bloquea**: el texto va al anillo TX y `console_service()` mete como mucho 8 bytes
  en la FIFO por vuelta. Imprimir una línea ya no detiene el lazo. En la referencia,
  `LPUART_WriteBlocking` lo detenía unos 3,5 ms por línea de 40 caracteres.
- Cada vuelta procesa **como mucho una línea** (≤ 65 bytes en `line_reader`, un
  `text_norm` y un parse de ≤ 64 B, y un texto de ≤ 64 B encolado). Estimación: < 5 000 ciclos
  ≈ 100 µs a 48 MHz con `-O0`, y < 30 µs con `-O2`. Objetivo de diseño: **vuelta ≤ 300 µs**
  en el peor caso, con margen frente a 694 µs y muy por debajo de los 5 ms de NFR-001-1.
  Se mide en HIL con `g_loop_max_cycles` (HIL-08).
- Lecciones de `src/console.c` de la referencia, resueltas aquí:
  1. **Nunca limpia `STAT[OR]`**. Tras un overrun, el LPUART deja de guardar datos y la consola
     queda sorda para siempre. Aquí `console_service()` limpia OR/FE/NF/PF en cada vuelta.
  2. **TX bloqueante** mientras no se lee RX: se pierden datos si llegan más de 8 bytes durante
     un `console_printf`. Aquí la TX no bloquea.
  3. **Trunca en silencio** las líneas largas y las procesa como válidas, así que podría
     ejecutar el prefijo de una línea basura. Aquí las líneas de más de 64 B se marcan
     `LINE_TOO_LONG` y nunca se ejecutan (NFR-001-4).
  4. Usa `vsnprintf` y arrastra el stdio de newlib (flash). Aquí no hay `printf` y
     `__assert_func` es propio.

### Contrapresión y latencia

- Una línea procesada genera como mucho un texto de ≤ 64 + 2 B. El lazo deja de **procesar**
  líneas cuando hay más de 256 B pendientes en TX. Los bytes recibidos **se siguen
  guardando** en el anillo RX de 256 B, así que la recepción nunca se detiene. Con esto:
  - Las líneas críticas (`cuenta`, `listo`, `ok`, `Liberado`) siempre caben: 256 + 66 + 18 < 512.
  - Latencia de cualquier respuesta o de `cuenta N`: ≤ 256 B en cola ≈ 22 ms + la propia línea
    (≈ 2 ms) + una vuelta. Total < 25 ms, que cumple **NFR-001-3 (≤ 50 ms)** y la tolerancia
    de ±50 ms de REQ-001-04. En uso normal la cola está vacía y la latencia es < 2 ms.
  - Ante un abuso mayor que NFR-001-4 (por ejemplo, más de 256 B seguidos en poco tiempo
    mientras la TX está saturada), se descartan bytes del anillo RX (`rx_dropped`). La línea
    afectada sale inválida y el sistema se resincroniza en el siguiente fin de línea. Nunca se
    bloquea ni se desborda un búfer.

### Precisión sin deriva (NFR-001-2)

- La base de tiempo es SysTick a 1 kHz desde el núcleo de 48 MHz (FRO_HF), con recarga 47 999.
- La FSM guarda `window_start_ms = now` al aceptar el comando. El plazo de `cuenta k` es
  `start + k*HOUSE_TICK_MS` (absoluto). El error de cada línea es como mucho una vuelta de lazo
  más la cola TX, y **no se acumula**. `listo` se encola en la misma llamada que `cuenta 30`, de
  modo que sale justo detrás (≈ 11 B después, < 1 ms; REQ-001-04 pide ≤ 10 ms).
- La aritmética es modular de 32 bits: `(uint32_t)(now - start)`. Es válida para ventanas
  < 49 días.
- **Exactitud del oscilador**: el error absoluto en placa depende de la precisión de FRO_HF
  respecto al valor nominal. No se pudo confirmar en el datasheet durante este diseño: el
  PDF público de NXP no fue accesible. Ver la observación O-6 y el riesgo RK-3. En Renode
  la base de tiempo es exacta.

### Sin `__WFI` en el superloop

El lazo no duerme. Un `__WFI` lo despertaría solo el SysTick (cada 1 ms > 694 µs) y se
perderían bytes, porque no hay IRQ de UART. El consumo no es un requisito. En Renode, esto
hace que la CPU simulada ejecute instrucciones continuamente (ver RK-2).

### Presupuesto por vuelta (peor caso estimado, `-O0`)

| Paso | Estimación |
|---|---|
| `console_service` (8 RX + flags + 8 TX) | ≤ 15 µs |
| `house_tick` (sin emisión / con emisión de 2 líneas) | ≤ 2 µs / ≤ 20 µs |
| alimentar ≤ 65 B a `line_reader` | ≤ 30 µs |
| `command_parse` (64 B) + `house_on_command` + encolar 66 B | ≤ 60 µs |
| **Total** | **≤ ~130 µs** (objetivo ≤ 300 µs; límite físico 694 µs; NFR 5 ms) |

## Recursos de hardware

| Periférico | Instancia | Pines | Reloj | IRQ/prioridad | Configuración |
|---|---|---|---|---|---|
| Reloj principal | SCG / SYSCON | — | FRO_HF 48 MHz → MAIN_CLK, AHB/1 | — | `CLOCK_SetupFROHFClocking(48000000)`; el cristal de 24 MHz **no** se usa |
| LED rojo (cocina) | GPIO0 | P0_10 | AHB (GPIO0 lo activa `GPIO_PinInit`) | no | salida, activo en bajo, inicial alto (apagado) |
| LED verde (comedor) | GPIO0 | P0_27 | AHB | no | ídem |
| LED azul (sala) | GPIO1 | P1_2 | AHB | no | ídem |
| PORT0 / PORT1 | PORT | P0_10, P0_27, P1_2, P1_8, P1_9 | `CLOCK_EnableClock(kCLOCK_Port0/1)` + liberar reset | no | LEDs: MUX 0, IBE 1. UART: MUX 2 (ALT2), IBE 1 |
| Consola | LP_FLEXCOMM4 / LPUART4 (VCOM MCU-Link) | RXD P1_8, TXD P1_9 | FRO_12M / 1 = 12 MHz | **no** (sondeo); IRQ 39 deshabilitada en NVIC | 115200 8N1, FIFO TX/RX activas, watermarks 0, sin interrupciones de periférico |
| Base de tiempo | SysTick | — | núcleo 48 MHz | SysTick, prioridad mínima (7 con 3 bits) | recarga 47 999 → 1 kHz |
| Touch | TSI0 ch3 / P1_3 | P1_3 | **ninguno** | no | **no se inicializa ni se configura**; `fsl_tsi_v6` no se copia |
| DWT CYCCNT | núcleo | — | núcleo | no | solo diagnóstico (`g_loop_max_cycles`) |

En Renode, la suite verifica con `Comprobar Relojes` que el firmware no toca ningún
periférico sin reloj o en reset.

## Memoria

Presupuesto de NFR-001-6: flash ≤ 32 KB; RAM estática (`.data` + `.bss`, sin pila ni heap)
≤ 8 KB. Lo hace cumplir `cmake/check_size.cmake` en cada build, debug y release.

| Concepto | Flash (Release `-O2`) | Flash (Debug `-O0`) | RAM estática |
|---|---|---|---|
| Vectores (16 + 156) × 4 B | 0,7 KB | 0,7 KB | — |
| Startup + `SystemInit` | 0,4 KB | 0,6 KB | `SystemCoreClock` 4 B |
| `fsl_clock`/`fsl_reset` (funciones usadas, con `--gc-sections`) | 1,5 KB | 3 KB | — |
| `fsl_lpuart` + `fsl_lpflexcomm` + `fsl_gpio` + `fsl_common` | 2 KB | 4 KB | ~0,2 KB (tablas de handlers de FlexComm) |
| Aplicación + drivers propios | 2,5 KB | 5 KB | anillos 256 + 512 B, `line_reader` 67 B, `house` ~24 B, estadísticas 16 B ≈ 0,9 KB |
| libc (`memcpy`, `memset`, `strlen`) | 0,3 KB | 0,3 KB | — |
| **Total estimado** | **≈ 7,5 KB** | **≈ 14 KB** | **≈ 1,2 KB** |

- Heap: `__heap_size__ = 0` (no se usa `malloc` ni stdio). Pila: `__stack_size__ = 0x800`
  (2 KB). La pila más honda es `main` → `command_parse` (búfer de 64 B + `command_t` de 40 B)
  → `house_on_command` (búfer de texto de 64 B) ≈ 400 B. El MSPLIM de la referencia detecta
  desbordes.
- `check_size.cmake` calcula la flash como la suma de las secciones cargadas en FLASH
  (`.isr_vector`, `.text`, `.ARM.*`, `*_array`, y el LMA de `.data`), y la RAM estática como
  `.data` + `.bss`, a partir de `arm-none-eabi-size -A`. **No** usa el formato Berkeley,
  que suma `.heap`/`.stack` (NOLOAD) a `bss`.

## Manejo de errores

| Fallo | Detección | Reacción |
|---|---|---|
| FRO_HF no arranca | `BOARD_InitClocks()` devuelve false | se queda en FRO_12M; `leds_init`; `fatal_error()` (rojo a ~4 Hz) |
| SysTick no configurable | `tick_init()` false (no debería ocurrir: 47 999 < 2^24) | `fatal_error()` |
| LPUART4 no inicializa | `console_init()` false | `fatal_error()`: la consola no está disponible, solo se puede avisar por LED |
| Overrun RX | `STAT[OR]` en `console_service` | se limpia (W1C), `rx_overrun++`; los bytes perdidos invalidan como mucho la línea en curso |
| Ruido/trama/paridad | `STAT[NF/FE/PF]` | se limpian, `rx_errors++`; el dato se entrega tal cual (como mucho genera un comando inválido) |
| Anillo RX lleno | `byte_ring_put` false | byte descartado, `rx_dropped++` |
| Anillo TX lleno | `console_write_line` false | línea descartada, `tx_dropped++`. No ocurre en el diseño gracias a la contrapresión (ver Temporización) |
| Línea > 64 B | `LINE_TOO_LONG` | reposo: `err comando desconocido: <1.ª palabra>`; ventana: `Error bloque inminente` |
| Byte `0x00` (break) | `line_reader` | se descarta |
| `assert` del SDK (Debug) | `__assert_func` propio | `fatal_error()` |
| HardFault | `HardFault_Handler` propio | `fatal_error()` (el resto de excepciones sigue en `Default_Handler` de la startup copiada) |
| TSI | no se usa | no puede bloquear el arranque (REQ-001-08) |

No hay watchdog: no lo pide ningún REQ (simplicidad). Las estadísticas de `console_stats_t`
quedan disponibles para el depurador en HIL; no se imprimen para no alterar el protocolo.

## Build

### CMake (raíz)

- `project(casa_inteligente VERSION <de VERSION> LANGUAGES C ASM)`. El nombre del proyecto es
  el `FW_NAME` del banner.
- `mcu_options` (INTERFACE): `-mcpu=cortex-m33 -mthumb -mfpu=fpv5-sp-d16 -mfloat-abi=hard`,
  `CPU_MCXN947VDF_cm33_core0`, `-ffunction-sections -fdata-sections -fno-common
  -ffreestanding -fno-builtin`, Debug `-O0 -g3`, Release `-O2 -g`; `NDEBUG` en Release.
- `mcux_sdk` (STATIC): `system_MCXN947_cm33_core0.c fsl_clock.c fsl_reset.c fsl_common.c
  fsl_common_arm.c fsl_gpio.c fsl_lpflexcomm.c fsl_lpuart.c`. Flags `-Wall -Wextra`, sin
  `-Werror` (código de terceros, no se modifica). Si algún archivo NXP da warnings, se
  suprimen con `set_source_files_properties(... COMPILE_OPTIONS -Wno-<x>)` y se documenta en
  el README. El job de CI falla ante cualquier `warning:` en el log (NFR-001-7).
- Función `casa_executable(<target> <tick_ms>)`:
  - fuentes: `src/main.c src/fault.c src/version.c src/drv/*.c src/lib/*.c src/app/*.c
    board/board.c startup/startup_mcxn947.c`
  - `target_compile_definitions(<target> PRIVATE HOUSE_TICK_MS=<tick_ms>U)`
  - código propio: `-Wall -Wextra -Wshadow -Wundef -Wdouble-promotion
    -Werror=implicit-function-declaration -Werror`
  - include: `src`, `board`, `startup`, `${CMAKE_BINARY_DIR}/generated`
  - enlace: `-T linker/MCXN947_cm33_core0_flash.ld --specs=nano.specs -Wl,--gc-sections
    -Wl,--print-memory-usage -Wl,-Map=<target>.map -Wl,--no-warn-rwx-segments
    -Wl,--defsym=__heap_size__=0 -Wl,--defsym=__stack_size__=0x800
    -Wl,--undefined=g_fw_version`
  - POST_BUILD: `.hex`, `.bin`, `arm-none-eabi-size` y
    `cmake -DELF=... -DSIZE=... -DFLASH_MAX=32768 -DRAM_MAX=8192 -P cmake/check_size.cmake`
- Targets:
  - `casa_inteligente` → `casa_executable(casa_inteligente 1000)`: el que se
    flashea y se publica.
  - `casa_inteligente_fast` → `(casa_inteligente_fast 100)`: **solo para Renode**. No se
    publica en releases.
- No hay `syscalls.c`: sin stdio, newlib-nano no necesita stubs. Si el enlace pidiera alguno
  (por ejemplo `_sbrk`), se añade `src/syscalls.c` mínimo y se justifica en el PR.

### Presets

`CMakePresets.json` versión 7 con `debug` (`build/debug`) y `release` (`build/release`),
generador Ninja y toolchain `cmake/arm-none-eabi.cmake`. Sin `include` ni `inherits` de
entorno (NFR-001-8).

### Unit tests (host)

- `tests/CMakeLists.txt`, proyecto independiente: `cmake -S tests -B build/tests -G Ninja &&
  cmake --build build/tests && ctest --test-dir build/tests --output-on-failure`.
- Unity v2.6.0 por `FetchContent` con
  `URL https://github.com/ThrowTheSwitch/Unity/archive/refs/tags/v2.6.0.tar.gz` y
  `URL_HASH SHA256=<calculado en T1.4>`. Es una dependencia fijada por versión y hash
  (NFR-001-8); el tag de git de la referencia es mutable.
- Fuentes bajo prueba: `src/app/*.c` y `src/lib/*.c` (nunca `src/drv`, `board` ni `sdk`). El
  include es `src/`, así que un `#include "fsl_..."` en la lógica no compila en el host y esa
  separación queda garantizada.
- Flags: `-std=c11 -Wall -Wextra -Werror`. Opción `TESTS_SANITIZE` (OFF por defecto, ON en CI
  Linux) → `-fsanitize=address,undefined -fno-omit-frame-pointer`. Detecta desbordes de búfer
  en el parser y en `line_reader` (NFR-001-4).
- Targets: `test_byte_ring`, `test_text_norm`, `test_line_reader`, `test_rooms` (incluye
  `boot_sequence`), `test_command`, `test_house` (con `HOUSE_TICK_MS=1000`) y
  `test_house_tick100` (el mismo `test_house.c` con `-DHOUSE_TICK_MS=100U`; los tests
  expresan los tiempos como múltiplos de `HOUSE_TICK_MS`).
- Convención de nombres: `test_REQ_001_05_rejects_ocupado_in_window`, etc.
  `scripts/check_req_tags.sh` (CI-02) exige REQ-001-02..10: falla si falta la definición de
  alguna función `test_REQ_001_NN_*` en `tests/*.c` (REQ-001-12). REQ-001-01, -11 y -12 no se
  exigen ahí porque se verifican en Renode, revisión y CI.

### CI (`.github/workflows/ci.yml`)

| Job | Pasos | Falla si |
|---|---|---|
| `unit-tests` | Ninja; configurar con `-DTESTS_SANITIZE=ON`; build; `ctest` (JUnit); `scripts/check_req_tags.sh`; resumen | algún test o la comprobación de etiquetas falla |
| `build` | toolchain 14.2.Rel1; presets debug y release con el log capturado (`tee`); `grep 'warning:'` sobre los dos logs; `check_size` (POST_BUILD); `scripts/check_repo_hygiene.sh <los 4 .elf>` (CI-04, CI-05 y, tras T3.3, CI-06); resumen de tamaños; artefacto `firmware-casa_inteligente` con `.elf/.bin/.hex/.map` de `casa_inteligente` y `casa_inteligente_fast.elf`, de debug y release | warnings, tamaño, rutas externas, TSI o IRQ extra |
| `renode-tests` (needs build) | descarga el artefacto del job `build` (mismos `.elf`); Renode 1.17.1 (caché + SHA-256), Python 3.12, `cmake -P cmake/get_sim.cmake`, `renode-test renode/tests/*.robot` con `SIM_DIR`/`SIM_ELF_DIR=build/debug`; `timeout-minutes: 15`; artefacto `renode-test-results` | cualquier caso falla |
| `release` (needs los tres) | igual que la referencia (semantic-release; `build-release.sh` publica solo `casa_inteligente`) | — |

#### Comprobaciones de CI (IDs usados en la matriz)

| ID | Dónde | Qué comprueba | Cubre |
|---|---|---|---|
| CI-01 | job `build` | el firmware compila desde un checkout limpio del repo en un runner que **no** tiene `frdm_mcxn947_baremetal` ni ningún otro repo de `D:\MCU` | REQ-001-01, REQ-001-12, NFR-001-8 |
| CI-02 | job `unit-tests` | `scripts/check_req_tags.sh`: cada `REQ-001-02` … `REQ-001-10` tiene al menos una **definición** de función `test_REQ_001_NN_*` en `tests/*.c` (las menciones en comentarios no cuentan) | REQ-001-12 |
| CI-03 | job `build` | ningún `warning:` en los logs de debug y release | NFR-001-7 |
| CI-04 | `scripts/check_repo_hygiene.sh` | `git grep -i -E '[A-Za-z]:[\\/]+MCU|frdm_mcxn947_baremetal|TestMCXN947_Zephyr_LED'` sobre todos los archivos versionados salvo `docs/` y el propio script → vacío (sin rutas externas) | REQ-001-01, NFR-001-8 |
| CI-05 | `scripts/check_repo_hygiene.sh` | sin `fsl_tsi*` en el árbol versionado; sin `tsi` (sin distinguir mayúsculas) en `src/`, `board/` ni `CMakeLists.txt`; y sin símbolos `*tsi*` en los 4 ELF (`arm-none-eabi-nm`), **salvo** los `*_IRQHandler`: el startup de NXP, copiado sin cambios, define `TSI_*_IRQHandler` como alias weak de la tabla de vectores (excepción decidida por el orquestador en H1) | REQ-001-08 |
| CI-06 | `scripts/check_repo_hygiene.sh` (**pendiente, T3.3**) | `git grep -n -E 'EnableIRQ|TransferCreateHandle' -- src board` → vacío (ninguna IRQ además de SysTick) | NFR-001-6 |
| CI-07 | POST_BUILD de cada `.elf` | `cmake/check_size.cmake`: flash ≤ 32 KB y `.data` + `.bss` ≤ 8 KB | NFR-001-6 |

## Estrategia de pruebas

### Cómo se prueba la ventana de 30 s sin alargar el CI (R-2)

1. **Unit tests**: el tiempo se inyecta (`now_ms`), así que 30 s de lógica se prueban en
   microsegundos. Se cubren los plazos exactos (999/1000 ms), el error acumulado, el desborde
   de `uint32_t` y la recuperación cuando vencen varios plazos a la vez.
2. **Renode con `casa_inteligente_fast.elf`** (`HOUSE_TICK_MS=100`): las 30 líneas y `listo`
   llegan en 3 s virtuales. Se usa en todos los escenarios funcionales (ocupación, bloqueo,
   `free` en ventana, touch, robustez). Los criterios con duración se escalan ×0,1: "35 s sin
   `cuenta`" pasa a 3,5 s.
3. **Renode con `casa_inteligente.elf` real**: una suite (`window_30s.robot`, ≈ 37 s
   virtuales) verifica la ventana completa de 30 s con marcas de tiempo virtuales: cada
   separación 1000 ± 50 ms, deriva en `cuenta 30` ≤ 100 ms, rechazo a 29,9 s, `listo` y LED
   mantenido 5 s. Así se cumple el requisito de "al menos un escenario con 30 s reales de
   tiempo simulado" (REQ-001-12).
4. **HIL** con `tests/hil/hil_console.py` (pyserial, marcas de tiempo del host; T3.4) para el
   30 s ± 0,5 s en placa. En H2 ya se midió 29,98 s desde el PC.

### Integración con MCXN947_Visual_SIM

- `sim.json` (`repo`, `version` = `1.0.0`, `sha256`) → `cmake/get_sim.cmake` descarga
  `mcxn947-visual-sim-v1.0.0.tar.gz` del release de GitHub, verifica el SHA-256 y lo extrae en
  `build/sim`. Lo hace igual en local (`renode/run_tests.ps1`) y en CI. No hay rutas a otros
  repos. `SIM_DIR` se puede apuntar a un clon local **solo** para desarrollar el simulador
  (documentado y no usado en CI).
- Las suites importan `%{SIM_DIR}/renode/robot/frdm_mcxn947.resource` y usan sus palabras
  clave: `Crear Placa ${BUILD_DIR}${/}casa_inteligente[_fast].elf`, `Conectar Consola`,
  `Comando`, y `Terminar Prueba` en el Test Teardown. Este último ejecuta
  `Comprobar Relojes`: ningún acceso a periféricos sin reloj.
- Modelos que se usan: `lpuart4` (`NXP_LPUART`, FIFO de 8), `gpio0.led_red`,
  `gpio0.led_green`, `gpio1.led_blue`, `tsi0 Touch 3 true`. SysTick simulado fijo a 48 MHz:
  coincide con `BOARD_CORE_CLK_HZ`. **No cambiar el reloj del núcleo** sin cambiar el
  simulador.
- Pautas para los tests (test-engineer):
  - Respuestas exactas con `Wait For Line On Uart  ^Error bloque inminente$  treatAsRegex=true`,
    porque por defecto la coincidencia es por subcadena.
  - Bytes no ASCII (UTF-8, Latin-1): enviarlos byte a byte con
    `Execute Command  sysbus.lpuart4 WriteChar 0xC3` y terminar con `0x0D`. No conviene fiarse
    de la codificación de `Write Line To Uart`.
  - Silencio: `Should Not Be On Uart  cuenta  timeout=<s>`.
  - LEDs: `Create LED Tester`, `Assert LED State` y `Assert And Hold LED State` para "se
    mantiene N s".
  - Tiempos (patrón validado en `boot.robot` con Renode 1.17.1, cierra RK-6): las esperas
    (`Wait For Line On Uart`, `Wait For Next Line On Uart`, `Assert LED State`) se llaman con
    `pauseEmulation=true`, de modo que la emulación queda detenida justo en el evento, y
    luego se lee el reloj virtual con la palabra clave `Tiempo Virtual` (analiza
    `machine GetTimeSourceInfo`, campo `Elapsed Virtual Time`). Nunca medir con el reloj del
    host. Las suites nuevas **copian** las palabras clave `Tiempo Virtual`, `LED En Instante`,
    `Solo Encendido`, `Todos Apagados` y `Pasar El Arranque` de `boot.robot` (o las mueven a
    `renode/tests/common.resource` si las usan tres suites; decisión del test-engineer, sin
    cambiar su semántica).
  - Enviar algo en un instante exacto: con la emulación en pausa tras el evento de
    referencia, `Execute Command  emulation RunFor "<s>"` y después escribir. Ejemplo para
    29,9 s: pausa en `cuenta 29` → `RunFor "0.9"` → enviar `ocupado sala`.
  - El modelo de LED del simulador arranca **encendido** (pin a 0 en reset, activo en bajo)
    hasta que `leds_init()` configura los pines: no comprobar LEDs antes de haber pasado el
    arranque (`Pasar El Arranque`).
  - Silencio: además de `Should Not Be On Uart`, comprobar con `Tiempo Virtual` antes y después
    que la ventana de silencio duró de verdad lo pedido (guarda de RN-02 en `boot.robot`).
  - Si el job de Renode supera 10 min (la CPU simulada no duerme, RK-2), añadir tras
    `Crear Placa` `Execute Command  cpu PerformanceInMips 48`. Así se ejecutan menos
    instrucciones por segundo virtual, sin afectar a SysTick ni a la UART simulada. Con los
    datos de H1/H2 (job de ~1 min con `boot.robot` de ~35 s) no se espera necesitarlo.

### Casos Renode (RN)

Escala del `.elf` fast: 1 "tick" = 100 ms; la ventana dura 3 s y "35 s sin `cuenta`" pasa a
3,5 s. Las latencias (≤ 50 ms) y la permanencia de LEDs **no** se escalan. "Envío" = línea
terminada en `\r` salvo que se indique otra cosa.

| ID | Suite / `.elf` | Escenario y criterio de paso | REQ/NFR |
|---|---|---|---|
| RN-01, RN-01b, RN-01c, RN-02 | `boot.robot` / real | ya implementados en H1 (secuencia R→G→B, banner, `ready`, TSI sin inicializar, toque sin efecto en reposo vacío) | REQ-001-01, -08 |
| RN-10 | `window_30s.robot` / real | `ocupado sala` → `ok sala` (t0 = instante de `ok`). 30 líneas `cuenta 1..30` exactas (regex `^cuenta N$`), en orden, sin otras líneas en medio; `cuenta N` en t0 + N s ± 50 ms; separaciones 1000 ± 50 ms; `cuenta 30` en t0 + 30 s ± 100 ms; la siguiente línea es `listo` y llega ≤ 10 ms después. Durante la ventana: pausa en `cuenta 29`, `RunFor "0.9"`, `ocupado comedor` → `Error bloque inminente`, azul sigue encendido y la cadencia no cambia. Tras `listo`: azul encendido y mantenido 5 s (`Assert And Hold LED State`), sin nuevas líneas; después `ocupado sala` → `ok sala` | REQ-001-04, -05, -06, NFR-001-2 |
| RN-11 | `window_30s.robot` / real | latencia en el `.elf` real: para `ok`, `Error bloque inminente`, `Liberado` y `err comando desconocido: x`, (instante de la respuesta − instante de envío) ≤ 50 ms; el cambio de LED, con `Assert LED State timeout=0.05` | NFR-001-3 |
| RN-20 | `commands.robot` / fast | `ocupado cocina` → `ok cocina` ≤ 50 ms; rojo on, verde y azul off (`Solo Encendido`) | REQ-001-02, -03 |
| RN-21 | fast | `OCUPADO   Sala  ` → `ok sala`; tras `listo`, `Ocupado\tCOMEDOR` → `ok comedor`; tras `listo`, `ocupado cocina` con fin `\n` y con `\r\n` → `ok cocina` en cada caso, sin líneas vacías extra de respuesta | REQ-001-02 |
| RN-22 | fast | byte a byte (`WriteChar`): `ocupado s` `C3 A1` `la` → `ok sala`; tras `listo`, `OCUPADO COC` `C3 8D` `NA` → `ok cocina`; tras `listo`, `fr` `C3 A9 C3 A9` → `Liberado` y LEDs off; `ocupado sal` `E1` → `err habitacion desconocida: ` seguido del byte tal cual (comprobar solo el prefijo), sin cambio de LEDs | REQ-001-10 |
| RN-23 | fast | en reposo vacío: `ocupado`, `ocupado cocina sala` → `err uso: ocupado <cocina|sala|comedor>`; `ocupado garaje` → `err habitacion desconocida: garaje`; `led r 1` → `err comando desconocido: led`; `PING` → `err comando desconocido: ping`; línea vacía y `   ` → ninguna línea en 0,5 s; los tres LEDs siguen apagados | REQ-001-02, -07 |
| RN-24 | fast | `ocupado sala`, esperar `listo`, `ocupado comedor`: azul off y verde on, rojo off, y en ningún muestreo hay dos LEDs encendidos (muestrear cada 1 ms durante 50 ms como RN-01c); esperar `listo`, `ocupado comedor` → `ok comedor`, verde sigue encendido (`Assert And Hold LED State true` 0,2 s) y la siguiente línea es `cuenta 1` | REQ-001-03 |
| RN-25 | fast | con ventana de `cocina`: `ocupado sala`, `hola`, `ocupado`, `xyz`, `ocupado comedor` seguidos → 5 líneas `^Error bloque inminente$`; línea vacía → nada; las `cuenta` siguen sin saltos; tras `listo` solo rojo encendido y ninguna línea extra en 0,5 s; luego `ocupado sala` → `ok sala` | REQ-001-05, NFR-001-1 |
| RN-26 | fast | reposo con `comedor` ocupado (tras `listo`): `free` → `Liberado` ≤ 50 ms y los tres LEDs off ≤ 50 ms | REQ-001-09 |
| RN-27 | fast | ventana de `cocina`, pausa en `cuenta 12`: `FREE` → `Liberado`, rojo off; ninguna línea `cuenta`/`listo` en 3,5 s; `ocupado sala` → `ok sala` y la siguiente línea es `cuenta 1` | REQ-001-09 |
| RN-28 | fast | tras el arranque: `Free` → `err sin ocupacion`, LEDs sin cambio; `ocupado sala`, `listo`, `free` → `Liberado`, `free` → `err sin ocupacion` | REQ-001-09 |
| RN-29 | fast | reposo con `cocina` (tras `listo`): `free cocina` → `err uso: free`, rojo sigue; nueva ventana de `cocina`: `free cocina` → `Error bloque inminente`, rojo sigue y la cuenta continúa | REQ-001-09 |
| RN-30 | fast | reposo con `cocina` ocupada (tras `listo`): `tsi0 Touch 3 true` → ninguna línea en 1 s (con guarda de duración) y rojo mantenido 1 s; soltar; repetir el toque durante una ventana: la cadencia de `cuenta` no cambia | REQ-001-08 |
| RN-31 | fast | en ventana: 100 caracteres `a` + `\r` en un único `Write To Uart`/bucle de `WriteChar` → exactamente un `Error bloque inminente`; tras `listo`, `ocupado sala` → `ok sala`. En reposo: línea de 70 B (`abcdefghij` × 7) → `err comando desconocido: ` + los primeros 32 caracteres de la 1.ª palabra | NFR-001-4 |
| RN-32 | fast | latencia ≤ 50 ms (como RN-11) para `ok`, `Error bloque inminente`, `Liberado`, `err sin ocupacion`, `err uso: free` | NFR-001-3 |

Todos los casos terminan con `Terminar Prueba` (incluye `Comprobar Relojes`).

### Matriz de trazabilidad

Tipos: **UT** unit (PC), **RN** Renode (fast = `casa_inteligente_fast.elf`, real =
`casa_inteligente.elf`), **HIL** placa, **CI** comprobación del pipeline, **REV** revisión del PR.

| REQ/NFR | Tipo | Caso(s) |
|---|---|---|
| REQ-001-01 banner y repo nuevo | RN real | RN-01 `boot.robot`: `casa_inteligente v` y luego `ready` en ≤ 3 s virtuales |
| | CI | CI-01: el job `build` parte de un checkout limpio sin `frdm_mcxn947_baremetal`; CI-04 `check_repo_hygiene.sh` sin rutas externas |
| | HIL | HIL-01: banner y `ready` ≤ 3 s tras el reset |
| REQ-001-02 `ocupado` | UT | `test_command`: `REQ_001_02_*` (`ocupado cocina`, `OCUPADO   Sala  `, `Ocupado COMEDOR`, tabs, sin argumento, 2 argumentos, `garaje`); `test_house`: respuesta `ok <hab>` / errores sin cambiar el LED; `test_line_reader`: `\r`, `\n`, `\r\n` |
| | RN fast | RN-20, RN-21, RN-23 |
| REQ-001-03 LED, una a la vez | UT | `test_rooms` `REQ_001_03_room_led_mapping`; `test_house`: `show_room` con la nueva habitación, re-ocupar la misma habitación abre una ventana nueva desde `cuenta 1` |
| | RN fast | RN-20 (rojo on, verde y azul off), RN-24 (sala → comedor: azul off, verde on, rojo off; comedor → comedor) |
| | REV + HIL | `leds_show_only` apaga antes de encender; HIL-02 los 3 colores |
| REQ-001-04 contador 30 s | UT | `test_house` `REQ_001_04_*`: `cuenta k` exactamente en `k*TICK`, nada en `k*TICK-1`, 30 líneas + `listo` en la misma llamada, recuperación de varios plazos, desborde de `uint32_t`, rechazo en 29 900 ms y aceptación tras `listo`; `test_house_tick100` |
| | RN real | RN-10 `window_30s.robot`: 30 líneas en orden, `cuenta N` en N s ± 50 ms, separaciones 1000 ± 50 ms, deriva ≤ 100 ms, `listo` inmediato |
| | HIL | HIL-03: 30 s ± 0,5 s con `hil_console.py` (marcas del host) o cronómetro. Medida preliminar de H2: 29,98 s desde el PC |
| REQ-001-05 bloqueo | UT | `test_house` `REQ_001_05_*`: texto exacto (22 caracteres), LED y `count` sin cambios, 5 comandos → 5 errores sin efectos posteriores, línea vacía sin respuesta, línea > 64 B → error |
| | RN fast | RN-25; RN-10 (real) para "no altera la cadencia" |
| REQ-001-06 LED tras la ventana | UT | `test_house` `REQ_001_06_led_kept_after_listo` (ninguna llamada a `show_room` al emitir `listo`) |
| | RN real | RN-10: `Assert And Hold LED State true` 5 s tras `listo` |
| | HIL | HIL-03 |
| REQ-001-07 comandos desconocidos | UT | `test_command` `REQ_001_07_*` (`led r 1` → `CMD_ERR_UNKNOWN_CMD` con arg `led`, `ping`, `help`, línea en blanco → `CMD_EMPTY`); `test_house`: texto `err comando desconocido: led` |
| | RN fast | RN-23 |
| REQ-001-08 arranque y touch | UT | `test_rooms` `REQ_001_08_boot_sequence_order_and_timing` (R, G, B; 150 ≤ on_ms ≤ 500; total + banner ≤ 3 s) |
| | RN real | RN-01 (R → G → B, cada uno entre 150 y 500 ms, luego todos apagados, luego el banner), RN-02 (LEDs apagados hasta el primer reporte) |
| | RN fast | RN-30: con cocina ocupada en reposo, `tsi0 Touch 3 true` → 1 s sin líneas y LEDs sin cambio |
| | CI | CI-05: `fsl_tsi*` ausente del árbol, `tsi` ausente de `src/`, `board/` y `CMakeLists.txt`, ningún símbolo `*tsi*` en los ELF salvo los `*_IRQHandler` weak del startup |
| | HIL | HIL-04: secuencia visible; tocar el pad no hace nada |
| REQ-001-09 `free` | UT | `test_command` `REQ_001_09_*` (`free`, `FREE`, `  free  `, `free cocina`); `test_house` `REQ_001_09_*`: reposo con ocupación → `Liberado` + `show_room(NONE)`; en ventana → `Liberado`, sin más `cuenta`/`listo` aunque pasen 35×TICK, `ocupado sala` posterior → `cuenta 1`; sin ocupación → `err sin ocupacion`; doble `free`; `free cocina` en reposo → `err uso: free` y en ventana → `Error bloque inminente` |
| | RN fast | RN-26, RN-27, RN-28, RN-29 |
| | HIL | HIL-05 |
| REQ-001-10 mayúsculas y tildes | UT | `test_text_norm` `REQ_001_10_*` (vectores de bytes: las 10 secuencias UTF-8, `C3` al final, `C3 B1` (ñ) sin cambios, Latin-1 `E1` sin cambios, longitud resultante); `test_command`: `ocupado s\xC3\xA1la` → sala, `fr\xC3\xA9\xC3\xA9` → free, `sal\xE1` → `CMD_ERR_UNKNOWN_ROOM`; el arg devuelto está normalizado |
| | RN fast | RN-22 (envío byte a byte) |
| REQ-001-11 plataforma propia | REV | REV-01: árbol con `sdk/`, `startup/`, `linker/`, `board/`; cabeceras BSD-3 intactas; versión del SDK en el README; nada copiado de `src/` ni `examples/` |
| | HIL | HIL-01: flasheo y arranque en frío sin depurador |
| REQ-001-12 build, tests y CI | CI | pipeline con `unit-tests`, `build`, `renode-tests`; CI-01; CI-02 `check_req_tags.sh`; `get_sim.cmake` con `sim.json`; verde en `main` |
| NFR-001-1 superloop ≤ 5 ms | REV + HIL | sin esperas fuera del arranque (REV-02); HIL-08: `g_loop_max_cycles` / 48 ≤ 300 µs tras una sesión con pegado de texto |
| | RN fast | indirecto: RN-31 y RN-25 (la recepción sigue durante la ventana) |
| NFR-001-2 precisión | UT | `test_house` (plazos absolutos, sin acumulación) |
| | RN real | RN-10 (± 50 ms por línea, ± 100 ms total, en tiempo virtual) |
| | HIL | HIL-03 (± 0,5 s; ver O-6 sobre ± 100 ms en placa) |
| NFR-001-3 latencia ≤ 50 ms | RN real + fast | RN-11 (real) y RN-32 (fast): marca virtual de la respuesta − instante de envío ≤ 50 ms para `ok`, `Error bloque inminente`, `Liberado`, `err ...`; LED con `Assert LED State timeout=0.05` |
| NFR-001-4 robustez UART | UT | `test_line_reader` (> 64 B → `LINE_TOO_LONG` sin desbordar; 1000 bytes sin fin de línea), `test_byte_ring` (lleno/vacío, sin sobrescribir), `test_command` (línea larga en reposo → arg = 1.ª palabra truncada a 32), ASan/UBSan |
| | RN fast | RN-31: 100 caracteres seguidos + `\r` en ventana → un `Error bloque inminente`; tras `listo`, `ocupado sala` → `ok sala`; línea de 70 B en reposo → `err comando desconocido: ...` |
| | HIL | HIL-06: pegar 100 caracteres (y un bloque de 300) durante la ventana con el terminal real; la placa sigue respondiendo y `rx_overrun` no deja la consola sorda. **Solo en HIL** se ejerce el overrun real (RK-1) |
| NFR-001-5 testeabilidad | CI + REV | `tests/` compila `src/app` y `src/lib` con el gcc del host (no se puede incluir el SDK); tiempo inyectado en `house` |
| NFR-001-6 recursos e IRQ | CI | CI-07 `check_size.cmake` (≤ 32 KB / ≤ 8 KB) en debug y release; CI-06 sin `EnableIRQ` (pendiente, T3.3) |
| NFR-001-7 sin warnings | CI | `-Werror` en código propio + CI-03 (`grep warning:` en los logs del job `build`) |
| NFR-001-8 autocontención | CI | CI-01 (checkout limpio en un runner sin otros repos); CI-04; Unity y el simulador fijados por hash |

Casos HIL (checklist `tests/hil/HIL-001.md`, lo ejecuta test-engineer en H3).

Entorno HIL usado en H1/H2 (se documenta en `HIL-001.md`):

- Probe: MCU-Link de la placa con firmware J-Link, J-Link Software **V9.80**. Flasheo con
  J-Link Commander (`JLink.exe -device MCXN947_M33_0 -if SWD -speed 4000 -autoconnect 1
  -CommandFile <script>` con `loadfile <hex>`, `r`, `g`, `qc`; el nombre de dispositivo, el
  mismo que en H1/H2). Se flashea el `casa_inteligente.hex` de **release** del artefacto de
  CI del commit probado (o del release `-dev.N`) y se anota el banner.
- Consola: VCOM del MCU-Link en **COM6**, 115200 8N1, sin control de flujo, eco local activado
  en el terminal (O-2).
- Envío de bytes no ASCII (tildes, Latin-1): **no** escribir tildes literales en scripts de
  PowerShell: PowerShell 5.1 lee los `.ps1` sin BOM como ANSI (Windows-1252) y envía bytes
  distintos de los esperados. Regla: los scripts HIL son ASCII puro y construyen los bytes
  explícitamente (`[byte[]](0x6F,…,0xC3,0xA1,…,0x0D)` o
  `[Text.Encoding]::UTF8.GetBytes("s" + [char]0x00E1 + "la")` en PowerShell; `b"s\xc3\xa1la\r"`
  en Python). Se recomienda `tests/hil/hil_console.py` (pyserial, Python 3) para HIL-03, HIL-06
  y HIL-07.
- Lectura de variables de diagnóstico sin parar el núcleo: dirección con
  `arm-none-eabi-nm <elf> | grep -E 'g_loop_max_cycles|s_stats'` (`s_stats` es el
  `console_stats_t` estático de `console.c`) y `mem32 <dir> 1` / `mem32 <dir> 4` en J-Link
  Commander con el firmware en marcha.

| ID | Qué |
|---|---|
| HIL-01 | flashear con J-Link, cerrar la sesión de J-Link (ninguna sesión de depuración activa; el MCU-Link sigue conectado como VCOM), power-cycle por USB con el terminal abierto en COM6: secuencia R/G/B, banner `casa_inteligente v…`, `ready` ≤ 3 s |
| HIL-02 | `ocupado cocina/sala/comedor`: color correcto, un solo LED |
| HIL-03 | ventana completa: intervalo entre la recepción de `ok <hab>` y la de `cuenta 30` = 30 s ± 0,5 s (marcas de `hil_console.py`; anotar también el error frente a ± 100 ms, O-6); LED mantenido 5 s tras `listo` |
| HIL-04 | tocar el pad en reposo y en ventana: sin efecto |
| HIL-05 | `free` en reposo, en ventana (cuenta 12) y sin ocupación; `free cocina` |
| HIL-06 | pegar 100 y 300 caracteres durante la ventana; después, `ocupado sala` tras `listo` → `ok sala` |
| HIL-07 | `ocupado sála` desde un terminal UTF-8 (por ejemplo, Tera Term o PuTTY en UTF-8) |
| HIL-08 | tras HIL-06, leer con `mem32` `g_loop_max_cycles` (÷ 48 = µs; objetivo ≤ 300 µs) y `s_stats` (`rx_overrun`, `rx_errors`, `rx_dropped`, `tx_dropped`) y anotarlos |

## Decisiones (ADR)

### ADR-01: UART por sondeo, sin bloquear, con anillos RX/TX

- **Contexto**: NFR-001-6 solo permite la IRQ de la base de tiempo (o una IRQ de RX
  justificada). La FIFO de hardware es de 8 bytes (694 µs a 115200). La consola de referencia
  bloquea en TX y nunca limpia OR (R-1).
- **Opciones**: (a) sondeo RX + TX bloqueante, como la referencia: overrun garantizado al
  pegar texto mientras se imprime; (b) IRQ de RX + anillo + TX bloqueante: añade una IRQ que
  hay que justificar, y las líneas largas siguen bloqueando el lazo hasta unos 5 ms; (c)
  sondeo en ambos sentidos sin bloquear, con anillos en RAM.
- **Decisión**: (c), con limpieza explícita de OR/FE/NF/PF y como mucho una línea por vuelta.
- **Consecuencias**: una sola ISR; vuelta de lazo de unos 100 µs; +768 B de RAM. El lazo no
  puede usar `__WFI`. Hay que vigilar que ninguna tarea futura del lazo supere unos 600 µs.

### ADR-02: SysTick a 1 kHz con plazos absolutos

- **Contexto**: NFR-001-2 pide ± 50 ms por línea y ± 100 ms en total, sin deriva.
- **Opciones**: contador relativo ("1000 ms desde la última línea", que acumula el retraso
  de cada vuelta); CTIMER/OSTIMER (otra IRQ u otro driver); SysTick con plazos absolutos.
- **Decisión**: SysTick a 1 kHz (`SystemCoreClock/1000`) y `cuenta k` a
  `start + k*HOUSE_TICK_MS`.
- **Consecuencias**: el error no se acumula; los cálculos son modulares. La exactitud en
  placa queda ligada al oscilador FRO_HF (O-6). Renode simula SysTick a 48 MHz, igual que la
  placa.

### ADR-03: periodo configurable en compilación y `.elf` "fast" para Renode

- **Contexto**: R-2 (cada escenario dura 30 s o más) y REQ-001-12 (al menos un escenario de 30 s
  reales).
- **Opciones**: (a) todos los escenarios con 30 s; (b) un comando de depuración para cambiar
  el periodo (prohibido: REQ-001-07 y fuera de alcance); (c) una macro de compilación y un
  segundo ejecutable.
- **Decisión**: (c). `HOUSE_TICK_MS` (por defecto 1000) y el target `casa_inteligente_fast`
  (100 ms), compilados de las mismas fuentes en el mismo build. Una suite usa el `.elf` real.
- **Consecuencias**: el CI de Renode dura unos 40 s virtuales del `.elf` real más unos 40 s del
  fast, en lugar de unos 8 minutos virtuales. El `.elf` fast **no** se publica en releases.

### ADR-04: lógica pura con E/S por callbacks y tiempo inyectado

- **Decisión**: `house` recibe `house_io_t` (`show_room`, `write_line`) y `now_ms`.
  `command`/`text_norm`/`line_reader` trabajan con búferes y longitudes. Ningún archivo de
  `src/app` ni `src/lib` incluye el SDK.
- **Consecuencias**: el 100 % de la lógica se prueba con Unity en el PC usando espías. `main`
  queda como un pegamento delgado. El tipo `led_color_t` vive en `src/app` para que los
  drivers no obliguen a la lógica a depender de ellos.

### ADR-05: plataforma copiada de una única fuente, subconjunto mínimo

- **Decisión**: copiar del repo de referencia (commit `121de47`) solo los 8 drivers y headers
  listados. `board.c` se recorta: sin TSI ni cristal. Los `PERI_*.h` se copian enteros porque
  los exige el header del dispositivo. `mcux_include.json` no se copia.
- **Consecuencias**: una sola versión del SDK (R-5) y menos superficie de warnings. Si en el
  futuro hace falta otro periférico, se copia de la misma versión.

### ADR-06: sin stdio de newlib

- **Decisión**: sin `printf`/`snprintf`. El entero de `cuenta N` se formatea con una rutina
  propia de unas 10 líneas en `house.c`. `__assert_func` es propio. Heap 0.
- **Consecuencias**: unos 10–20 KB menos de flash en Debug (el `assert` del SDK arrastraría
  `fiprintf`) y sin stubs de syscalls.

### ADR-07: simulador fijado por `sim.json` + `get_sim.cmake`

- **Decisión**: el mismo mecanismo que la referencia: release tarball de MCXN947_Visual_SIM
  v1.0.0 con SHA-256 y descarga a `build/sim`.
- **Consecuencias**: sin rutas a otros repos (REQ-001-12). Actualizar el simulador es un PR
  que cambia `sim.json`.

### ADR-08: contrapresión de TX en lugar de descartar respuestas

- **Contexto**: con TX no bloqueante, una ráfaga de líneas cortas genera más salida de la que
  la UART puede enviar.
- **Decisión**: el lazo solo procesa una línea nueva si hay ≤ 256 B pendientes en TX. Los bytes
  de RX se siguen guardando en el anillo de 256 B.
- **Consecuencias**: ninguna respuesta se pierde en los casos de los REQ. La latencia de
  `cuenta`/respuestas queda acotada a menos de 25 ms. Ante un abuso extremo se descartan bytes
  de entrada (`rx_dropped`), nunca salida.

### ADR-09: el cristal de 24 MHz no se usa (por ahora)

- **Contexto**: la referencia solo usa el cristal como reloj del TSI, que este proyecto no usa.
- **Decisión**: el núcleo funciona con FRO_HF a 48 MHz, sin `CLOCK_SetupExtClocking`.
- **Consecuencias**: menos inicialización y menos fallos posibles. Si HIL-03 mide un error
  > 0,33 % (O-6), la contingencia es usar PLL0 desde el cristal a **48 MHz**. Con esa
  frecuencia Renode sigue siendo válido; antes hay que verificar que el simulador modela el
  lock del PLL.

### ADR-10: campo `complete` en `line_reader_t` (desviación de H2)

- **Contexto**: el contrato de `line_reader_feed` dice que, tras devolver `LINE_READY` o
  `LINE_TOO_LONG`, la línea sigue disponible hasta el siguiente `feed`, que empieza una línea
  nueva. Con los campos de r1 (`buf`, `len`, `overflow`, `last_was_cr`) el siguiente `feed` no
  puede saber si la línea ya se entregó (por ejemplo, una línea vacía entregada tiene el mismo
  estado que una línea recién empezada, y una `LINE_TOO_LONG` entregada tiene `overflow` activo).
- **Opciones**: (a) vaciar el búfer al entregar la línea, lo que rompe `line_reader_line()`;
  (b) devolver la línea por copia, cambiando la API; (c) un indicador `complete`.
- **Decisión**: (c), propuesta por firmware-dev en T2.1 y aceptada. La API pública y el
  comportamiento observable no cambian; `sizeof(line_reader_t)` crece 1 byte.
- **Consecuencias**: `test_line_reader` cubre la entrega seguida de un byte nuevo (línea
  normal, vacía y demasiado larga). Ningún llamador debe leer ni escribir `complete`.

## Plan de implementación

Responsables: **firmware-dev** (plataforma, build y firmware), **test-engineer** (unit tests,
Renode y HIL), **CI** (repo remoto, pipeline y protección de ramas). Las tareas sin
dependencia mutua de un mismo hito pueden ir en paralelo.

### Hito 1: plataforma, build y CI ("hola" en placa y en Renode, CI verde)

| ID | Responsable | Tarea / archivos | Cubre | Terminado cuando |
|---|---|---|---|---|
| T1.1 | CI | Crear `D:\MCU\casa_inteligente_mcxn947` (git init, `main`; luego `developer`); **mover** `docs/requirements/FEAT-001…md`, `backlog.md` y este `docs/design/DES-001…md` (en el mismo cambio se retiran de `frdm_mcxn947_baremetal` con un PR `docs:`); `.gitignore`; README esqueleto; crear el repo remoto según S-10 | REQ-001-01, DoD, R-6 | los documentos existen solo en el repo nuevo; el primer commit está en `main` |
| T1.2 | firmware-dev | Copiar `sdk/` (subconjunto de la tabla), `startup/`, `linker/`, `cmake/arm-none-eabi.cmake`, `cmake/version.h.in`; adaptar `board/`. Identificar y documentar en el README la **versión de release del SDK MCUXpresso** de origen y la tabla de versiones de los drivers | REQ-001-11, REQ-001-08 (sin TSI) | las cabeceras BSD-3 están intactas; no hay `fsl_tsi*`; el README indica la versión |
| T1.3 | firmware-dev | `CMakeLists.txt`, `CMakePresets.json`, `VERSION`, `cmake/check_size.cmake`; `src/drv/{tick,leds,console}`, `src/lib/byte_ring`, `src/fault.c`, `src/version.c`, `src/app/{led_color.h,boot_sequence}`, `src/main.c` "hola": secuencia, banner, `ready` y superloop con `console_service()` (sin comandos aún) | REQ-001-01, -08, NFR-001-6/-7 | `cmake --preset debug/release` compila sin warnings; tamaños dentro del presupuesto; en la placa: secuencia + banner + `ready` |
| T1.4 | test-engineer | `tests/CMakeLists.txt` (Unity por URL + hash, `TESTS_SANITIZE`), `tests/test_byte_ring.c`, `tests/test_rooms.c` (solo `boot_sequence` en H1); `sim.json`, `cmake/get_sim.cmake`, `renode/run_tests.ps1`, `renode/README.md`, `renode/tests/boot.robot` (RN-01, RN-02) | REQ-001-01, -08, -12 | `ctest` verde; `run_tests.ps1 boot` verde en local |
| T1.5 | CI | `.github/workflows/ci.yml` (4 jobs; grep de warnings; artefacto con los dos `.elf`), `pr-title.yml`, `.releaserc.json`, `package.json`, `package-lock.json`, `scripts/{set-version,build-release,check_repo_hygiene}.sh`; protección de `main`/`developer` con los checks `Unit tests`, `Build firmware` y `Renode tests (SIL)` | REQ-001-12, NFR-001-7/-8 | PR a `developer` con los 3 jobs en verde; el release `-dev.N` publica `casa_inteligente-v….elf` |
| T1.6 | test-engineer | HIL de humo: flasheo, arranque en frío sin depurador (HIL-01) | REQ-001-11 | hecho en placa; la anotación en `tests/hil/HIL-001.md` pasa a T3.4 |

**Salida H1**: CI verde en `developer` con el firmware "hola" y `boot.robot`. Si H1 supera una
iteración, avisar al PO (R-4).

**Estado H1: completado** (T1.1–T1.6, PR #1 mergeado en `developer`, CI verde). Notas:

- El target `casa_inteligente_fast` se creó ya en T1.3 (adelantado de T2.4), y el artefacto
  de CI lo incluye desde H1.
- `boot.robot` (RN-01, RN-01b, RN-01c y tres casos RN-02) pasa en ~35 s; el job Renode completo
  tarda ~1 min.
- T1.6: el HIL de humo (HIL-01) se hizo en placa con J-Link, pero `tests/hil/HIL-001.md` no
  existe todavía; T3.4 lo crea y anota ese resultado.
- La comprobación CI-06 (sin `EnableIRQ`) no se incluyó en `check_repo_hygiene.sh`; pasa a T3.3.

### Hito 2: lógica de aplicación y unit tests

| ID | Responsable | Tarea / archivos | Cubre | Terminado cuando |
|---|---|---|---|---|
| T2.1 | firmware-dev | `src/app/rooms`, `text_norm`, `line_reader`, `command` según las Interfaces | REQ-001-02, -07, -09, -10, NFR-001-4 | compila con `-Werror` en el host y en el target; sin includes del SDK |
| T2.2 | firmware-dev | `src/app/house` (FSM, plazos absolutos, textos exactos, `HOUSE_TICK_MS`) | REQ-001-03..06, -09, NFR-001-2 | cumple la tabla de estados |
| T2.3 | test-engineer | En paralelo a T2.1/T2.2, a partir de las Interfaces: `test_text_norm.c`, `test_line_reader.c`, `test_command.c`, `test_house.c` (+ target `test_house_tick100`), ampliar `test_rooms.c`; espías para `house_io_t`; nombres `test_REQ_001_xx_*` | REQ-001-02..10, NFR-001-2/-4/-5 | todos los casos de la matriz marcados UT pasan con ASan/UBSan |
| T2.4 | firmware-dev | Integrar en `main.c`: adaptadores `house_io_t`, lectura de una línea por vuelta, contrapresión, `g_loop_max_cycles`; target `casa_inteligente_fast` (hecho en T1.3) | REQ-001-02..09, NFR-001-1/-3 | en placa: protocolo de ejemplo de la FEAT reproducido a mano |
| T2.5 | CI | `scripts/check_req_tags.sh` en el job `unit-tests`; el job `build` sube `casa_inteligente_fast.elf` | REQ-001-12 | el pipeline falla si se borra un test etiquetado |

**Salida H2**: los unit tests cubren REQ-001-02..10; CI verde.

**Estado H2: completado** (T2.1–T2.5, PR #2 mergeado en `developer`, CI verde). Notas:

- T2.1: desviación `line_reader_t.complete` (ADR-10) y `0x00` transparente para `\r\n`.
- T2.2: `_Static_assert` sobre `HOUSE_TICK_MS`/`HOUSE_WINDOW_TICKS`, `CMD_OCUPADO` con
  `ROOM_NONE` → error de uso, `house_count()` documentado (ver Interfaces).
- T2.4: el target `casa_inteligente_fast` ya existía desde T1.3; T2.4 solo integró `main.c`.
- T2.5: `check_req_tags.sh` (CI-02) exige REQ-001-02..10 y corre en el job `unit-tests`.
- Prueba en placa: protocolo de la FEAT reproducido a mano por COM6 y ventana de 30 s medida
  desde el PC en **29,98 s** (preliminar de HIL-03; la medida formal queda en T3.4).

### Hito 3: Renode completo, HIL y cierre

| ID | Responsable | Tarea / archivos | Cubre | Terminado cuando |
|---|---|---|---|---|
| T3.1 | test-engineer | `renode/tests/commands.robot` con `${BUILD_DIR}${/}casa_inteligente_fast.elf`: los casos RN-20…RN-32 de la tabla "Casos Renode", un `Test Case` por ID (el nombre empieza por el ID), con las pautas de la sección de integración (patrón `pauseEmulation=true` + `Tiempo Virtual`, regex anclada `^…$`, bytes no ASCII con `WriteChar`, guarda de duración en los silencios). Si `commands.robot` y `window_30s.robot` usan las mismas palabras clave que `boot.robot`, se pueden extraer a `renode/tests/common.resource` sin cambiar `boot.robot` de comportamiento | REQ-001-02, -03, -05, -07..10, NFR-001-1/-3/-4 | `.\renode\run_tests.ps1 commands` verde en local y job `renode-tests` verde; el PR anota el tiempo de host de la suite |
| T3.2 | test-engineer | `renode/tests/window_30s.robot` con `${BUILD_DIR}${/}casa_inteligente.elf`: RN-10 y RN-11 según la tabla. Todos los tiempos se toman con la emulación en pausa en el evento y se calculan respecto al instante de `ok` | REQ-001-04, -05, -06, NFR-001-2/-3 | `.\renode\run_tests.ps1 window_30s` verde en local y en CI; el PR anota el tiempo de host de la suite y los valores medidos (separación mínima/máxima, deriva en `cuenta 30`) |
| T3.3 | CI | (a) Añadir **CI-06** a `scripts/check_repo_hygiene.sh` (`git grep -n -E 'EnableIRQ|TransferCreateHandle' -- src board` vacío; mensaje `CI-06 OK`/`ERROR: CI-06`) y comprobar en local que falla si se añade una llamada de prueba. (b) Job `renode-tests`: mantener `timeout-minutes: 15`; añadir al `$GITHUB_STEP_SUMMARY` el resultado por suite (casos pasados/fallidos de `boot`, `commands`, `window_30s`, leídos de los XML de resultados de `renode-test`). (c) Solo si el job supera 10 min, `cpu PerformanceInMips 48` en las suites (RK-2), acordado con test-engineer. Puede empezar (a) en paralelo con T3.1/T3.2; (b) se cierra cuando estén las dos suites | NFR-001-6, REQ-001-12 | CI-06 activo en el job `build`; pipeline completo verde en `developer` con las tres suites; duración del job Renode anotada en el PR |
| T3.4 | test-engineer | Crear `tests/hil/HIL-001.md` (entorno: placa, J-Link V9.80, COM6 a 115200, commit y banner probados; tabla HIL-01..08 con pasos, resultado esperado, resultado obtenido y OK/FALLO) y `tests/hil/hil_console.py` (Python 3 + pyserial, **fuente ASCII puro**, bytes no ASCII escritos como `\xNN`; argumentos `--port COM6 --baud 115200`; subcomandos `window <hab>` (envía `ocupado <hab>\r`, marca cada línea con `time.monotonic()`, informa `cuenta 30` − `ok`, separaciones mín/máx y veredicto ± 0,5 s y ± 0,1 s), `paste <n>` (n bytes `a` + `\r` de una vez), `send-hex "<bytes>"` (envía bytes en hexadecimal y muestra las respuestas)). Ejecutar HIL-01..08 con el `casa_inteligente.hex` de release del commit de `developer` que contiene T3.1–T3.3, y anotar también el humo de T1.6 y la medida preliminar de H2 (29,98 s) como antecedentes | REQ-001-03, -04, -06, -08, -09, -10, -11, NFR-001-1/-2/-4 | `HIL-001.md` con los 8 casos en OK (o FALLO con issue abierto), el error medido de la ventana (O-6) y los valores de `g_loop_max_cycles` y `s_stats` de HIL-08 |
| T3.5 | firmware-dev | README final, secciones: compilar (presets), flashear con J-Link (comando de la sección HIL), consola (COM del VCOM, 115200 8N1, sin eco: activar el eco local, O-2), protocolo completo (comandos y textos exactos de la tabla de `house`, normalización de tildes, límite de 64 B, RK-7 NFD fuera de alcance), unit tests (`cmake -S tests …`, `TESTS_SANITIZE`), Renode (`renode\run_tests.ps1`, `.elf` fast con tick de 100 ms), HIL (enlace a `tests/hil/HIL-001.md` y la regla de bytes UTF-8 explícitos en PowerShell 5.1), versión del SDK (ya existe) y `-Wno-*` aplicados a archivos NXP, si los hay | DoD, REQ-001-11 | revisado y aprobado en el PR |
| T3.6 | CI | Cuando T3.1–T3.5 estén en `developer` con CI verde, HIL-001 en OK y el PO haya respondido O-5, O-6 y O-10: PR `developer` → `main` (merge commit), release estable `v1.0.0` por semantic-release, back-merge `main` → `developer` | DoD, REQ-001-12 | pipeline verde en `main`; release `v1.0.0` publicado con `casa_inteligente-v1.0.0.elf` (sin el `.elf` fast); `developer` contiene `main` |

Orden sugerido: T3.1, T3.2 y T3.3(a) en paralelo → T3.3(b) → T3.4 (necesita el firmware de
`developer` tras T3.1–T3.3, aunque el firmware no cambia en H3 salvo que un test destape un
defecto) y T3.5 en paralelo → T3.6. Si un caso RN o HIL destapa un defecto del firmware,
firmware-dev lo corrige en un PR `fix:` aparte y la tarea de prueba se cierra con ese fix.

## Observaciones para el PO

- **O-1 (NFR-001-4, REQ-001-07, eco del argumento)**: la FEAT no fija cuántos caracteres se
  repiten en `err comando desconocido: <...>` / `err habitacion desconocida: <...>`. El diseño
  repite la palabra normalizada **truncada a 32 bytes** (`CMD_ARG_MAX`). En una línea de más
  de 64 B se repite la primera palabra de los primeros 64 bytes, y si esos 64 bytes son solo
  blancos no hay respuesta, como con una línea vacía. Consecuencia literal de NFR-001-4: una
  línea válida con muchos espacios al final (`free` + 70 espacios) se trata como inválida.
  Propuesta: aceptarlo así.
- **O-2 (eco)**: el protocolo no menciona que la placa devuelva los caracteres tecleados. El
  diseño **no hace eco**, igual que la referencia y como esperan las palabras clave de Renode
  (`defaultWaitForEcho=False`). El operador debe activar el eco local del terminal; se
  documentará en el README. Si el PO quiere eco, sería un cambio de requisito.
- **O-3 (`\n\r`)**: `\n\r` cuenta como dos fines de línea y el segundo genera una línea vacía,
  sin respuesta. No afecta a ningún criterio. Se documenta.
- **O-4 (REQ-001-08 en unit tests)**: para cumplir "cada REQ-001-02..10 con al menos un unit
  test", la secuencia de arranque se expresa como una tabla pura (`boot_sequence`) que se
  prueba en PC. La ausencia de TSI se verifica en CI.
- **O-5 (R-5, versión del SDK)**: el repo de referencia no documenta la versión de release del
  SDK MCUXpresso de la que salieron sus archivos (solo las revisiones de headers y drivers).
  T1.2 debe identificarla. Si no se puede, se documenta "copia de frdm_mcxn947_baremetal
  @121de47" con la tabla de versiones de los drivers. Pido al PO que confirme si eso basta
  para REQ-001-11. **Actualización H1**: el README documenta el origen como SDK MCUXpresso
  "next generation" (mcux-sdk-ng) **posterior a 26.09.00**, sin un número de release exacto,
  más la tabla de versiones de los drivers. Sigue pendiente que el PO lo acepte (bloquea T3.6).
- **O-6 (NFR-001-2 en placa)**: hay dos tolerancias distintas: NFR-001-2 pide 30 000 ms
  ± 100 ms (0,33 %) y la verificación HIL de REQ-001-04 pide 30 s ± 0,5 s (1,7 %). Con FRO_HF
  como reloj, la exactitud en placa depende del oscilador interno; no pude confirmar su
  tolerancia en el datasheet. Propuesta: verificar ± 100 ms en Renode (exacto) y ± 0,5 s en
  HIL, y registrar el error medido. Si el PO exige ± 100 ms **en placa**, se activa la
  contingencia de ADR-09 (PLL0 desde el cristal de 24 MHz a 48 MHz). **Actualización H2**: la
  medida preliminar en placa fue 29,98 s (−20 ms, −0,07 %, con marcas del PC que incluyen la
  latencia del USB/VCOM), dentro de ± 100 ms. Si HIL-03 (T3.4) lo confirma, propongo cerrar O-6
  sin activar la contingencia.
- **O-7 (abuso por encima de NFR-001-4)**: con ráfagas que superan la capacidad de la UART
  (por ejemplo, cientos de líneas cortas en una ventana), las respuestas se retrasan por la
  contrapresión. Si el anillo RX de 256 B se llena, se descartan bytes de entrada (la línea
  queda inválida). Nunca se bloquea ni se pierde una línea `cuenta`/`listo`. Propuesta:
  aceptarlo como comportamiento documentado.
- **O-8 (licencia del repo nuevo)**: la FEAT no fija la licencia del código propio. El repo de
  referencia no tiene `LICENSE` en la raíz. Los archivos NXP conservan BSD-3-Clause. Pendiente
  de decisión del PO/usuario. No bloquea.
- **O-9 (backlog)**: con H1 y H2 mergeados, FEAT-001 debería figurar "En desarrollo" en el
  backlog. El diseño no modifica `docs/requirements/`.
- **O-10 (escala de tiempos en Renode)**: el criterio de REQ-001-09 "ninguna línea `cuenta` ni
  `listo` en los 35 s siguientes" se verifica con 35 × `HOUSE_TICK_MS` en unit tests (35 s
  reales con tick de 1000) y con 3,5 s en Renode con el `.elf` fast (RN-27); el único escenario
  Renode con 30 s reales es `window_30s.robot`, como pide REQ-001-12. Pido al PO que confirme
  que acepta esta escala para el resto de criterios con duración (bloquea T3.6, no T3.1).
- **O-11 (desviación de interfaz en H2)**: `line_reader_t` tiene un campo más (ADR-10). No
  cambia ningún comportamiento ni requisito; se informa por trazabilidad.

## Riesgos

| ID | Riesgo | Prob. | Impacto | Mitigación |
|---|---|---|---|---|
| RK-1 | El modelo `NXP_LPUART` de Renode no simula el overrun ni el tiempo real de los bytes: NFR-001-4 y R-1 no se ejercitan de verdad en SIL | alta | medio | HIL-06 obligatorio (pegar 100 y 300 caracteres) y lectura de `console_stats` (HIL-08); unit tests de `line_reader` y `byte_ring` con ASan |
| RK-2 | La CPU simulada no duerme (sin `__WFI`), así que la suite de 30 s reales puede tardar varios minutos de host en CI | baja | bajo | datos de H1: `boot.robot` ~35 s y job ~1 min; una sola suite con el `.elf` real; `cpu PerformanceInMips 48` si el job supera 10 min; `timeout-minutes: 15` |
| RK-3 | Exactitud de FRO_HF insuficiente para ± 100 ms en placa | baja | medio | medida preliminar de H2: 29,98 s; confirmar en HIL-03; contingencia PLL0 desde el cristal (ADR-09) |
| RK-4 | Los drivers NXP dan warnings con `-Wextra` y el job `build` falla | media | bajo | `-Wno-*` por archivo NXP, documentado; no se modifica el código de terceros |
| RK-5 | Debug `-O0` cerca del límite de 32 KB | baja | bajo | sin stdio (ADR-06); si hiciera falta, Debug con `-Og` |
| RK-6 | Semántica de `timestamp` y de los timeouts en tiempo virtual de las palabras clave de Renode 1.17.1 distinta de la supuesta | **cerrado** | — | resuelto en H1: `pauseEmulation=true` + `machine GetTimeSourceInfo` (palabra clave `Tiempo Virtual` de `boot.robot`) |
| RK-7 | Un terminal envía tildes en forma descompuesta (NFD: `a` + `CC 81`, típico de macOS) en lugar de `C3 A1` | baja | bajo | fuera de alcance (REQ-001-10 solo pide las secuencias precompuestas); documentar en el README |
| RK-8 | `Default_Handler` de la startup copiada ejecuta `BKPT`: sin depurador, una excepción distinta de HardFault provoca lockup sin aviso | baja | bajo | `HardFault_Handler` propio con `fatal_error()`; el resto de excepciones no se habilita |
| RK-9 | Documentos divergentes entre los dos repos antes de T1.1 (R-6) | **cerrado** | — | T1.1 movió los documentos; este archivo vive solo en el repo nuevo |
| RK-10 | Scripts HIL que envían bytes distintos de los esperados por la codificación (PowerShell 5.1 lee `.ps1` sin BOM como ANSI): falsos fallos de REQ-001-10 en placa | media | bajo | lección de H2: scripts HIL en ASCII puro con bytes explícitos; `hil_console.py` con `\xNN` (T3.4) |
| RK-11 | La suite `commands.robot` (13 casos, varias ventanas de 3 s cada uno) alarga el job Renode más de lo previsto | baja | bajo | tiempo de host anotado en T3.1; si el job supera 10 min, RK-2; si hace falta, agrupar casos que compartan ventana |

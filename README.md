# casa_inteligente_mcxn947

Firmware bare-metal (superloop, sin RTOS) para la placa **FRDM-MCXN947** (núcleo 0,
Cortex-M33) que simula una casa inteligente. El operador indica por la consola serie en qué
habitación hay alguien y la placa:

1. enciende el LED de esa habitación (rojo cocina, azul sala, verde comedor; solo una a la
   vez),
2. abre una ventana de 30 s y cuenta los segundos por la consola (`cuenta 1` … `cuenta 30`,
   `listo`),
3. mientras dura la ventana rechaza cualquier comando salvo `free`, que libera la habitación
   y cancela la cuenta.

Requerimientos en [FEAT-001](docs/requirements/FEAT-001-casa-inteligente-ocupacion.md) y
diseño en [DES-001](docs/design/DES-001-casa-inteligente-ocupacion.md).

Índice: [Hardware](#hardware) · [Consola](#consola) · [Protocolo](#protocolo-de-comandos) ·
[Compilar](#compilar) · [Flashear](#flashear) · [Pruebas](#pruebas) ·
[CI y versionado](#ci-y-versionado) · [Estructura](#estructura-del-repo) ·
[Plataforma y SDK](#plataforma-sdk-startup-linker-board) · [Licencia](#licencia)

## Hardware

Solo hace falta la FRDM-MCXN947 y un cable USB al conector del MCU-Link (el depurador
integrado en la placa), que da a la vez la alimentación, la sonda SWD y el puerto serie
virtual (VCOM).

| Habitación | Palabra en el comando | LED | Pin |
|---|---|---|---|
| Cocina | `cocina` | Rojo | P0_10 |
| Sala | `sala` | Azul | P1_2 |
| Comedor | `comedor` | Verde | P0_27 |

- LED RGB activo en bajo. Al arrancar se ve la secuencia rojo → verde → azul y después los
  tres apagados; a continuación llegan por la consola el banner y `ready`.
- Consola: **LPUART4** (FLEXCOMM4, P1_8 = RXD, P1_9 = TXD), que el MCU-Link expone como
  VCOM en el PC. **115200 8N1**, sin control de flujo.
- Reloj: FRO_HF a 48 MHz (sin PLL). La única interrupción es SysTick (base de tiempo de
  1 ms); la UART se lee por sondeo.
- El **touch (pad capacitivo) no se usa**: no se inicializa ni se configura su pin, así que
  tocarlo no tiene ningún efecto. Los botones y demás periféricos de la placa tampoco se usan.

## Consola

Abre el puerto COM del VCOM del MCU-Link (en Windows aparece en el Administrador de
dispositivos; con firmware J-Link en la sonda se llama `JLink CDC UART Port`) con cualquier
terminal (Tera Term, PuTTY, `screen`, el monitor serie de VS Code…) a 115200 8N1 y pulsa
reset en la placa:

```
casa_inteligente v<versión>
ready
```

La versión del banner es la del release (`1.0.0-dev.N` en las pre-releases, `0.0.0-local` en
un build local; ver [CI y versionado](#ci-y-versionado)).

Ten en cuenta:

- **La placa no hace eco** de lo que tecleas. Activa el **eco local** del terminal para ver
  lo que escribes (Tera Term: *Setup → Terminal → Local echo*; PuTTY: *Terminal → Local
  echo: Force on*).
- Fin de línea: `\r`, `\n` o `\r\n` (este último cuenta como **un** fin de línea; `\n\r`
  cuenta como dos y el segundo da una línea vacía, sin respuesta). Todas las respuestas
  terminan en `\r\n`.
- Configura el terminal en **UTF-8** si vas a escribir tildes.
- El puerto COM solo lo puede abrir un programa a la vez: cierra el terminal antes de lanzar
  los scripts HIL.

## Protocolo de comandos

Solo hay dos comandos: `ocupado <habitación>` y `free`. Las respuestas son exactamente las de
este ejemplo (líneas con `>` = lo que envía el operador; no se ven en la consola salvo con eco
local):

```
casa_inteligente v<versión>
ready
> free                      (sin ninguna habitación ocupada)
err sin ocupacion
> ocupado cocina
ok cocina                   (LED rojo encendido)
cuenta 1
cuenta 2
...
cuenta 30
listo                       (fin de la ventana; el LED rojo sigue encendido)
> ocupado sala
ok sala                     (se apaga el rojo y se enciende el azul)
cuenta 1
> ocupado comedor           (enviado durante la ventana)
Error bloque inminente      (el comando se descarta; la cuenta sigue)
cuenta 2
> FREE                      (free se acepta también durante la ventana)
Liberado                    (LED apagado; no hay más "cuenta" ni "listo")
> ocupado garaje
err habitacion desconocida: garaje
> hola
err comando desconocido: hola
```

### En reposo (fuera de la ventana)

| Envío | Respuesta | Efecto |
|---|---|---|
| `ocupado cocina` / `ocupado sala` / `ocupado comedor` | `ok cocina` / `ok sala` / `ok comedor` | enciende ese LED (apaga el anterior) y abre la ventana de 30 s; repetir la misma habitación abre una ventana nueva |
| `ocupado` sin habitación o con más de una palabra detrás | `err uso: ocupado <cocina\|sala\|comedor>` | ninguno |
| `ocupado garaje` | `err habitacion desconocida: garaje` | ninguno |
| `free` con una habitación ocupada | `Liberado` | apaga el LED; la casa queda sin ocupación |
| `free` sin habitación ocupada (tras el arranque o tras otro `free`) | `err sin ocupacion` | ninguno |
| `free cocina` (con argumentos) | `err uso: free` | ninguno |
| cualquier otra palabra, p. ej. `led r 1` | `err comando desconocido: led` | ninguno |
| línea vacía o solo con espacios | (nada) | ninguno |

### Durante la ventana de 30 s

| Envío | Respuesta | Efecto |
|---|---|---|
| (nada) | `cuenta 1` al cumplirse 1 s, …, `cuenta 30` a los 30 s y justo después `listo` | al llegar `listo` se aceptan comandos otra vez; el LED se queda encendido |
| `free` | `Liberado` | apaga el LED, cancela la cuenta (no llega ningún `cuenta` ni `listo` más) y desbloquea los comandos al instante |
| cualquier otra línea no vacía (también `free cocina` u `ocupado sala`) | `Error bloque inminente` | se descarta (no queda en cola); la cuenta no se altera |
| línea vacía o solo con espacios | (nada) | ninguno |

### Normalización y límites

- **Mayúsculas y espacios**: no se distinguen mayúsculas de minúsculas, y se toleran espacios
  o tabuladores extra al principio, entre palabras y al final (`OCUPADO   Sala  ` →
  `ok sala`).
- **Tildes**: las vocales con tilde aguda en UTF-8 precompuesto (`á é í ó ú` y `Á É Í Ó Ú`,
  bytes `C3 A1`, `C3 A9`, `C3 AD`, `C3 B3`, `C3 BA`, `C3 81`, `C3 89`, `C3 8D`, `C3 93`,
  `C3 9A`) equivalen a la vocal sin tilde: `ocupado sála` → `ok sala`, `fréé` → `Liberado`.
  Cualquier otro byte no ASCII (`ñ`, `ü`, una tilde en Latin-1 de un solo byte como `E1`) no se
  transforma y la palabra no coincide. Las tildes en forma descompuesta (NFD, `a` + `CC 81`,
  típicas de macOS) **no** se reconocen (fuera de alcance, RK-7 de DES-001).
- Los mensajes `err habitacion desconocida: <x>` y `err comando desconocido: <x>` repiten la
  palabra ya normalizada (minúsculas, sin tildes), truncada a 32 bytes.
- **Líneas de 64 bytes como máximo** (sin contar el fin de línea). Una línea más larga no
  desborda nada, pero se trata como inválida: en reposo responde
  `err comando desconocido: <primera palabra>` y en la ventana `Error bloque inminente` (si los
  primeros 64 bytes son solo espacios no responde, como con una línea vacía). Pegar texto largo
  no bloquea la recepción: tras `listo` el siguiente comando válido se acepta.

### Datos medidos

| Medida | Valor | Dónde |
|---|---|---|
| Duración de la ventana (`ok` → `cuenta 30`) | 29,989 s (error −11 ms; requisito 30 s ± 0,5 s), igual en tres ventanas | placa, [HIL-001](tests/hil/HIL-001.md) (HIL-03) |
| Vuelta más larga del superloop | 47 µs | placa, HIL-001 (HIL-08) |
| Latencia de respuesta (fin de línea → respuesta y LED) | < 0,11 ms (requisito ≤ 50 ms) | Renode, tiempo virtual |
| Tamaño del firmware release | 7616 B de flash, 944 B de RAM estática | `check_size` (presupuesto 32 KB / 8 KB) |

## Compilar

Requisitos:

- `arm-none-eabi-gcc` **14.2** (Arm GNU Toolchain 14.2.Rel1). El toolchain file
  (`cmake/arm-none-eabi.cmake`) lo busca, en este orden, en la variable de entorno
  `ARM_GCC_PATH` (carpeta `bin`), en
  `%USERPROFILE%\.mcuxpressotools\arm-gnu-toolchain-14.2.rel1-mingw-w64-x86_64-arm-none-eabi\bin`
  (donde lo instala la extensión MCUXpresso for VS Code) o en el `PATH`.
- CMake ≥ 3.27 y Ninja.

El repo es autocontenido: no necesita ningún SDK ni otro repositorio instalado.

```sh
cmake --preset debug   && cmake --build --preset debug     # build/debug   (-O0 -g3)
cmake --preset release && cmake --build --preset release   # build/release (-O2 -g)
```

(En Windows PowerShell 5.1, que no tiene `&&`, separa los dos comandos con `;`.)

Cada build genera dos firmwares a partir de las mismas fuentes:

| Target → archivo | `HOUSE_TICK_MS` | Uso |
|---|---|---|
| `casa_inteligente` → `casa_inteligente.elf` (+ `.hex`, `.bin`, `.map`) | 1000 | el firmware real: el que se flashea y se publica en los releases |
| `casa_inteligente_fast` → `casa_inteligente_fast.elf` (+ `.hex`, `.bin`) | 100 (ventana de 3 s) | solo para los tests funcionales de Renode; no se publica |

Para compilar solo uno: `cmake --build --preset release --target casa_inteligente`.

Al final de cada enlace, `cmake/check_size.cmake` comprueba el presupuesto de memoria de
NFR-001-6 (flash ≤ 32 KB, RAM estática `.data` + `.bss` ≤ 8 KB) y el build **falla** si se
supera. Salida actual:

```
release: -- check_size casa_inteligente.elf: flash 7616 / 32768 B, RAM estática 944 / 8192 B (.data 4 + .bss 940)
debug:   -- check_size casa_inteligente.elf: flash 13508 / 32768 B, RAM estática 944 / 8192 B (.data 4 + .bss 940)
```

La versión que se graba en el firmware sale del archivo `VERSION` (`0.0.0-local` en el repo;
en CI la escribe `scripts/set-version.sh` con la versión que calcula semantic-release).

### Warnings

El código propio compila con `-Wall -Wextra -Wshadow -Wundef -Wdouble-promotion -Werror` y el
CI falla si aparece cualquier `warning:` en el log. El código de NXP se compila con
`-Wall -Wextra` sin modificarlo; sus warnings conocidos se suprimen por archivo en
`CMakeLists.txt`:

| Archivo NXP | Supresión | Motivo |
|---|---|---|
| `sdk/device/fsl_clock.c` | `-Wno-old-style-declaration`, `-Wno-unused-parameter` | `static` después del tipo en tablas constantes; parámetro sin usar |
| `sdk/drivers/fsl_lpuart.c` | `-Wno-unused-parameter` | parámetros sin usar en funciones de IRQ/handle |

## Flashear

Usa el `casa_inteligente.hex` (o `.elf`) de **release**: el de tu build
(`build/release/`) o el adjunto a un
[release de GitHub](https://github.com/jesf9203/casa_inteligente_mcxn947/releases), que trae
`casa_inteligente-v<versión>.elf`, `.hex`, `.bin` y `.map` (los estables salen de `main`; los
`-dev.N`, marcados como pre-release, de `developer`). No flashees `casa_inteligente_fast.elf`:
su ventana dura 3 s.

### J-Link (método usado en las pruebas HIL)

Con el MCU-Link de la placa en firmware J-Link y el J-Link Software de SEGGER (probado con
V9.80), desde la raíz del repo:

```powershell
JLink.exe -device MCXN947_M33_0 -if SWD -speed 4000 -autoconnect 1 -NoGui 1 -CommandFile tests\hil\jlink\flash_release.jlink
```

`tests/hil/jlink/flash_release.jlink` hace `r`, `h`, `loadfile build/release/casa_inteligente.hex`,
`r`, `g`, `q`. Para un `.hex` descargado de un release, cambia la ruta de `loadfile` en una copia
del script o escribe esos mismos comandos en `JLink.exe` de forma interactiva. Si hay varias
sondas conectadas, añade `-USB <número de serie>`.

### LinkServer

Con el MCU-Link en su firmware CMSIS-DAP de fábrica y LinkServer de NXP instalado:

```sh
LinkServer flash MCXN947:FRDM-MCXN947 load build/release/casa_inteligente.hex
```

LinkServer no se ha usado en las pruebas de este proyecto (HIL-001 usa J-Link). El MCU-Link
funciona con una u otra herramienta según el firmware que tenga cargado.

Tras flashear, abre la consola y pulsa reset: debe aparecer la secuencia de LEDs, el banner y
`ready`.

## Pruebas

| Nivel | Qué prueba | Dónde |
|---|---|---|
| Unit tests (PC) | lógica pura: normalización, parser, líneas, máquina de estados, cuenta, `free` | `tests/` |
| SIL (Renode) | el mismo `.elf` en una FRDM-MCXN947 simulada: LEDs, UART y tiempos | `renode/` |
| HIL (placa) | checklist manual y semiautomático en la placa real | `tests/hil/` |

### Unit tests

La lógica de `src/app/` y `src/lib/` no usa el SDK ni registros, así que se compila y prueba
en el PC con [Unity](https://github.com/ThrowTheSwitch/Unity) v2.6.0 (CMake la descarga y
verifica su SHA-256) y CTest. Requiere un `gcc` para el PC (MinGW en Windows,
`build-essential` en Linux) y Ninja:

```sh
cmake -S tests -B build/tests -G Ninja
cmake --build build/tests
ctest --test-dir build/tests --output-on-failure
```

Con AddressSanitizer y UBSan (lo que hace el CI en Linux; MinGW no trae ASan):

```sh
cmake -S tests -B build/tests -G Ninja -DTESTS_SANITIZE=ON
```

Los tests que verifican un requisito se llaman `test_REQ_001_<nn>_…` (o `test_NFR_001_<n>_…`);
`scripts/check_req_tags.sh` comprueba en CI que cada REQ-001-02..10 tiene al menos uno.

### Renode (SIL)

Tres suites en `renode/tests/` que corren en tiempo virtual con el simulador
[MCXN947_Visual_SIM](https://github.com/jesf9203/MCXN947_Visual_SIM) (versión y SHA-256
fijados en `sim.json`; se descarga solo):

| Suite | ELF | Qué verifica |
|---|---|---|
| `boot.robot` | real | secuencia R → G → B, banner y `ready` en ≤ 3 s, touch sin inicializar y sin efecto |
| `commands.robot` | fast (tick de 100 ms) | protocolo completo: ocupación y LEDs, mayúsculas, espacios, fines de línea, tildes UTF-8, errores, bloqueo, `free`, ráfagas y líneas largas, latencias |
| `window_30s.robot` | real | ventana de 30 s reales de tiempo virtual (± 50 ms por línea, deriva ≤ 100 ms), rechazo a 29,9 s, LED mantenido tras `listo` |

Requiere Renode 1.17.1 y su entorno de Python, instalados fuera del repo. Con el build de
debug hecho:

```powershell
.\renode\run_tests.ps1               # las 3 suites
.\renode\run_tests.ps1 boot          # solo una
```

Instalación, reportes, simulación interactiva y cómo actualizar el simulador:
[renode/README.md](renode/README.md).

### HIL (placa real)

Checklist y evidencia en [tests/hil/HIL-001.md](tests/hil/HIL-001.md): flasheo, arranque,
colores, protocolo, ventana de 30 s medida con marcas de tiempo del PC, ráfagas por la UART,
tildes y diagnóstico del lazo por J-Link. Herramientas en `tests/hil/`: `hil_console.py`
(Python 3 + pyserial), `run_hil_commands.sh` y los command files de J-Link.

```powershell
python tests\hil\hil_console.py --port COM6 window cocina    # mide una ventana de 30 s
```

(Cambia `COM6` por el puerto del VCOM en tu PC.)

**Regla de bytes UTF-8 explícitos**: no escribas tildes literales en scripts de PowerShell.
PowerShell 5.1 lee los `.ps1` sin BOM como Windows-1252 y enviaría bytes distintos de los
esperados. Construye los bytes a mano: `[byte[]](0x73,0xC3,0xA1,0x6C,0x61,0x0D)` en
PowerShell, `b"s\xc3\xa1la\r"` en Python o `send-hex "73 c3 a1 6c 61 0d"` con
`hil_console.py`.

## CI y versionado

`.github/workflows/ci.yml` corre en cada PR y en cada push a `main` y `developer`:

| Job | Qué hace |
|---|---|
| `Unit tests` | comprueba las etiquetas REQ de los tests y corre los unit tests con ASan + UBSan |
| `Build firmware` | compila debug y release (falla con cualquier warning o si se supera el presupuesto de memoria), corre `scripts/check_repo_hygiene.sh` (sin rutas de otros repos, sin touch, solo la IRQ de SysTick) y sube los firmwares como artefacto |
| `Renode tests (SIL)` | corre las 3 suites de Renode en Linux con el firmware del job anterior |
| `Release (semantic-release)` | solo en push a `main`/`developer` y con los tres anteriores en verde: calcula la versión, compila el release y publica el GitHub Release |

`.github/workflows/pr-title.yml` (`Conventional PR title`) valida que el título del PR siga
Conventional Commits.

Flujo de ramas:

- `main` da releases estables (`vX.Y.Z`) y `developer` pre-releases (`vX.Y.Z-dev.N`). Las dos
  están protegidas: los cambios entran solo por PR, con los checks requeridos `Unit tests`,
  `Build firmware` y `Renode tests (SIL)` en verde.
- Las ramas de trabajo (`feature/…`) entran en `developer` con squash: el título del PR se
  convierte en el commit. `developer` entra en `main` con un merge commit y después se hace el
  back-merge `main` → `developer` (el job de release lo recuerda con un aviso).
- [semantic-release](https://semantic-release.gitbook.io/) (`.releaserc.json`) calcula la
  versión a partir de los commits (Conventional Commits): `feat` sube la minor;
  `fix`/`perf`/`refactor`/`revert`, la patch; un cambio incompatible (`!`), la major. `docs`,
  `test`, `ci` y `build` aparecen en las notas del release (en español) pero no generan
  versión. El tag es `v<versión>` y no se hacen commits de versión en las ramas.

## Estructura del repo

```
src/
  main.c             superloop: tick, consola, lógica y LEDs
  app/               lógica pura (sin SDK): text_norm, line_reader, command, rooms, house, boot_sequence
  lib/               byte_ring (búfer circular)
  drv/               drivers finos: console (LPUART4), leds, tick (SysTick)
  fault.c, version.c
board/               relojes, pines de LEDs y consola de la FRDM-MCXN947
sdk/                 CMSIS, headers del MCXN947 y drivers MCUXpresso (copia sin modificar)
startup/             tabla de vectores y Reset_Handler
linker/              MCXN947_cm33_core0_flash.ld
cmake/               toolchain, check_size, get_sim (descarga del simulador), version.h.in
tests/               unit tests (Unity + CTest)
tests/hil/           checklist HIL-001, scripts y evidencia de la prueba en placa
renode/              tests SIL con Renode (Robot Framework)
scripts/             set-version, build-release, check_repo_hygiene, check_req_tags, robot_summary
docs/requirements/   FEAT-001 y backlog
docs/design/         DES-001
.github/workflows/   CI y validación del título de los PR
sim.json             versión y SHA-256 del simulador de Renode
VERSION              versión que se graba en el firmware
LICENSE              licencia BSD-3-Clause del código propio
```

## Plataforma (sdk/, startup/, linker/, board/)

El repo incluye su propia copia de todo lo necesario para correr en la FRDM-MCXN947 (core 0)
y no depende de ningún otro directorio en tiempo de build (REQ-001-11, NFR-001-8). Los
archivos de terceros conservan su cabecera de licencia (ver [Licencia](#licencia)).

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
- Diseño (arquitectura, interfaces, máquina de estados, plan de pruebas y tareas):
  [`docs/design/DES-001-casa-inteligente-ocupacion.md`](docs/design/DES-001-casa-inteligente-ocupacion.md)
- Tests SIL: [`renode/README.md`](renode/README.md)
- Prueba en placa: [`tests/hil/HIL-001.md`](tests/hil/HIL-001.md)

## Licencia

El código propio del proyecto se distribuye bajo la licencia **BSD-3-Clause**: ver
[`LICENSE`](LICENSE) (© 2026 jesf9203).

Los archivos de terceros en `sdk/` conservan sus licencias y cabeceras originales:

- Drivers y headers de NXP: BSD-3-Clause ([`sdk/LICENSE.BSD-3`](sdk/LICENSE.BSD-3)).
- Arm CMSIS: Apache-2.0 ([`sdk/CMSIS/LICENSE`](sdk/CMSIS/LICENSE)).

# FEAT-001: Casa inteligente: ocupación por UART con indicación en LED y bloqueo de 30 s

> Estado: **Aprobado; en desarrollo** (H1 y H2 completados, H3 en curso). Las preguntas
> PA-1 a PA-14 están respondidas por el usuario y las observaciones O-5, O-6, O-8 y O-10
> del diseño están resueltas (ver "Registro de cambios y decisiones"). S-11 a S-13 están
> confirmados por el usuario; quedan supuestos no bloqueantes (S-2 a S-8) aceptados por
> defecto y revisables.
>
> Diseño: [DES-001](../design/DES-001-casa-inteligente-ocupacion.md). Repositorio remoto:
> https://github.com/jesf9203/casa_inteligente_mcxn947 (pre-release `v1.0.0-dev.2`).
> Este documento vive solo en este repositorio desde T1.1 (se movió desde
> `frdm_mcxn947_baremetal`).

## Registro de cambios y decisiones

| Fecha | ID | Decisión / cambio | Origen | Afecta a |
|---|---|---|---|---|
| 2026-12-18 | D-1 | **Versión del SDK**: se acepta documentar el origen como "mcux-sdk-ng posterior a 26.09.00" más una tabla de versiones por driver (p. ej. `fsl_lpuart` 2.3.5, posterior a la 2.3.4 de 26.09.00), sin un número de release único. Esto cumple REQ-001-11. | O-5 de DES-001; aceptado por el usuario ("Acepto los tres") | REQ-001-11, R-5 |
| 2026-12-18 | D-2 | **Precisión con FRO_HF**: el núcleo a 48 MHz con FRO_HF es suficiente para NFR-001-2; **no** se activa la contingencia PLL0 desde el cristal (ADR-09). Medida preliminar en placa (H2): 29,98 s (−20 ms, −0,07 %, dentro de ± 100 ms). La decisión queda **condicionada** a que HIL-03 lo confirme formalmente (ver NFR-001-2). | O-6 de DES-001; aceptado por el usuario | NFR-001-2, REQ-001-04, R-7 |
| 2026-12-18 | D-3 | **Escala de tiempo en Renode**: los criterios con duración ligada a la ventana (p. ej. "35 s sin `cuenta`" de REQ-001-09) se verifican en Renode a escala ×0,1 con `casa_inteligente_fast.elf` (tick de 100 ms; 35 s pasan a 3,5 s). Los 30 s reales se verifican en `window_30s.robot` (Renode, `.elf` real) y en HIL. Las latencias (≤ 50 ms) y la permanencia de LEDs **no** se escalan. Es un método de verificación aceptado. | O-10 de DES-001; aceptado por el usuario | REQ-001-04, REQ-001-05, REQ-001-09, REQ-001-12, R-2 |
| 2026-12-18 | C-1 | Backlog: FEAT-001 pasa a "En desarrollo (H1 y H2 completados, H3 en curso)" con enlace a DES-001. | O-9 de DES-001 | `backlog.md` |
| 2026-12-18 | C-2 | Se toma nota de la desviación de interfaz de H2 (campo `complete` en `line_reader_t`, ADR-10). No cambia ningún comportamiento observable ni requisito: ningún REQ se modifica. | O-11 de DES-001 | Ninguno (trazabilidad) |
| 2026-12-18 | C-3 | Limpieza tras H1/H2: se retira la nota de ubicación provisional; S-9 y S-10 pasan a confirmados; R-4, R-5 y R-6 se cierran; R-1 y R-2 quedan mitigados por diseño; se añaden S-11 a S-13 (observaciones O-1, O-2 y O-7 del diseño) y la pregunta abierta PA-14 (licencia, O-8). | Revisión del PO | Supuestos y riesgos, Preguntas abiertas, DoD |
| 2026-12-18 | D-4 | **Licencia del código propio**: BSD-3-Clause, coherente con los archivos NXP. `LICENSE` en la raíz del repo, titular jesf9203, año 2026, con una nota de que los archivos de terceros en `sdk/` conservan sus licencias (NXP BSD-3-Clause, Arm CMSIS Apache-2.0). Cierra PA-14. | PA-14 / O-8 de DES-001; elegido por el usuario | REQ-001-11, DoD |
| 2026-12-18 | C-4 | S-11, S-12 y S-13 pasan de "revisables" a **confirmados por el usuario** ("Sí, confirma los tres supuestos"). No cambia ningún REQ. | Respuesta del usuario | Supuestos y riesgos |

## Petición original (cita textual)

> "Que la tarjeta simule una casa inteligente donde los colores de led indicarán: Rojo
> cocina, azul sala, verde comedor, y deben de mostrar la ocupación de cada uno. Por ahora
> esa ocupación será recibida por terminal UART. Al recibir dónde se encuentra debe encender
> el led para indicar que está bien e iniciar un contador de 30 segundos donde estará
> mandando este timer por consola durante este tiempo, y no aceptará otro comando hasta
> pasar los 30 segundos."

## Objetivo

Crear un **proyecto de firmware nuevo, en un repositorio nuevo e independiente**
(`D:\MCU\casa_inteligente_mcxn947`), que convierta la FRDM-MCXN947 en una demo de "casa
inteligente": un operador indica por la consola serie (VCOM, LPUART4) en qué habitación hay
alguien, la placa lo muestra con el color del LED RGB asignado y abre una ventana de 30 s,
con cuenta visible en la consola, durante la cual solo se acepta el comando `free`. El
repositorio nuevo incluye su propia plataforma (drivers NXP, CMSIS, startup, linker, board)
y su propio build, tests y CI; la aplicación se escribe desde cero.

## Historias de usuario

- **US-001-1**: Como operador de la demo, quiero escribir en la terminal en qué habitación
  hay alguien, para que la casa lo registre sin tocar el código.
- **US-001-2**: Como persona que mira la placa, quiero ver un color distinto por habitación
  (rojo cocina, azul sala, verde comedor), para saber de un vistazo qué zona está ocupada.
- **US-001-3**: Como operador, quiero ver en la consola cuántos segundos han pasado de la
  ventana de 30 s, para saber cuándo puedo enviar el siguiente reporte.
- **US-001-4**: Como operador, quiero que un comando enviado durante la ventana se rechace
  con un mensaje claro, para no creer que se aplicó.
- **US-001-5**: Como operador, quiero liberar la habitación ocupada con `free` en cualquier
  momento, incluso durante la ventana, para apagar la indicación y poder reportar otra vez.
- **US-001-6**: Como desarrollador del equipo, quiero un repositorio autocontenido que
  compile, se pruebe y se flashee sin depender de otros repositorios locales, para poder
  mantener la demo de forma aislada.

## Respuestas del usuario (trazabilidad)

| PA | Respuesta del usuario (textual) | Dónde se refleja |
|----|---------------------------------|------------------|
| PA-1 | "sin distinguir mayusculas o tildes." | REQ-001-02, REQ-001-10 |
| PA-2 | "una habitacion ocupada a la vez" | REQ-001-03 |
| PA-3 | "contador ascendente una linea por segundo y listo al final" | REQ-001-04 |
| PA-4 | "Responde Error bloque inminente" | REQ-001-05 |
| PA-5 | "El led se mantiene hasta que haya una nueva ocupación" | REQ-001-06 |
| PA-6 | "Se debe crear un proyecto nuevo desde 0 no utilizar los ya establecidos" | Objetivo, REQ-001-07, REQ-001-11 |
| PA-7 | "Se mantiene secuencia de arranque pero inhabilita el touch para este proyecto" | REQ-001-08 |
| PA-8 | "Pon comando de liberacion que sea Free puede ser mayuscula o minuscula y este si puede ser recibido incluso en ventana de 30 segundos si recibes free apaga el led" | REQ-001-09 |
| PA-9 | "Error bloque inminente sin segundos" | REQ-001-05 (texto literal confirmado, no es errata) |
| PA-10 | "Crea un repo nuevo en nuestra carpeta local de proyectos D:\MCU El desarrollador de codigo MCU, el tester, ci deberan crear lo necesario para este repo" | Objetivo, REQ-001-01, REQ-001-12, Dependencias, DoD |
| PA-11 | "Al ser proyecto nuevo deberas cargar los drivers de nxp startup, linker para el board y todo lo necesario para correr en la tarjeta" | REQ-001-11, Dependencias |
| PA-12 | "Se cancela el contador y respondes Liberado" | REQ-001-09 |
| PA-13 | "Free deberia solo funcionar si hay una ocupacion" | REQ-001-09 (mensaje de error: supuesto S-7) |
| PA-14 | BSD-3-Clause (elección del usuario, 2026-12-18) | D-4, DoD |
| S-11..S-13 | "Sí, confirma los tres supuestos" (2026-12-18) | Supuestos y riesgos (S-11, S-12, S-13), C-4 |

## Mapeo de habitaciones

| Habitación | Palabra en el comando | LED   | Pin   |
|------------|-----------------------|-------|-------|
| Cocina     | `cocina`              | Rojo  | P0_10 |
| Sala       | `sala`                | Azul  | P1_2  |
| Comedor    | `comedor`             | Verde | P0_27 |

## Protocolo de consola

115200 8N1. Fin de línea `\r`, `\n` o `\r\n` (una secuencia `\r\n` cuenta como **un** fin de
línea). Todas las respuestas terminan en `\r\n`. Comparación de comandos según REQ-001-10.

```
casa_inteligente v<version>
ready
> free                      (sin ninguna habitación ocupada)
err sin ocupacion           (supuesto S-7)
> ocupado cocina
ok cocina
cuenta 1
cuenta 2
...
cuenta 30
listo
> ocupado sala
ok sala
cuenta 1
> ocupado comedor           (enviado durante la ventana)
Error bloque inminente      (el comando se descarta)
cuenta 2
> FREE                      (aceptado también durante la ventana)
Liberado                    (cancela el contador: no hay más "cuenta" ni "listo")
> ocupado garaje
err habitacion desconocida: garaje
> hola
err comando desconocido: hola
```

## Requerimientos funcionales

### REQ-001-01: Repositorio nuevo con consola y banner de arranque
- Descripción: el firmware `casa_inteligente` vive en un **repositorio git nuevo e
  independiente** en `D:\MCU\casa_inteligente_mcxn947` (nombre propuesto, supuesto S-9), para
  el core 0 del MCXN947. Al arrancar inicializa LPUART4 a 115200 8N1 y anuncia que está
  listo. El repositorio `frdm_mcxn947_baremetal` no se modifica (salvo la retirada de este
  documento, ya hecha en T1.1).
- Prioridad: Must
- Criterios de aceptación:
  - Given la placa recién reseteada con el firmware `casa_inteligente`, When termina la
    secuencia de arranque (REQ-001-08), Then en ≤ 3 s desde el reset se recibe por la VCOM
    una línea que empieza por `casa_inteligente v` y, a continuación, la línea `ready`.
  - Given una copia limpia (`git clone`) de `casa_inteligente_mcxn947` en una máquina o
    runner de CI **sin** `frdm_mcxn947_baremetal` presente, When se configura y compila
    siguiendo el README del repo nuevo, Then se genera el `.elf` sin errores (ninguna ruta del
    build ni `#include` apunta fuera del repo nuevo, salvo la toolchain y herramientas
    instaladas como Renode).
- Verificación: Renode (`Wait For Line On Uart ready`) + HIL con terminal serie + job de
  build del CI del repo nuevo (clone limpio).

### REQ-001-02: Comando de reporte de ocupación
- Descripción: el comando `ocupado <cocina|sala|comedor>` indica la habitación ocupada. Se
  compara sin distinguir mayúsculas/minúsculas ni tildes (REQ-001-10) y tolera espacios o
  tabuladores extra al principio, entre palabras y al final.
- Prioridad: Must
- Criterios de aceptación:
  - Given la placa en reposo, When se envía `ocupado cocina`, Then responde `ok cocina` en
    ≤ 50 ms e inicia la ventana (REQ-001-04).
  - Given la placa en reposo, When se envía `OCUPADO   Sala  `, Then responde `ok sala`.
  - Given la placa en reposo, When se envía `Ocupado COMEDOR`, Then responde `ok comedor`.
  - Given la placa en reposo, When se envía `ocupado` sin habitación o con más de un
    argumento, Then responde `err uso: ocupado <cocina|sala|comedor>`, no cambia ningún LED
    y no inicia la ventana.
  - Given la placa en reposo, When se envía `ocupado garaje`, Then responde
    `err habitacion desconocida: garaje`, no cambia ningún LED y no inicia la ventana.
- Verificación: Unit test (parser, en el PC) + Renode (respuestas por UART).

### REQ-001-03: Indicación de la habitación en el LED (una a la vez)
- Descripción: al aceptar un reporte se enciende el LED de la habitación (tabla de mapeo).
  Solo hay **una** habitación ocupada a la vez: el LED de la habitación anterior se apaga.
- Prioridad: Must
- Criterios de aceptación:
  - Given todos los LEDs apagados, When se acepta `ocupado cocina`, Then el LED rojo se
    enciende y verde y azul quedan apagados, en ≤ 50 ms desde la recepción del fin de línea.
  - Given `sala` ocupada (azul encendido) y fuera de la ventana, When se acepta
    `ocupado comedor`, Then el azul se apaga y el verde se enciende; el rojo sigue apagado.
    En ningún instante hay dos LEDs encendidos a la vez.
  - Given `comedor` ocupado y fuera de la ventana, When se acepta `ocupado comedor` otra
    vez, Then el verde sigue encendido y se inicia una nueva ventana de 30 s.
- Verificación: Renode (LED Tester sobre `led_red`, `led_green`, `led_blue`) + HIL visual.

### REQ-001-04: Contador ascendente de 30 s en la consola
- Descripción: al aceptar un reporte arranca una ventana de 30 s. Se imprime **una línea por
  segundo** con los segundos transcurridos, en orden **ascendente**: `cuenta 1` al cumplirse
  1 s, `cuenta 2` a los 2 s, …, `cuenta 30` a los 30 s, y justo después la línea `listo`. La
  ventana termina (se desbloquean los comandos) al emitirse `listo`, o antes si se recibe
  `free` (REQ-001-09).
- Prioridad: Must
- Criterios de aceptación:
  - Given se recibe `ok <hab>` en t = 0 y no se envía `free`, When transcurre la ventana,
    Then se reciben exactamente 30 líneas `cuenta N` con N = 1, 2, …, 30 en orden, sin ceros
    a la izquierda, la línea `cuenta N` llega en t = N s ± 50 ms, y la línea `listo` llega a
    continuación de `cuenta 30` (≤ 10 ms después del fin de esa línea, sin otra línea en
    medio).
  - Given una ventana activa, When se mide el tiempo entre líneas `cuenta` consecutivas,
    Then ninguna separación difiere de 1000 ms en más de 50 ms y la deriva acumulada en
    `cuenta 30` es ≤ 100 ms (el tiempo de transmisión de las líneas no se acumula).
  - Given `ok <hab>` en t = 0, When se envía `ocupado sala` en t = 29,9 s, Then se rechaza
    (REQ-001-05); When se envía después de recibir `listo`, Then se acepta.
- Verificación: Unit test (lógica de la cuenta con tiempo inyectado) + Renode con el `.elf`
  real (`window_30s.robot`, RN-10: 30 s reales de tiempo virtual, ± 50 ms por línea y ≤ 100 ms
  de deriva) + HIL-03 con marcas de tiempo del host (`hil_console.py`) o cronómetro (30 s
  ± 0,5 s observados; se registra además el error frente a ± 100 ms, D-2). Los escenarios
  funcionales de Renode que solo necesitan recorrer la ventana usan el `.elf` fast a escala
  ×0,1 (D-3).

### REQ-001-05: Bloqueo de comandos durante la ventana
- Descripción: mientras la ventana está activa, toda línea no vacía que no sea el comando
  `free` (REQ-001-09) se descarta y se responde exactamente `Error bloque inminente`
  (texto literal confirmado por el usuario en PA-9: no es errata y **no** incluye los
  segundos restantes). Los comandos rechazados **no** quedan en cola para ejecutarse al
  terminar la ventana. La respuesta de error no altera la cadencia del contador.
- Prioridad: Must
- Criterios de aceptación:
  - Given una ventana activa de `cocina`, When se envía `ocupado sala`, Then responde
    exactamente `Error bloque inminente` (22 caracteres, sin texto adicional ni números) en
    ≤ 50 ms, el LED rojo sigue encendido, el azul sigue apagado y el contador continúa sin
    reiniciarse ni saltarse números.
  - Given una ventana activa, When se envían 5 comandos distintos de `free` seguidos (por
    ejemplo `ocupado sala`, `hola`, `ocupado`, `xyz`, `ocupado comedor`), Then se reciben 5
    líneas `Error bloque inminente` y, tras `listo`, ningún LED ha cambiado ni se ha
    ejecutado ninguno de esos comandos.
  - Given una ventana activa, When se envía una línea vacía o solo con espacios, Then no se
    responde nada.
  - Given la línea `listo` ya se recibió, When se envía `ocupado sala`, Then se acepta
    (`ok sala`) en ≤ 50 ms.
- Verificación: Unit test (máquina de estados) + Renode (`.elf` fast a escala ×0,1, D-3,
  para el bloqueo; `.elf` real en `window_30s.robot` para el rechazo a 29,9 s y "no altera la
  cadencia").

### REQ-001-06: Estado del LED al terminar la ventana
- Descripción: el LED de la habitación **permanece encendido** al terminar la ventana; solo
  cambia con una nueva ocupación aceptada (REQ-001-03) o con `free` (REQ-001-09).
- Prioridad: Must
- Criterios de aceptación:
  - Given `sala` ocupada con la ventana en curso, When llega `listo`, Then el LED azul sigue
    encendido 5 s después de `listo` sin que se envíe ningún comando.
- Verificación: Renode (LED Tester, sin cambio de estado durante 5 s) + HIL visual.

### REQ-001-07: Comandos no reconocidos en reposo
- Descripción: el proyecto nuevo solo implementa `ocupado` y `free`. Fuera de la ventana,
  cualquier otra palabra se rechaza con `err comando desconocido: <palabra>` (la primera
  palabra de la línea, normalizada según REQ-001-10). No hay comandos de prueba de
  periféricos (`led`, `btn`, `adc`, `i2c`, `ping`, `ver`, `help`).
- Prioridad: Must
- Criterios de aceptación:
  - Given reposo, When se envía `led r 1`, Then responde `err comando desconocido: led` en
    ≤ 50 ms y ningún LED cambia.
  - Given reposo, When se envía una línea vacía o solo con espacios, Then no se responde nada.
- Verificación: Unit test (parser) + Renode.

### REQ-001-08: Secuencia de arranque y touch deshabilitado
- Descripción: al arrancar se mantiene la secuencia visual de la aplicación de referencia:
  rojo → verde → azul, y después todos los LEDs apagados, antes de imprimir el banner y
  `ready`. El touch **no se usa** en este proyecto: no se inicializa el TSI0 ni se configura
  P1_3, así que tocar el pad no tiene ningún efecto y un fallo del TSI no puede bloquear el
  arranque.
- Prioridad: Must
- Criterios de aceptación:
  - Given el reset, When arranca, Then se observa rojo, luego verde, luego azul (cada color
    encendido en solitario entre 150 ms y 500 ms, supuesto S-4), después los tres apagados,
    y a continuación llegan el banner y `ready`; los LEDs siguen apagados hasta el primer
    reporte aceptado.
  - Given reposo con `cocina` ocupada, When se toca el pad (Renode: `tsi0 Touch 3 true`),
    Then ningún LED cambia durante 1 s y no aparece ninguna línea en la consola.
  - Given el repo nuevo, When se revisa el build, Then no se compila el driver `fsl_tsi` ni
    se llama a ninguna inicialización del TSI.
- Verificación: Renode (LED Tester con secuencia temporal; toque simulado) + HIL visual +
  revisión del build.

### REQ-001-09: Comando de liberación `free`
- Descripción: el comando `free` (sin argumentos; sin distinguir mayúsculas ni tildes,
  REQ-001-10; espacios al principio y al final tolerados) libera la habitación ocupada.
  **Solo actúa si hay una habitación ocupada** (PA-13). Se acepta tanto en reposo como
  **durante la ventana de 30 s** (PA-8).
  - Con una habitación ocupada (en reposo o en ventana): apaga el LED, deja la casa sin
    ocupación y responde exactamente `Liberado` (PA-12).
  - Si se recibe durante la ventana, además **cancela el contador**: no se imprimen más
    líneas `cuenta` ni `listo`, y los comandos quedan desbloqueados inmediatamente (PA-12).
  - Sin ninguna habitación ocupada (LED apagado: tras el arranque o tras un `free` previo):
    no hace nada (ningún LED ni estado cambia) y responde `err sin ocupacion` (supuesto S-7).
  - `free` con argumentos (`free cocina`) no es el comando `free`: en reposo responde
    `err uso: free`; durante la ventana responde `Error bloque inminente` (supuesto S-8). En
    ningún caso cambia LEDs ni estado.
- Prioridad: Must
- Criterios de aceptación:
  - Given reposo con `comedor` ocupado (verde encendido), When se envía `free`, Then
    responde exactamente `Liberado` en ≤ 50 ms y los tres LEDs quedan apagados en ≤ 50 ms.
  - Given una ventana activa de `cocina` con `cuenta 12` ya recibida, When se envía `FREE`,
    Then responde `Liberado` en ≤ 50 ms, el rojo se apaga, no llega ninguna línea `cuenta`
    ni `listo` en los 35 s siguientes, y un `ocupado sala` enviado justo después de
    `Liberado` se acepta con `ok sala` y arranca una ventana nueva desde `cuenta 1`.
  - Given reposo tras el arranque con todos los LEDs apagados, When se envía `Free`, Then
    responde `err sin ocupacion` en ≤ 50 ms y ningún LED cambia.
  - Given `sala` ocupada, When se envía `free` (respuesta `Liberado`) y después otra vez
    `free`, Then la segunda respuesta es `err sin ocupacion` y ningún LED cambia.
  - Given reposo con `cocina` ocupada, When se envía `free cocina`, Then responde
    `err uso: free` y el rojo sigue encendido.
  - Given una ventana activa de `cocina`, When se envía `free cocina`, Then responde
    `Error bloque inminente`, el rojo sigue encendido y el contador continúa.
- Verificación: Unit test (máquina de estados; "35 s" = 35 × `HOUSE_TICK_MS` con tick de
  1000 ms, es decir 35 s de tiempo inyectado) + Renode (LED Tester y UART) con el `.elf` fast
  a escala ×0,1 (D-3): "ninguna línea en los 35 s siguientes" se comprueba como 3,5 s
  virtuales sin `cuenta` ni `listo` (RN-27); las latencias ≤ 50 ms no se escalan + HIL-05.

### REQ-001-10: Comparación sin mayúsculas ni tildes
- Descripción: las palabras de los comandos (`ocupado`, `free`, `cocina`, `sala`, `comedor`)
  se comparan sin distinguir mayúsculas/minúsculas ni tildes. Criterio concreto:
  - Letras ASCII: `A`–`Z` equivalen a `a`–`z`.
  - Vocales con tilde aguda codificadas en **UTF-8** (lo que envía por defecto un terminal
    moderno): `á é í ó ú` (`C3 A1`, `C3 A9`, `C3 AD`, `C3 B3`, `C3 BA`) y `Á É Í Ó Ú`
    (`C3 81`, `C3 89`, `C3 8D`, `C3 93`, `C3 9A`) equivalen a `a e i o u`.
  - Cualquier otro byte no ASCII (por ejemplo `ñ`, `ü`, o tildes en Latin-1 de un solo byte)
    no se transforma; la palabra simplemente no coincidirá.
  - En los mensajes de error que repiten la palabra recibida (`err habitacion desconocida:
    <x>`, `err comando desconocido: <x>`) se devuelve la palabra ya normalizada (minúsculas,
    sin tildes).
- Prioridad: Must
- Criterios de aceptación:
  - Given reposo, When se envía `ocupado sála` (UTF-8), Then responde `ok sala`.
  - Given reposo, When se envía `OCUPADO COCÍNA` (UTF-8), Then responde `ok cocina`.
  - Given reposo con una habitación ocupada, When se envía `fréé` (UTF-8), Then responde
    `Liberado` y el LED se apaga.
  - Given reposo, When se envía `ocupado sal\xE1` (byte Latin-1 `E1` sin prefijo UTF-8),
    Then responde `err habitacion desconocida: ...` y ningún LED cambia.
- Verificación: Unit test (función de normalización con vectores de bytes) + Renode
  (envío de bytes UTF-8 por la UART).

### REQ-001-11: Plataforma propia para correr en la FRDM-MCXN947
- Descripción: el repo nuevo incluye **su propia copia** de todo lo necesario para correr en
  la placa (PA-11): CMSIS y headers de dispositivo del MCXN947 (core 0), startup y
  `system_MCXN947_cm33_core0`, linker script (flash 2 MB @0x0, RAM @0x20000000), drivers
  MCUXpresso SDK necesarios (como mínimo reloj, `fsl_gpio`, `fsl_port`, `fsl_lpuart`,
  `fsl_lpflexcomm`, `fsl_reset` y sus dependencias) y configuración de board (relojes y
  pines de LEDs y LPUART4). Pueden tomarse como referencia los de `frdm_mcxn947_baremetal`
  o el SDK de NXP, pero el repo nuevo no depende de ellos en tiempo de build. La aplicación
  (consola, parser, normalización, lógica de ocupación/contador, control de LEDs) se escribe
  desde cero.
- Prioridad: Must
- Criterios de aceptación:
  - Given el repo nuevo, When se revisa su árbol, Then contiene los directorios de
    plataforma (SDK/CMSIS, startup, linker, board) y cada archivo copiado de NXP conserva
    su cabecera de licencia original (BSD-3-Clause) y el README documenta la versión del SDK
    de origen. Forma aceptada (D-1): "SDK MCUXpresso mcux-sdk-ng posterior a 26.09.00" más
    una tabla con la versión de cada driver copiado (`fsl_clock`, `fsl_reset`, `fsl_common`,
    `fsl_gpio`, `fsl_port`, `fsl_lpflexcomm`, `fsl_lpuart`) y las revisiones de los headers
    del dispositivo; no se exige un número de release único.
  - Given el `.elf` generado, When se flashea en la FRDM-MCXN947 con el probe MCU-Link /
    J-Link, Then arranca desde reset sin depurador conectado y cumple REQ-001-01 y
    REQ-001-08.
  - Given el repo nuevo, When se revisan los fuentes de aplicación, Then ninguno es copia de
    los módulos de `src/` ni `examples/` de `frdm_mcxn947_baremetal` (revisión en PR).
- Verificación: revisión del árbol y del PR + HIL (flasheo y arranque en frío).

### REQ-001-12: Build, tests y CI propios del repo nuevo
- Descripción: el repo nuevo tiene su propio sistema de build, unit tests en PC, tests SIL
  en Renode y pipeline de CI (PA-10). Los crean el desarrollador de firmware (build y
  firmware), el tester (unit tests y Renode) y CI (pipeline).
- Prioridad: Must
- Criterios de aceptación:
  - Given un push o PR al repo nuevo, When corre el CI, Then se ejecutan como mínimo tres
    jobs: compilación cruzada del firmware (sin warnings, NFR-001-7), unit tests en PC y
    tests Renode; el pipeline falla si cualquiera falla.
  - Given el job de unit tests, When termina, Then cubre normalización, parser, máquina de
    estados reposo/ventana, contador y `free` (cada REQ-001-02..10 con al menos un test
    marcado con su ID).
  - Given el job de Renode, When termina, Then cubre arranque, ocupación, contador (al
    menos un escenario con 30 s reales de tiempo simulado: `window_30s.robot` con el `.elf`
    real), bloqueo, `free` en reposo/ventana/sin ocupación y touch sin efecto. El resto de
    escenarios puede usar el `.elf` fast a escala ×0,1 (D-3).
  - Given el job de Renode, When se prepara, Then obtiene la plataforma del simulador
    MCXN947_Visual_SIM en una versión fijada en el propio repo (no por ruta local a otro
    repositorio).
- Verificación: ejecución del pipeline en el repo nuevo (verde en `main`).

## Requerimientos no funcionales

- **NFR-001-1 Superloop no bloqueante**: durante la ventana no se usan esperas activas
  largas; el lazo sigue leyendo la UART. Tiempo máximo de una vuelta del lazo ≤ 5 ms
  (incluida la transmisión de una línea de ≤ 40 caracteres a 115200 baud, ≈ 3,5 ms). La
  secuencia de arranque (REQ-001-08) sí puede ser bloqueante porque ocurre antes de `ready`.
- **NFR-001-2 Precisión de tiempo**: base de tiempo de 1 ms (SysTick a 1 kHz desde el núcleo
  a 48 MHz con FRO_HF, ADR-02 de DES-001). Duración total de la ventana 30 000 ms ± 100 ms;
  separación entre líneas `cuenta` 1000 ms ± 50 ms. Verificación (D-2):
  - Renode, `window_30s.robot` (tiempo virtual exacto): ± 50 ms por línea y ± 100 ms en
    `cuenta 30`. Es la verificación formal de la tolerancia de ± 100 ms.
  - HIL-03: criterio de paso 30 s ± 0,5 s (REQ-001-04) y se **registra** el error medido.
    La decisión de no usar PLL0 se confirma si el error medido en HIL-03 está dentro de
    ± 100 ms (preliminar de H2: −20 ms). Si queda fuera de ± 100 ms (aunque dentro de
    ± 0,5 s), D-2 se reabre y el PO decide si se activa la contingencia PLL0 desde el cristal
    de 24 MHz a 48 MHz (ADR-09).
- **NFR-001-3 Latencia de respuesta**: ≤ 50 ms desde que llega el fin de línea hasta que
  sale el primer carácter de la respuesta y cambia el LED.
- **NFR-001-4 Robustez de la UART**: no se pierde la capacidad de recibir aunque el operador
  envíe 100 caracteres seguidos sin pausa (pegar texto) durante la ventana; después, un
  comando válido enviado tras `listo` se acepta. Líneas de más de 64 caracteres (supuesto
  S-5) se tratan como inválidas: en reposo `err comando desconocido: <primeros caracteres>`,
  en ventana `Error bloque inminente`; en ningún caso se desborda el búfer.
- **NFR-001-5 Testeabilidad**: la lógica (normalización, parser, máquina de estados
  reposo/ventana, cálculo del contador, `free`) no accede a registros y se prueba con un
  framework de unit tests en el PC (Unity + CTest recomendado) con tiempo inyectado.
- **NFR-001-6 Recursos**: imagen completa ≤ 32 KB de flash y ≤ 8 KB de RAM estática
  (.data + .bss, sin contar pila) (supuesto S-6). Sin interrupciones aparte de la base de
  tiempo (la UART puede leerse por sondeo; si el arquitecto elige IRQ de RX, debe
  justificarlo).
- **NFR-001-7 Compilación**: sin warnings con `-Wall -Wextra` como mínimo, en el job de
  build del CI del repo nuevo.
- **NFR-001-8 Autocontención**: el build del repo nuevo solo requiere herramientas
  instaladas (toolchain `arm-none-eabi-gcc`, CMake, Renode) y el contenido del propio repo
  más dependencias fijadas por versión; cero rutas a otros directorios de `D:\MCU`.

## Recursos de hardware

| Recurso | Pin / instancia | Modo | IRQ / prioridad | Reloj | Conflictos |
|---|---|---|---|---|---|
| LED rojo (cocina) | P0_10 (GPIO0) | Salida, activo en bajo | No | n/a | Ninguno (firmware independiente) |
| LED verde (comedor) | P0_27 (GPIO0) | Salida, activo en bajo | No | n/a | Ninguno |
| LED azul (sala) | P1_2 (GPIO1) | Salida, activo en bajo | No | n/a | Ninguno: el touch no se usa en este proyecto |
| Consola | LPUART4 / FC4: RXD P1_8, TXD P1_9 (ALT2) | 115200 8N1 | No (sondeo) por defecto | FRO_12M (igual que la referencia) | Ninguno |
| Base de tiempo | SysTick (ADR-02 de DES-001) | 1 kHz | SysTick, prioridad mínima (única IRQ) | Núcleo 48 MHz (FRO_HF; sin PLL0, D-2) | Ninguno |
| Touch pad | P1_3, TSI0 canal 3 | **No se inicializa** | No | n/a | n/a |

No se necesitan pines, instancias FlexComm, canales ni IRQ adicionales. Es un binario de otro
repositorio: no comparte recursos en tiempo de ejecución con `frdm_mcxn947_baremetal` (se
flashea uno u otro en la placa).

## Dependencias

- **Repositorio nuevo** `D:\MCU\casa_inteligente_mcxn947` (PA-10): lo crean el desarrollador
  de firmware, el tester y CI, con build, unit tests, Renode y pipeline propios
  (REQ-001-12). Patrón de ramas y release recomendado: el mismo que `frdm_mcxn947_baremetal`
  (supuesto S-10).
- **Plataforma copiada** (PA-11, REQ-001-11): drivers MCUXpresso SDK, CMSIS, startup,
  linker y board del MCXN947, tomados como referencia de `frdm_mcxn947_baremetal`
  (`sdk/`, `linker/`, `board/`) o del SDK de NXP; copiados al repo nuevo, sin dependencia de
  build hacia este repo.
- **No** se reutilizan los módulos de aplicación de `src/` (`led`, `touch`, `touch_detect`,
  `systick`, `periodic`, `console`, `i2c_bus`, `adc`, `button`, `shell`, `version`) ni
  `examples/periph_demo`: la aplicación se escribe desde cero (PA-6).
- **Simulador MCXN947_Visual_SIM** (Renode): ya modela LPUART4, LEDs y TSI; el repo nuevo
  lo consume en una versión fijada: `sim.json` de este repo (v1.0.0 + SHA-256).
- Probe MCU-Link / J-Link para el flasheo y la prueba HIL.

Features previas requeridas: ninguna.

## Fuera de alcance

- Cualquier cambio en `frdm_mcxn947_baremetal` (código, build, CI, tests), salvo la retirada
  de este documento (hecha en T1.1).
- Cambios en el simulador MCXN947_Visual_SIM (si hicieran falta, serían otra feature en ese
  repo).
- Fuentes de ocupación distintas de la UART (sensores PIR, touch, botones, I2C).
- Uso del touch, botones SW2/SW3, ADC o I2C en este proyecto.
- Varias habitaciones ocupadas a la vez.
- Liberar una habitación concreta (`free` libera la única ocupada).
- Persistencia del estado tras reset o corte de energía.
- Cambiar el periodo de 30 s en tiempo de ejecución.
- Mostrar los segundos restantes en el mensaje de error (PA-9).
- Tildes en codificaciones distintas de UTF-8 (Latin-1, CP850).
- Uso del core 1.

## Supuestos y riesgos

Supuestos aceptados por defecto (no objetados por el usuario; revisables):

- **S-1**: "encender el LED para indicar que está bien" se interpreta como confirmación de
  que el reporte se aceptó; el LED queda como indicador de ocupación (confirmado por PA-5).
- **S-2**: el operador usa un terminal serie a 115200 8N1 con codificación UTF-8.
- **S-3**: la respuesta a PA-1 se refiere al formato `ocupado <habitación>`; no se acepta
  solo el nombre (`cocina`) ni letras sueltas.
- **S-4**: cada color de la secuencia de arranque dura 150–500 ms, para que sea visible y el
  banner llegue en ≤ 3 s.
- **S-5**: longitud máxima de línea 64 caracteres (el comando más largo, `ocupado comedor`,
  tiene 15).
- **S-6**: presupuesto de memoria (≤ 32 KB flash, ≤ 8 KB RAM estática) estimado por el PO;
  el arquitecto puede ajustarlo justificando el uso de los drivers del SDK.
- **S-7**: respuesta de `free` sin ninguna habitación ocupada: `err sin ocupacion` (el
  usuario fijó que `free` solo actúa con ocupación, PA-13, pero no el texto). Coherente con
  el prefijo `err` del resto de errores en reposo.
- **S-8**: `free` con argumentos: `err uso: free` en reposo y `Error bloque inminente` en la
  ventana; no cambia nada.
- **S-9** (confirmado en H1): repo `D:\MCU\casa_inteligente_mcxn947`; firmware y banner
  `casa_inteligente`.
- **S-10** (confirmado en H1): repo remoto en GitHub
  (https://github.com/jesf9203/casa_inteligente_mcxn947) con GitHub Actions, ramas
  `main`/`developer` protegidas y semantic-release (pre-release `v1.0.0-dev.2` publicado).
Supuestos confirmados por el usuario el 2026-12-18 ("Sí, confirma los tres supuestos", C-4):

- **S-11** (O-1 de DES-001; confirmado por el usuario): en `err comando desconocido: <x>` y
  `err habitacion desconocida: <x>` se repite la palabra normalizada truncada a 32 bytes. Una
  línea de más de 64 B es inválida aunque su exceso sean solo espacios (p. ej. `free` + 70
  espacios), y si sus primeros 64 B son blancos no hay respuesta, como con una línea vacía.
- **S-12** (O-2 de DES-001; confirmado por el usuario): la placa **no** hace eco de lo
  tecleado; el operador activa el eco local del terminal (se documenta en el README). Pedir
  eco sería un cambio de requisito.
- **S-13** (O-7 de DES-001; confirmado por el usuario): por encima de NFR-001-4 (ráfagas
  mayores que la capacidad de la UART), las respuestas pueden retrasarse por la
  contrapresión y, si el búfer RX de 256 B se llena, se descartan bytes de entrada (la línea
  afectada queda inválida). Nunca se bloquea el firmware ni se pierde una línea
  `cuenta`/`listo`. Comportamiento documentado, no un defecto.

Riesgos:

- **R-1 (desbordamiento de RX)**: mitigado en el diseño (DES-001 ADR-01: sondeo sin bloqueo
  con búferes en RAM y limpieza explícita del flag de overrun). Renode no simula el overrun
  real (RK-1 del diseño), así que la verificación efectiva es HIL-06 + HIL-08 en H3.
- **R-2 (tests Renode de 30 s)**: mitigado (D-3): `.elf` fast con tick de 100 ms para los
  escenarios funcionales y una sola suite con 30 s reales (`window_30s.robot`). El job de
  Renode tardaba ~1 min en H1; límite del job 15 min.
- **R-4 (alcance de la primera iteración)**: **cerrado**. El trabajo se ordenó en tres hitos
  dentro de la feature; H1 (plataforma, build, CI) y H2 (lógica y unit tests) se completaron
  sin necesidad de dividir la FEAT.
- **R-5 (licencias y versión del SDK)**: **cerrado** por D-1. Todos los archivos NXP salen de
  una misma fuente (commit de referencia único, ADR-05), conservan BSD-3-Clause y la versión
  está documentada en el README con la forma aceptada.
- **R-6 (documentos en dos repos)**: **cerrado**. T1.1 movió el documento y el backlog; ya no
  existen en `frdm_mcxn947_baremetal`.
- **R-7 (exactitud de FRO_HF en placa)**: el oscilador interno podría no garantizar
  ± 100 ms en 30 s (0,33 %); su tolerancia no se confirmó en el datasheet. Probabilidad baja
  (preliminar −20 ms). Mitigación: D-2 condicionada a HIL-03; contingencia PLL0 (ADR-09).

(El antiguo R-3, alcance de "desde cero" sin SDK, queda eliminado: PA-11 confirma que se
usan los drivers NXP.)

## Preguntas abiertas

Ninguna. PA-1 a PA-14 respondidas (ver tabla de trazabilidad); O-5, O-6, O-8 y O-10 del
diseño resueltas con D-1, D-2, D-4 y D-3. S-11 a S-13 confirmados por el usuario (C-4).
Los supuestos S-2 a S-8 siguen aceptados por defecto y pueden revisarse sin bloquear el
desarrollo.

- ~~PA-14 (licencia del código propio, O-8 de DES-001)~~: **cerrada** (2026-12-18). El
  usuario eligió BSD-3-Clause; ver D-4.

## Definition of Done

- [x] Preguntas abiertas PA-1 a PA-13 respondidas y documento aprobado
- [x] Observaciones O-5, O-6 y O-10 del diseño resueltas (D-1, D-2, D-3; D-2 condicionada a
      HIL-03)
- [x] Repo nuevo `D:\MCU\casa_inteligente_mcxn947` creado con plataforma propia (REQ-001-11)
      y compilando desde un clone limpio sin depender de `frdm_mcxn947_baremetal` (H1, CI-01)
- [x] Este documento y su entrada del backlog movidos a
      `D:\MCU\casa_inteligente_mcxn947\docs\requirements\` y retirados de
      `frdm_mcxn947_baremetal` (T1.1)
- [ ] Criterios de aceptación verificados con el método indicado (unit, Renode, HIL)
- [x] Unit tests de la lógica (normalización, parser, máquina de estados, contador, `free`)
      añadidos y pasando en el CI del repo nuevo (H2, CI-02 exige REQ-001-02..10)
- [ ] Tests Renode del repo nuevo (arranque, ocupación, contador, bloqueo, `free` en
      reposo/ventana/sin ocupación, touch sin efecto) añadidos y pasando en su CI
- [ ] Pipeline de CI propio del repo nuevo (build + unit + Renode) en verde en `main`
- [ ] Prueba HIL manual en la placa: secuencia de arranque, los 3 colores, bloqueo con
      `Error bloque inminente`, `free` dentro y fuera de la ventana (`Liberado`), `free` sin
      ocupación (`err sin ocupacion`), 30 s ± 0,5 s, con el error medido de la ventana
      registrado frente a ± 100 ms para confirmar D-2 (HIL-001)
- [ ] README del repo nuevo: cómo compilar, flashear, correr tests, versión del SDK NXP y
      protocolo de consola
- [ ] `LICENSE` (BSD-3-Clause, D-4) presente en la raíz y mencionado en el README, incluida
      la nota de que los archivos de terceros en `sdk/` conservan sus licencias
- [ ] Sin warnings de compilación

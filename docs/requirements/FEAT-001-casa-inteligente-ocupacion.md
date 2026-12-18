# FEAT-001: Casa inteligente: ocupación por UART con indicación en LED y bloqueo de 30 s

> Estado: **Aprobado**. Las 13 preguntas abiertas (PA-1 a PA-13) están respondidas por el
> usuario. Quedan supuestos no bloqueantes (S-3 a S-10) aceptados por defecto y revisables.
>
> **Ubicación definitiva:** este documento se redactó en `frdm_mcxn947_baremetal` porque el
> repositorio de destino aún no existe. Cuando se cree el repositorio nuevo
> `D:\MCU\casa_inteligente_mcxn947` (PA-10), este archivo y la entrada del backlog deben
> **moverse** a `D:\MCU\casa_inteligente_mcxn947\docs\requirements\`. El PO no crea el
> repositorio: lo crean el desarrollador de firmware, el tester y CI.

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
  listo. El repositorio `frdm_mcxn947_baremetal` no se modifica (salvo retirar este documento
  cuando se mueva).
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
- Verificación: Unit test (lógica de la cuenta con tiempo inyectado) + Renode (tiempo virtual
  entre líneas) + HIL con cronómetro (30 s ± 0,5 s observados).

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
- Verificación: Unit test (máquina de estados) + Renode.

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
- Verificación: Unit test (máquina de estados) + Renode (LED Tester y UART) + HIL.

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
    su cabecera de licencia original (BSD-3-Clause) y el repo incluye la versión del SDK de
    origen documentada en el README.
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
    menos un escenario con 30 s reales de tiempo simulado, ver R-2), bloqueo, `free` en
    reposo/ventana/sin ocupación y touch sin efecto.
  - Given el job de Renode, When se prepara, Then obtiene la plataforma del simulador
    MCXN947_Visual_SIM en una versión fijada en el propio repo (no por ruta local a otro
    repositorio).
- Verificación: ejecución del pipeline en el repo nuevo (verde en `main`).

## Requerimientos no funcionales

- **NFR-001-1 Superloop no bloqueante**: durante la ventana no se usan esperas activas
  largas; el lazo sigue leyendo la UART. Tiempo máximo de una vuelta del lazo ≤ 5 ms
  (incluida la transmisión de una línea de ≤ 40 caracteres a 115200 baud, ≈ 3,5 ms). La
  secuencia de arranque (REQ-001-08) sí puede ser bloqueante porque ocurre antes de `ready`.
- **NFR-001-2 Precisión de tiempo**: base de tiempo de 1 ms (por ejemplo SysTick a 1 kHz;
  decisión del arquitecto). Duración total de la ventana 30 000 ms ± 100 ms; separación entre
  líneas `cuenta` 1000 ms ± 50 ms.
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
| Base de tiempo | SysTick (propuesta) | 1 kHz | SysTick | Núcleo 48 MHz (FRO_HF) | Ninguno |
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
  lo consume en una versión fijada (como hace `sim.json` en este repo).
- Probe MCU-Link / J-Link para el flasheo y la prueba HIL.

Features previas requeridas: ninguna.

## Fuera de alcance

- Cualquier cambio en `frdm_mcxn947_baremetal` (código, build, CI, tests), salvo retirar
  este documento cuando se mueva al repo nuevo.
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
- **S-9**: nombre y ruta del repo nuevo: `D:\MCU\casa_inteligente_mcxn947`; nombre del
  firmware y del banner: `casa_inteligente`.
- **S-10**: CI del repo nuevo en GitHub Actions con el mismo patrón que
  `frdm_mcxn947_baremetal` (ramas `main`/`developer`, semantic-release, ramas protegidas);
  la creación del repo remoto la decide CI/orquestador.

Riesgos:

- **R-1 (desbordamiento de RX)**: si la UART se lee por sondeo y el lazo tarda al imprimir,
  el LPUART puede marcar overrun y dejar de entregar datos hasta limpiar el flag. NFR-001-4
  existe para detectarlo; el arquitecto decide FIFO, limpieza del flag o IRQ de RX.
- **R-2 (tests Renode de 30 s)**: cada escenario consume ≥ 30 s de tiempo simulado y puede
  alargar el job de Renode. Mitigación: duración configurable en compilación solo para
  tests, verificando los 30 s reales al menos en un escenario (REQ-001-12).
- **R-4 (alcance de la primera iteración)**: montar el repo desde cero (plataforma, build,
  Unity, Renode, CI) además de la aplicación amplía la iteración. Mitigación: ordenar el
  trabajo en hitos dentro de la feature: (1) plataforma + build + LED/UART "hola" en placa
  y Renode con CI verde; (2) lógica de aplicación con unit tests; (3) tests Renode
  completos y HIL. Si el hito 1 supera una iteración, el PO propone dividirlo en una FEAT
  de plataforma aparte.
- **R-5 (licencias y versión del SDK)**: los archivos NXP copiados deben conservar sus
  cabeceras de licencia y la versión de origen; mezclar archivos de versiones distintas del
  SDK puede dar errores sutiles. Mitigación: copiar todo de una misma versión y documentarla
  (REQ-001-11).
- **R-6 (documentos en dos repos)**: hasta que se mueva este documento al repo nuevo, existe
  riesgo de editar copias divergentes. Mitigación: al crear el repo, mover (no copiar) el
  documento y la entrada del backlog en el mismo cambio.

(El antiguo R-3, alcance de "desde cero" sin SDK, queda eliminado: PA-11 confirma que se
usan los drivers NXP.)

## Preguntas abiertas

Ninguna bloqueante. PA-1 a PA-13 respondidas (ver tabla de trazabilidad). Los supuestos
S-3 a S-10 pueden revisarse en cualquier momento sin bloquear el diseño.

## Definition of Done

- [x] Preguntas abiertas PA-1 a PA-13 respondidas y documento aprobado
- [ ] Repo nuevo `D:\MCU\casa_inteligente_mcxn947` creado con plataforma propia (REQ-001-11)
      y compilando desde un clone limpio sin depender de `frdm_mcxn947_baremetal`
- [ ] Este documento y su entrada del backlog movidos a
      `D:\MCU\casa_inteligente_mcxn947\docs\requirements\` y retirados de
      `frdm_mcxn947_baremetal`
- [ ] Criterios de aceptación verificados con el método indicado (unit, Renode, HIL)
- [ ] Unit tests de la lógica (normalización, parser, máquina de estados, contador, `free`)
      añadidos y pasando en el CI del repo nuevo
- [ ] Tests Renode del repo nuevo (arranque, ocupación, contador, bloqueo, `free` en
      reposo/ventana/sin ocupación, touch sin efecto) añadidos y pasando en su CI
- [ ] Pipeline de CI propio del repo nuevo (build + unit + Renode) en verde en `main`
- [ ] Prueba HIL manual en la placa: secuencia de arranque, los 3 colores, bloqueo con
      `Error bloque inminente`, `free` dentro y fuera de la ventana (`Liberado`), `free` sin
      ocupación (`err sin ocupacion`), 30 s ± 0,5 s
- [ ] README del repo nuevo: cómo compilar, flashear, correr tests, versión del SDK NXP y
      protocolo de consola
- [ ] Sin warnings de compilación

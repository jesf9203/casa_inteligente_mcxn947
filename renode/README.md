# Tests SIL con Renode

Estos tests corren **el mismo `.elf`** que se programa en la tarjeta en una
FRDM-MCXN947 simulada. El simulador (modelos de periféricos, plataforma y palabras
clave de Robot) vive en otro repo:
[MCXN947_Visual_SIM](https://github.com/jesf9203/MCXN947_Visual_SIM). Ahí está
documentado qué se modela y qué no.

```
sim.json                 qué versión del simulador usa este firmware (versión + SHA-256)
cmake/get_sim.cmake      la descarga en build/sim y verifica su SHA-256
renode/tests/*.robot     tests de este firmware
renode/run_tests.ps1     corre los tests (Windows)
```

Se usan dos `.elf` del mismo build (DES-001, ADR-03):

| ELF | `HOUSE_TICK_MS` | Para qué |
|---|---|---|
| `build/debug/casa_inteligente.elf` | 1000 | el firmware real: `boot.robot` y la ventana de 30 s |
| `build/debug/casa_inteligente_fast.elf` | 100 | escenarios funcionales con la ventana en 3 s (no se publica) |

## Suites

| Suite | ELF | Qué verifica |
|---|---|---|
| `boot.robot` | real | RN-01: secuencia R → G → B (cada color en solitario 150–500 ms), todo apagado, banner `casa_inteligente v…` y `ready` en ≤ 3 s virtuales (REQ-001-01, REQ-001-08). RN-02: LEDs apagados tras `ready`, TSI sin inicializar (reloj apagado, registros y P1_3 en reset) y tocar el pad sin efecto (REQ-001-08) |
| `commands.robot` | fast | RN-20…RN-32: ocupación y LED (una habitación a la vez, nunca dos LEDs encendidos), espacios/tabuladores/mayúsculas y fines de línea `\r`, `\n`, `\r\n`, tildes UTF-8 byte a byte, errores en reposo, bloqueo en la ventana, `free` en reposo/ventana/sin ocupación/con argumentos, touch sin efecto, 100 caracteres seguidos y línea de 70 B, latencias ≤ 50 ms (REQ-001-02, -03, -05, -07…-10, NFR-001-1, -3, -4) |
| `window_30s.robot` | real | RN-10: ventana de 30 s reales (`cuenta N` en N s ± 50 ms, separaciones 1000 ± 50 ms, deriva ≤ 100 ms, `listo` ≤ 10 ms tras `cuenta 30`, rechazo a 29,9 s, LED mantenido 5 s). RN-11: latencias ≤ 50 ms con el `.elf` real (REQ-001-04, -05, -06, NFR-001-2, -3) |

Archivos de apoyo (no son suites): `common.resource` (palabras clave comunes: `Tiempo Virtual`,
`LED En Instante`, `Solo Encendido`, `Respuesta`, `Silencio`…) y `sim_helpers.py` (se carga en
el monitor de Renode: registra cada cambio de LED en orden exacto, para comprobar que nunca hay
dos encendidos ni parpadeos, y envía bytes exactos a la RX del LPUART4). Para enviar texto se usa
`Enviar`/`Enviar Bytes`, no `Write To Uart`: en Renode 1.17.1 ese keyword no llegó a entregar los
bytes al firmware en las pruebas.

Todas las suites miden en **tiempo virtual**: los testers de LED y de UART pausan la
emulación justo en el evento (`pauseEmulation=true`) y se lee
`machine GetTimeSourceInfo`. Nunca se usa el reloj del PC.

El `Test Teardown` (`Terminar Prueba`, del simulador) falla si el firmware accedió a un
periférico sin reloj o en reset.

## Instalación (una vez)

Renode y el entorno de Python van en `..\tools`, fuera del repo (por defecto
`..\tools\renode` y `..\tools\renode-venv`; se pueden cambiar con `RENODE_DIR` y
`RENODE_VENV`): ver
[Instalación](https://github.com/jesf9203/MCXN947_Visual_SIM#instalación-una-vez)
en el repo del simulador. El simulador no hay que instalarlo: se descarga solo.

## Uso

Compila primero (`cmake --preset debug` y `cmake --build --preset debug`).

```powershell
.\renode\run_tests.ps1               # todas las suites
.\renode\run_tests.ps1 boot          # solo el arranque
```

Reporte en `build\renode-results\report.html` (y `log.html` con el detalle y los
tiempos virtuales medidos).

**En CI**: el job `renode-tests` corre todas las suites en Linux con el firmware que
compila el job `build`, usando `cmake -P cmake/get_sim.cmake` y las variables
`SIM_DIR`/`SIM_ELF_DIR`. Si fallan, no se publica el release.

**Simulación interactiva**:

```powershell
cmake -P cmake/get_sim.cmake
..\tools\renode\renode.exe -e '$bin=@build/debug/casa_inteligente.elf; include @build/sim/renode/frdm_mcxn947.resc; start'
```

## Actualizar el simulador

1. Copia la versión y el SHA-256 del paquete:

   ```powershell
   gh release view v1.0.0 -R jesf9203/MCXN947_Visual_SIM --json assets -q '.assets[] | .name, .digest'
   ```

2. Ponlos en `sim.json` (el hash sin el prefijo `sha256:`).
3. Corre los tests y abre el PR.

## Cambiar el simulador y el firmware a la vez

Apunta `SIM_DIR` a tu clon del simulador para probar cambios sin publicarlos
(solo para desarrollar el simulador; el CI usa siempre `sim.json`):

```powershell
$env:SIM_DIR = '<ruta a tu clon de MCXN947_Visual_SIM>'
.\renode\run_tests.ps1
Remove-Item Env:SIM_DIR      # vuelve a la versión de sim.json
```

Cuando funcione: PR y release en el simulador, y después actualiza `sim.json` aquí.

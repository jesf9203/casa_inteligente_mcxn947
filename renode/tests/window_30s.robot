*** Settings ***
Documentation       Ventana real de 30 s con el firmware real (casa_inteligente.elf,
...                 HOUSE_TICK_MS=1000): el único escenario con 30 s reales de tiempo simulado
...                 que pide REQ-001-12 (R-2).
...                 RN-10 (REQ-001-04, -05, -06, NFR-001-2): cadencia y deriva de "cuenta 1..30",
...                 "listo" inmediato, rechazo a 29,9 s sin alterar la cadencia, LED mantenido
...                 5 s tras "listo" y nuevo reporte aceptado.
...                 RN-11 (NFR-001-3): latencias de respuesta y de LED en el .elf real.
...                 Todos los instantes se toman con la emulación en pausa en el evento
...                 (pauseEmulation=true) y se miden respecto al instante de "ok".
Resource            common.resource
Test Setup          Preparar Y Arrancar
Test Teardown       Terminar Prueba
Suite Teardown      Reset Emulation

*** Variables ***
${ELF}              ${BUILD_DIR}${/}casa_inteligente.elf
${ERR_BLOQUE}       Error bloque inminente
${TOL_LINEA}        0.050
${TOL_TOTAL}        0.100
${TOL_LISTO}        0.010

*** Keywords ***
Preparar Y Arrancar
    Preparar Placa
    Cargar Ayudas
    Pasar El Arranque
    Todos Apagados    tras ready (sin ningún reporte)

Comprobar Cuenta
    [Documentation]    "cuenta ${n}" en t0 + n s +- 50 ms y separación con la anterior 1000 +- 50 ms.
    [Arguments]    ${n}    ${t}    ${t0}    ${t_prev}
    ${rel}=    Evaluate    ${t} - ${t0}
    ${err}=    Evaluate    abs(${rel} - ${n})
    Should Be True    ${err} <= ${TOL_LINEA}
    ...    REQ-001-04: "cuenta ${n}" llegó a ${rel} s de "ok" (esperado ${n} s +- ${TOL_LINEA} s)
    ${sep}=    Evaluate    ${t} - ${t_prev}
    ${e_sep}=    Evaluate    abs(${sep} - 1.0)
    Should Be True    ${e_sep} <= ${TOL_LINEA}
    ...    NFR-001-2: separación entre "cuenta ${n}" y la anterior de ${sep} s (1 s +- ${TOL_LINEA} s)
    RETURN    ${sep}

*** Test Cases ***
RN-10 Ventana De 30 s Reales
    [Documentation]    REQ-001-04 criterios 1, 2 y 3; REQ-001-05 (rechazo sin alterar la cadencia);
    ...                REQ-001-06; NFR-001-2.
    ...                "ocupado sala" -> "ok sala" (t0). 30 líneas "cuenta N" exactas, en orden,
    ...                sin otras líneas en medio, en t0 + N s +- 50 ms, separaciones 1000 +- 50 ms
    ...                y "cuenta 30" en t0 + 30 s +- 100 ms; la siguiente línea es "listo" y llega
    ...                <= 10 ms después. En "cuenta 29" + 0,9 s (t0 + 29,9 s): "ocupado comedor"
    ...                -> "Error bloque inminente" y el azul sigue. Tras "listo", el azul se
    ...                mantiene 5 s sin líneas nuevas y luego "ocupado sala" -> "ok sala".
    ${m}=    Marcar LEDs
    ${t0}=    Ocupar    sala
    Solo Encendido    ${BLUE}    azul    REQ-001-03
    @{seps}=    Create List
    ${t_prev}=    Set Variable    ${t0}
    FOR    ${n}    IN RANGE    1    31
        ${t}=    Siguiente Linea Debe Ser    cuenta ${n}    REQ-001-04    timeout=1.2
        ${sep}=    Comprobar Cuenta    ${n}    ${t}    ${t0}    ${t_prev}
        Append To List    ${seps}    ${sep}
        IF    ${n} == 1
            ${t1}=    Set Variable    ${t}
        END
        IF    ${n} == 29
            # Rechazo a t0 + 29,9 s (REQ-001-04 criterio 3).
            Execute Command    emulation RunFor "0.9"
            ${t_env}=    Tiempo Virtual
            ${lat}=    Respuesta    ocupado comedor    ${ERR_BLOQUE}    REQ-001-05 (a 29,9 s)
            ${rel_env}=    Evaluate    ${t_env} - ${t0}
            Solo Encendido    ${BLUE}    azul    REQ-001-05
        END
        ${t_prev}=    Set Variable    ${t}
    END
    ${t30}=    Set Variable    ${t}
    ${deriva}=    Evaluate    ${t30} - ${t0} - 30
    Should Be True    abs(${deriva}) <= ${TOL_TOTAL}
    ...    NFR-001-2: "cuenta 30" a ${t30} - ${t0} s de "ok" (deriva ${deriva} s, máximo ${TOL_TOTAL} s)
    ${t_listo}=    Siguiente Linea Debe Ser    listo    REQ-001-04: tras "cuenta 30" debe llegar "listo"    timeout=0.5
    ${d_listo}=    Evaluate    ${t_listo} - ${t30}
    Should Be True    ${d_listo} <= ${TOL_LISTO}
    ...    REQ-001-04: "listo" llegó ${d_listo} s después de "cuenta 30" (máximo ${TOL_LISTO} s)
    ${smin}=    Evaluate    min($seps)
    ${smax}=    Evaluate    max($seps)
    ${r1}=      Evaluate    ${t1} - ${t0}
    ${r30}=     Evaluate    ${t30} - ${t0}
    ${rl}=      Evaluate    ${t_listo} - ${t0}
    Log To Console    \nRN-10 (s desde "ok sala"; ok a ${t0} s virtuales): cuenta 1=${r1} cuenta 30=${r30} listo=${rl} (listo - cuenta 30=${d_listo}); separaciones min=${smin} max=${smax}; deriva en cuenta 30=${deriva}; rechazo enviado a ${rel_env} s con latencia ${lat} s

    # REQ-001-06: el azul sigue encendido 5 s después de "listo", sin comandos ni líneas nuevas.
    Mantener Encendido    ${BLUE}    azul    5    REQ-001-06
    Should Not Be On Uart    .+    treatAsRegex=true    timeout=0.001
    Execute Command    pause
    Solo Encendido    ${BLUE}    azul    REQ-001-06
    Nunca Dos LEDs Desde    ${m}    REQ-001-03
    Ocupar    sala
    Solo Encendido    ${BLUE}    azul    REQ-001-04

RN-11 Latencias En El Firmware Real
    [Documentation]    NFR-001-3 con el .elf real: (instante de la respuesta - instante del
    ...                envío) <= 50 ms para "err comando desconocido: x", "ok", "Error bloque
    ...                inminente" y "Liberado"; el LED cambia en <= 50 ms.
    ${l_err}=    Respuesta    x    err comando desconocido: x    REQ-001-07
    ${t0}=    Enviar    ocupado cocina
    ${t_led}=    LED En Instante    ${RED}    true    NFR-001-3: el rojo no se encendió    timeout=${LATENCIA_MAX}
    ${l_led_on}=    Evaluate    ${t_led} - ${t0}
    ${t1}=    Siguiente Linea Debe Ser    ok cocina    REQ-001-02
    ${l_ok}=    Evaluate    ${t1} - ${t0}
    Should Be True    ${l_ok} <= ${LATENCIA_MAX}    NFR-001-3: "ok cocina" a ${l_ok} s del envío
    Solo Encendido    ${RED}    rojo    REQ-001-03
    Siguiente Linea Debe Ser    cuenta 1    REQ-001-04    timeout=1.2
    ${l_blq}=    Respuesta    ocupado sala    ${ERR_BLOQUE}    REQ-001-05
    ${t0}=    Enviar    free
    ${t_led}=    LED En Instante    ${RED}    false    NFR-001-3: el rojo no se apagó    timeout=${LATENCIA_MAX}
    ${l_led_off}=    Evaluate    ${t_led} - ${t0}
    ${t1}=    Siguiente Linea Debe Ser    Liberado    REQ-001-09
    ${l_lib}=    Evaluate    ${t1} - ${t0}
    Should Be True    ${l_lib} <= ${LATENCIA_MAX}    NFR-001-3: "Liberado" a ${l_lib} s del envío
    Todos Apagados    tras "free"    REQ-001-09
    Log To Console    \nRN-11 latencias (s): err comando desconocido=${l_err} ok=${l_ok} rojo on=${l_led_on} Error bloque=${l_blq} Liberado=${l_lib} rojo off=${l_led_off}

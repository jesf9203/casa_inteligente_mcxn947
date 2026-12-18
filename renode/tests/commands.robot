*** Settings ***
Documentation       Escenarios funcionales de la consola con casa_inteligente_fast.elf
...                 (HOUSE_TICK_MS=100: la ventana de 30 "cuentas" dura 3 s virtuales).
...                 Un caso por cada ID RN-20 ... RN-32 de la tabla "Casos Renode" de DES-001.
...                 Escala (DES-001): los plazos de la ventana se multiplican por 0,1 ("35 s sin
...                 cuenta" -> 3,5 s); las latencias (<= 50 ms) y la permanencia de los LEDs no.
...                 Envío = bytes exactos en la RX del LPUART4 (sim_helpers.py), por defecto
...                 terminados en \\r. Las respuestas se comparan completas (no por subcadena) y
...                 en secuencia: "Siguiente Linea Debe Ser" no se salta ninguna línea.
...                 Los cambios de LED se comprueban con los LED Tester y, además, con un
...                 registro de eventos en orden exacto (sim_helpers.py) para "nunca dos LEDs a
...                 la vez" y "el LED no cambia".
Resource            common.resource
Test Setup          Preparar Y Arrancar
Test Teardown       Terminar Prueba
Suite Teardown      Reset Emulation

*** Variables ***
${ELF}              ${BUILD_DIR}${/}casa_inteligente_fast.elf
${TICK}             0.1
${ERR_BLOQUE}       Error bloque inminente
${ERR_USO_OCUPADO}  err uso: ocupado <cocina|sala|comedor>

*** Keywords ***
Preparar Y Arrancar
    Preparar Placa
    Cargar Ayudas
    Pasar El Arranque
    Todos Apagados    tras ready (sin ningún reporte)

Esperar Listo
    [Documentation]    Tras "ok <hab>": cuenta 1..30 y listo, en secuencia.
    Cuentas Hasta Listo    1    ${TICK}

Ocupar Y Esperar Listo
    [Arguments]    ${hab}
    Ocupar    ${hab}
    Esperar Listo

Instantes De Las Cuentas
    [Documentation]    Consume cuenta ${desde}..30 y listo; devuelve la lista de instantes de las cuentas.
    [Arguments]    ${desde}
    @{ts}=    Create List
    FOR    ${n}    IN RANGE    ${desde}    31
        ${t}=    Siguiente Linea Debe Ser    cuenta ${n}    REQ-001-04    timeout=0.2
        Append To List    ${ts}    ${t}
    END
    Siguiente Linea Debe Ser    listo    REQ-001-04: tras "cuenta 30" debe llegar "listo"    timeout=0.2
    RETURN    ${ts}

Latencia De LED
    [Documentation]    Tras un envío en ${t_envio}: el LED toma ${estado} en <= 50 ms (NFR-001-3).
    [Arguments]    ${tester}    ${estado}    ${nombre}    ${t_envio}    ${req}
    ${t}=    LED En Instante    ${tester}    ${estado}    ${req}: el LED ${nombre} no pasó a ${estado}
    ...    timeout=${LATENCIA_MAX}
    ${lat}=    Evaluate    ${t} - ${t_envio}
    Should Be True    ${lat} <= ${LATENCIA_MAX}
    ...    NFR-001-3: el LED ${nombre} cambió ${lat} s después del envío (máximo ${LATENCIA_MAX} s)
    RETURN    ${lat}

*** Test Cases ***
RN-20 Ocupado Cocina Enciende Solo El Rojo
    [Documentation]    REQ-001-02 criterio 1 y REQ-001-03 criterio 1: "ocupado cocina" ->
    ...                "ok cocina" en <= 50 ms; rojo encendido en <= 50 ms, verde y azul apagados,
    ...                y arranca la ventana ("cuenta 1").
    ${m}=    Marcar LEDs
    ${t0}=    Enviar    ocupado cocina
    ${lat_led}=    Latencia De LED    ${RED}    true    rojo    ${t0}    REQ-001-03
    Solo Encendido    ${RED}    rojo    REQ-001-03
    ${t1}=    Siguiente Linea Debe Ser    ok cocina    REQ-001-02
    ${lat}=    Evaluate    ${t1} - ${t0}
    Should Be True    ${lat} <= ${LATENCIA_MAX}
    ...    NFR-001-3: "ok cocina" llegó ${lat} s después del envío (máximo ${LATENCIA_MAX} s)
    Nunca Dos LEDs Desde    ${m}    REQ-001-03
    Siguiente Linea Debe Ser    cuenta 1    REQ-001-04: tras "ok cocina" empieza la ventana    timeout=0.2
    Log    ok cocina a ${lat} s, rojo a ${lat_led} s del envío

RN-21 Espacios Tabuladores Mayusculas Y Fines De Linea
    [Documentation]    REQ-001-02 criterios 2 y 3 y protocolo (fin \\r, \\n o \\r\\n):
    ...                "OCUPADO   Sala  " -> "ok sala"; "Ocupado<TAB>COMEDOR" -> "ok comedor";
    ...                "ocupado cocina" con fin \\n y con \\r\\n -> "ok cocina". Tras cada "ok" la
    ...                línea siguiente es "cuenta 1" (\\r\\n cuenta como un solo fin de línea: no
    ...                genera una línea vacía que se trate como comando).
    Respuesta    OCUPADO${SPACE*3}Sala${SPACE*2}    ok sala    REQ-001-02
    Solo Encendido    ${BLUE}    azul    REQ-001-03
    Esperar Listo
    # "Ocupado\tCOMEDOR\r"
    Enviar Bytes    4f 63 75 70 61 64 6f 09 43 4f 4d 45 44 4f 52 0d
    Siguiente Linea Debe Ser    ok comedor    REQ-001-02 ("Ocupado<TAB>COMEDOR")
    Solo Encendido    ${GREEN}    verde    REQ-001-03
    Esperar Listo
    Respuesta    ocupado cocina    ok cocina    REQ-001-02 (fin de línea \\n)    fin=0a
    Solo Encendido    ${RED}    rojo    REQ-001-03
    Esperar Listo
    Respuesta    ocupado cocina    ok cocina    REQ-001-02 (fin de línea \\r\\n)    fin=0d 0a
    Esperar Listo
    Silencio    0.3    REQ-001-02: tras "listo" no debe llegar ninguna línea extra

RN-22 Tildes UTF-8 Byte A Byte
    [Documentation]    REQ-001-10: "ocupado s<C3 A1>la" -> "ok sala"; "OCUPADO COC<C3 8D>NA" ->
    ...                "ok cocina"; "fr<C3 A9><C3 A9>" -> "Liberado" y LEDs apagados; "ocupado
    ...                sal<E1>" (Latin-1) -> "err habitacion desconocida: ..." sin cambio de LEDs.
    # ocupado s\xC3\xA1la
    Enviar Bytes    6f 63 75 70 61 64 6f 20 73 c3 a1 6c 61 0d
    Siguiente Linea Debe Ser    ok sala    REQ-001-10 ("ocupado sála" en UTF-8)
    Solo Encendido    ${BLUE}    azul    REQ-001-10
    Esperar Listo
    # OCUPADO COC\xC3\x8DNA
    Enviar Bytes    4f 43 55 50 41 44 4f 20 43 4f 43 c3 8d 4e 41 0d
    Siguiente Linea Debe Ser    ok cocina    REQ-001-10 ("OCUPADO COCÍNA" en UTF-8)
    Solo Encendido    ${RED}    rojo    REQ-001-10
    Esperar Listo
    # fr\xC3\xA9\xC3\xA9
    Enviar Bytes    66 72 c3 a9 c3 a9 0d
    Siguiente Linea Debe Ser    Liberado    REQ-001-10 ("fréé" en UTF-8)
    Execute Command    emulation RunFor "0.01"
    Todos Apagados    tras "fréé" -> Liberado    REQ-001-10
    # ocupado sal\xE1 (Latin-1: no se transforma)
    ${m}=    Marcar LEDs
    Enviar Bytes    6f 63 75 70 61 64 6f 20 73 61 6c e1 0d
    ${ok}    ${r}=    Run Keyword And Ignore Error    Wait For Next Line On Uart    timeout=1    pauseEmulation=true
    Should Be Equal    ${ok}    PASS    REQ-001-10: no hubo respuesta a "ocupado sal<E1>"
    Should Start With    ${r.Line}    err habitacion desconocida: sal
    ...    REQ-001-10: "ocupado sal<E1>" (Latin-1) debía dar "err habitacion desconocida: ..." y dio "${r.Line}"    values=False
    Execute Command    emulation RunFor "0.1"
    Sin Cambios De LEDs Desde    ${m}    REQ-001-10    tras "ocupado sal<E1>"
    Todos Apagados    tras "ocupado sal<E1>"    REQ-001-10

RN-23 Errores En Reposo Sin Ocupacion
    [Documentation]    REQ-001-02 criterios 4 y 5, REQ-001-07: errores de uso, habitación y
    ...                comando desconocido; líneas vacías sin respuesta; ningún LED cambia.
    ${m}=    Marcar LEDs
    Respuesta    ocupado    ${ERR_USO_OCUPADO}    REQ-001-02
    Respuesta    ocupado cocina sala    ${ERR_USO_OCUPADO}    REQ-001-02
    Respuesta    ocupado garaje    err habitacion desconocida: garaje    REQ-001-02
    Respuesta    led r 1    err comando desconocido: led    REQ-001-07
    Respuesta    PING    err comando desconocido: ping    REQ-001-07
    Enviar    ${EMPTY}
    Enviar    ${SPACE*3}
    Silencio    0.5    REQ-001-07: una línea vacía o solo con espacios no tiene respuesta
    Todos Apagados    tras los comandos con error    REQ-001-02
    Sin Cambios De LEDs Desde    ${m}    REQ-001-02    con comandos rechazados en reposo

RN-24 Cambio De Habitacion Sin Dos LEDs A La Vez Y Misma Habitacion
    [Documentation]    REQ-001-03 criterios 2 y 3: sala -> comedor apaga el azul y enciende el
    ...                verde sin que en ningún instante haya dos LEDs encendidos (registro de
    ...                eventos en orden exacto y muestreo cada 1 ms durante 50 ms, como RN-01c);
    ...                comedor -> comedor: el verde sigue encendido sin parpadear y empieza una
    ...                ventana nueva desde "cuenta 1".
    Ocupar Y Esperar Listo    sala
    Solo Encendido    ${BLUE}    azul    REQ-001-03
    ${m}=    Marcar LEDs
    Enviar    ocupado comedor
    @{estados}=    Create List
    FOR    ${i}    IN RANGE    50
        Execute Command    emulation RunFor "0.001"
        ${st}=    Estado De Los LEDs
        Append To List    ${estados}    ${st}
        ${n}=    Get Length    ${st}
        Should Be True    ${n} <= 1    REQ-001-03: a los ${i}+1 ms del cambio había dos LEDs encendidos ("${st}")
    END
    Solo Encendido    ${GREEN}    verde    REQ-001-03
    ${seq}=    Nunca Dos LEDs Desde    ${m}    REQ-001-03
    Log    sala -> comedor: ${seq}
    Siguiente Linea Debe Ser    ok comedor    REQ-001-03
    Cuentas Hasta Listo    1    ${TICK}
    ${m}=    Marcar LEDs
    Ocupar    comedor
    Mantener Encendido    ${GREEN}    verde    0.2    REQ-001-03 (comedor -> comedor)
    Sin Cambios De LEDs Desde    ${m}    REQ-001-03    al repetir "ocupado comedor"
    Siguiente Linea Debe Ser    cuenta 1    REQ-001-03: repetir la habitación inicia una ventana nueva
    Cuentas Hasta Listo    2    ${TICK}

RN-25 Cinco Comandos Rechazados En La Ventana
    [Documentation]    REQ-001-05 criterios 1, 2 y 3 y NFR-001-1: en la ventana de cocina, 5
    ...                comandos seguidos -> 5 "Error bloque inminente" exactos; una línea vacía
    ...                -> nada; la cuenta sigue sin saltos; tras "listo" solo el rojo, ninguna
    ...                línea extra y ningún comando ejecutado; luego "ocupado sala" -> "ok sala".
    Ocupar    cocina
    ${m}=    Marcar LEDs
    Siguiente Linea Debe Ser    cuenta 1    REQ-001-04    timeout=0.2
    # ocupado sala\r hola\r ocupado\r xyz\r ocupado comedor\r, de una vez
    ${hex}=    Evaluate    ' '.join('%02x' % b for b in b'ocupado sala\\rhola\\rocupado\\rxyz\\rocupado comedor\\r')
    Enviar Bytes    ${hex}
    FOR    ${i}    IN RANGE    1    6
        Siguiente Linea Debe Ser    ${ERR_BLOQUE}    REQ-001-05 (comando rechazado ${i} de 5)    timeout=0.05
    END
    Solo Encendido    ${RED}    rojo    REQ-001-05
    Enviar    ${EMPTY}
    Cuentas Hasta Listo    2    ${TICK}
    Solo Encendido    ${RED}    rojo    REQ-001-05
    Silencio    0.5    REQ-001-05: los comandos rechazados no quedan en cola tras "listo"
    Sin Cambios De LEDs Desde    ${m}    REQ-001-05    por comandos rechazados en la ventana
    Ocupar    sala
    Solo Encendido    ${BLUE}    azul    REQ-001-05

RN-26 Free En Reposo Con Comedor Ocupado
    [Documentation]    REQ-001-09 criterio 1: "free" -> "Liberado" en <= 50 ms y los tres LEDs
    ...                apagados en <= 50 ms.
    Ocupar Y Esperar Listo    comedor
    Solo Encendido    ${GREEN}    verde    REQ-001-09
    ${t0}=    Enviar    free
    Latencia De LED    ${GREEN}    false    verde    ${t0}    REQ-001-09
    Todos Apagados    tras "free"    REQ-001-09
    ${t1}=    Siguiente Linea Debe Ser    Liberado    REQ-001-09
    ${lat}=    Evaluate    ${t1} - ${t0}
    Should Be True    ${lat} <= ${LATENCIA_MAX}
    ...    NFR-001-3: "Liberado" llegó ${lat} s después de "free" (máximo ${LATENCIA_MAX} s)

RN-27 FREE En La Ventana Cancela La Cuenta
    [Documentation]    REQ-001-09 criterio 2 (escala x0,1): ventana de cocina, en "cuenta 12"
    ...                "FREE" -> "Liberado", rojo apagado; ninguna línea en 3,5 s (ni "cuenta" ni
    ...                "listo"); "ocupado sala" -> "ok sala" y la siguiente línea es "cuenta 1".
    Ocupar    cocina
    FOR    ${n}    IN RANGE    1    13
        Siguiente Linea Debe Ser    cuenta ${n}    REQ-001-04    timeout=0.2
    END
    Respuesta    FREE    Liberado    REQ-001-09
    Todos Apagados    tras "FREE" en la ventana    REQ-001-09
    Silencio    3.5    REQ-001-09: tras "Liberado" no debe llegar ninguna línea "cuenta" ni "listo"
    Ocupar    sala
    Solo Encendido    ${BLUE}    azul    REQ-001-09
    Siguiente Linea Debe Ser    cuenta 1    REQ-001-09: la ventana nueva empieza en "cuenta 1"    timeout=0.2

RN-28 Free Sin Ocupacion
    [Documentation]    REQ-001-09 criterios 3 y 4: tras el arranque "Free" -> "err sin ocupacion"
    ...                sin cambio de LEDs; "ocupado sala", "listo", "free" -> "Liberado" y otro
    ...                "free" -> "err sin ocupacion" sin cambio de LEDs.
    ${m}=    Marcar LEDs
    Respuesta    Free    err sin ocupacion    REQ-001-09
    Execute Command    emulation RunFor "0.1"
    Sin Cambios De LEDs Desde    ${m}    REQ-001-09    con "Free" sin ocupación
    Todos Apagados    tras "Free" sin ocupación    REQ-001-09
    Ocupar Y Esperar Listo    sala
    Respuesta    free    Liberado    REQ-001-09
    Execute Command    emulation RunFor "0.01"
    Todos Apagados    tras "free"    REQ-001-09
    ${m}=    Marcar LEDs
    Respuesta    free    err sin ocupacion    REQ-001-09 (segundo free)
    Execute Command    emulation RunFor "0.1"
    Sin Cambios De LEDs Desde    ${m}    REQ-001-09    con el segundo "free"

RN-29 Free Con Argumentos
    [Documentation]    REQ-001-09 criterios 5 y 6 (S-8): en reposo con cocina "free cocina" ->
    ...                "err uso: free" y el rojo sigue; en una ventana nueva de cocina
    ...                "free cocina" -> "Error bloque inminente", el rojo sigue y la cuenta continúa.
    Ocupar Y Esperar Listo    cocina
    ${m}=    Marcar LEDs
    Respuesta    free cocina    err uso: free    REQ-001-09
    Execute Command    emulation RunFor "0.05"
    Solo Encendido    ${RED}    rojo    REQ-001-09
    Ocupar    cocina
    Siguiente Linea Debe Ser    cuenta 1    REQ-001-04    timeout=0.2
    Respuesta    free cocina    ${ERR_BLOQUE}    REQ-001-09
    Cuentas Hasta Listo    2    ${TICK}
    Solo Encendido    ${RED}    rojo    REQ-001-09
    Sin Cambios De LEDs Desde    ${m}    REQ-001-09    con "free cocina"

RN-30 Tocar El Pad Con Cocina Ocupada No Tiene Efecto
    [Documentation]    REQ-001-08 criterio 2: en reposo con cocina ocupada, "tsi0 Touch 3 true"
    ...                -> ninguna línea en 1 s (con guarda de duración) y el rojo se mantiene
    ...                1 s; repetido durante una ventana, la cadencia de "cuenta" no cambia
    ...                (cada "cuenta N" a N x 100 ms +- 5 ms de "ok", escala x0,1 de +- 50 ms).
    ...                El TSI no hace ningún escaneo.
    Ocupar Y Esperar Listo    cocina
    ${m}=    Marcar LEDs
    Execute Command    tsi0 Touch ${TOUCH_CHANNEL} true
    Silencio    1    REQ-001-08: tocar el pad con cocina ocupada no debe imprimir nada
    Mantener Encendido    ${RED}    rojo    1    REQ-001-08 (tocar el pad)
    Solo Encendido    ${RED}    rojo
    Execute Command    tsi0 Touch ${TOUCH_CHANNEL} false
    Sin Cambios De LEDs Desde    ${m}    REQ-001-08    al tocar el pad en reposo
    ${t_ok}=    Ocupar    cocina
    ${t1}=    Siguiente Linea Debe Ser    cuenta 1    REQ-001-04    timeout=0.2
    Execute Command    tsi0 Touch ${TOUCH_CHANNEL} true
    ${ts}=    Instantes De Las Cuentas    2
    Execute Command    tsi0 Touch ${TOUCH_CHANNEL} false
    Insert Into List    ${ts}    0    ${t1}
    FOR    ${i}    ${t}    IN ENUMERATE    @{ts}
        ${n}=    Evaluate    ${i} + 1
        ${err}=    Evaluate    abs(${t} - ${t_ok} - ${n} * ${TICK})
        Should Be True    ${err} <= 0.005
        ...    REQ-001-08: con el pad tocado, "cuenta ${n}" llegó a ${t} - ${t_ok} s de "ok" (esperado ${n} x ${TICK} +- 0,005 s)
    END
    Solo Encendido    ${RED}    rojo
    ${out}=    Execute Command    tsi0 ScanCount
    Should Be Equal As Integers    ${out.strip()}    0    REQ-001-08: el TSI hizo escaneos

RN-31 Cien Caracteres En La Ventana Y Linea Larga En Reposo
    [Documentation]    NFR-001-4 (S-5): en la ventana, 100 "a" + \\r de una vez -> exactamente un
    ...                "Error bloque inminente" y la cuenta sigue; tras "listo", "ocupado sala" ->
    ...                "ok sala". En reposo, línea de 70 B ("abcdefghij" x 7) -> "err comando
    ...                desconocido: " + los primeros 32 caracteres de la primera palabra.
    Ocupar    cocina
    Siguiente Linea Debe Ser    cuenta 1    REQ-001-04    timeout=0.2
    ${hex}=    Evaluate    ' '.join(['61'] * 100 + ['0d'])
    Enviar Bytes    ${hex}
    Siguiente Linea Debe Ser    ${ERR_BLOQUE}    NFR-001-4 (100 caracteres en la ventana)    timeout=0.05
    Cuentas Hasta Listo    2    ${TICK}
    Ocupar    sala
    Esperar Listo
    ${larga}=    Evaluate    'abcdefghij' * 7
    ${pref}=     Evaluate    $larga[:32]
    Respuesta    ${larga}    err comando desconocido: ${pref}    NFR-001-4 (línea de 70 B en reposo)
    Solo Encendido    ${BLUE}    azul    NFR-001-4

RN-32 Latencias De Las Respuestas
    [Documentation]    NFR-001-3: (instante de la respuesta - instante del envío) <= 50 ms para
    ...                "err sin ocupacion", "ok", "Error bloque inminente", "Liberado" y
    ...                "err uso: free"; cambio de LED en <= 50 ms.
    ${l1}=    Respuesta    free    err sin ocupacion    REQ-001-09
    ${t0}=    Enviar    ocupado cocina
    ${l_led_on}=    Latencia De LED    ${RED}    true    rojo    ${t0}    REQ-001-03
    ${t1}=    Siguiente Linea Debe Ser    ok cocina    REQ-001-02
    ${l2}=    Evaluate    ${t1} - ${t0}
    Should Be True    ${l2} <= ${LATENCIA_MAX}    NFR-001-3: "ok cocina" a ${l2} s del envío
    Siguiente Linea Debe Ser    cuenta 1    REQ-001-04    timeout=0.2
    ${l3}=    Respuesta    ocupado sala    ${ERR_BLOQUE}    REQ-001-05
    ${t0}=    Enviar    FREE
    ${l_led_off}=    Latencia De LED    ${RED}    false    rojo    ${t0}    REQ-001-09
    ${t1}=    Siguiente Linea Debe Ser    Liberado    REQ-001-09
    ${l4}=    Evaluate    ${t1} - ${t0}
    Should Be True    ${l4} <= ${LATENCIA_MAX}    NFR-001-3: "Liberado" a ${l4} s del envío
    ${l5}=    Respuesta    free cocina    err uso: free    REQ-001-09
    Log To Console    \nRN-32 latencias (s): err sin ocupacion=${l1} ok=${l2} rojo on=${l_led_on} Error bloque=${l3} Liberado=${l4} rojo off=${l_led_off} err uso: free=${l5}

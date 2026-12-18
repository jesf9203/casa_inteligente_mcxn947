*** Settings ***
Documentation       Palabras clave comunes de las suites de este firmware (boot, commands,
...                 window_30s). Cada suite define ${ELF} (casa_inteligente.elf o
...                 casa_inteligente_fast.elf) antes de usar "Preparar Placa".
...                 Todos los tiempos son virtuales: las esperas pausan la emulación justo en
...                 el evento (pauseEmulation=true) y "Tiempo Virtual" lee el reloj de la máquina.
Library             Collections
Resource            %{SIM_DIR}/renode/robot/frdm_mcxn947.resource

*** Variables ***
${BOOT_BUDGET}          3.0
${BANNER_REGEX}         ^casa_inteligente v\\d+\\.\\d+\\.\\d+(-[0-9A-Za-z.-]+)?$
${LATENCIA_MAX}         0.050
${TOUCH_CHANNEL}        3

*** Keywords ***
Preparar Placa
    Crear Placa    ${ELF}
    ${red}=      Create LED Tester    sysbus.gpio0.led_red      defaultTimeout=1
    ${green}=    Create LED Tester    sysbus.gpio0.led_green    defaultTimeout=1
    ${blue}=     Create LED Tester    sysbus.gpio1.led_blue     defaultTimeout=1
    Set Test Variable    ${RED}      ${red}
    Set Test Variable    ${GREEN}    ${green}
    Set Test Variable    ${BLUE}     ${blue}
    Conectar Consola

Tiempo Virtual
    [Documentation]    Segundos virtuales desde el reset (la emulación debe estar en pausa).
    ${info}=    Execute Command    machine GetTimeSourceInfo
    ${t}=       Evaluate
    ...    (lambda m: int(m.group(1))*3600 + int(m.group(2))*60 + float(m.group(3)))(re.search(r'Elapsed Virtual Time: (\\d+):(\\d+):(\\d+(?:\\.\\d+)?)', '''${info}'''))
    ...    modules=re
    RETURN    ${t}

LED En Instante
    [Documentation]    Espera (en tiempo virtual) a que el LED tome el estado y pausa justo ahí.
    [Arguments]    ${tester}    ${state}    ${msg}    ${timeout}=1
    ${ok}=    Run Keyword And Return Status
    ...    Assert LED State    ${state}    timeout=${timeout}    testerId=${tester}    pauseEmulation=true
    Should Be True    ${ok}    ${msg} (no ocurrió en ${timeout} s virtuales)
    ${t}=    Tiempo Virtual
    RETURN    ${t}

Solo Encendido
    [Documentation]    En el instante actual (emulación en pausa) solo ${on} está encendido.
    ...                ${req} es el requisito que se cita en el mensaje de fallo.
    [Arguments]    ${on}    ${color}    ${req}=REQ-001-08
    FOR    ${tester}    ${name}    IN    ${RED}    rojo    ${GREEN}    verde    ${BLUE}    azul
        ${expected}=    Evaluate    ${tester} == ${on}
        ${ok}=    Run Keyword And Return Status
        ...    Assert LED State    ${expected}    timeout=0    testerId=${tester}
        Run Keyword And Continue On Failure    Should Be True    ${ok}
        ...    ${req}: con ${color} encendido, el LED ${name} debía estar ${expected} (un color cada vez)
    END

Todos Apagados
    [Arguments]    ${cuando}    ${req}=REQ-001-08
    FOR    ${tester}    ${name}    IN    ${RED}    rojo    ${GREEN}    verde    ${BLUE}    azul
        ${ok}=    Run Keyword And Return Status
        ...    Assert LED State    false    timeout=0    testerId=${tester}
        Run Keyword And Continue On Failure    Should Be True    ${ok}
        ...    ${req}: el LED ${name} está encendido ${cuando}; deben estar los tres apagados
    END

Leer Registro
    [Documentation]    Lee un registro de 32 bits desde el monitor (no cuenta como acceso de la CPU).
    [Arguments]    ${periph}    ${offset}
    ${out}=    Execute Command    ${periph} ReadDoubleWord ${offset}
    ${v}=      Evaluate    int('''${out}'''.strip(), 0)
    RETURN    ${v}

Pasar El Arranque
    [Documentation]    Hasta "ready" (emulación en pausa en ese instante).
    Wait For Line On Uart    ${BANNER_REGEX}    treatAsRegex=true    timeout=${BOOT_BUDGET}    pauseEmulation=true
    Wait For Next Line On Uart    timeout=1    pauseEmulation=true

Estado De Los LEDs
    [Documentation]    "R", "G", "B" o su combinación (p. ej. "RG"); "" si están todos apagados.
    ${r}=    Execute Command    sysbus.gpio0.led_red State
    ${g}=    Execute Command    sysbus.gpio0.led_green State
    ${b}=    Execute Command    sysbus.gpio1.led_blue State
    ${s}=    Evaluate    ('R' if 'True' in $r else '') + ('G' if 'True' in $g else '') + ('B' if 'True' in $b else '')
    RETURN    ${s}

Mantener Apagado
    [Documentation]    El LED está apagado ya y sigue apagado durante ${hold} s virtuales.
    [Arguments]    ${tester}    ${name}    ${hold}    ${cuando}
    ${ok}=    Run Keyword And Return Status
    ...    Assert And Hold LED State    false    timeoutAssert=0    timeoutHold=${hold}    testerId=${tester}    pauseEmulation=true
    Should Be True    ${ok}    REQ-001-08: el LED ${name} se encendió ${cuando} (debía seguir apagado ${hold} s)

# --- Consola y LEDs con ocupación (commands.robot, window_30s.robot) -------------

Cargar Ayudas
    [Documentation]    Carga sim_helpers.py (registro de eventos de LEDs y envío de bytes).
    ...                Va justo después de "Preparar Placa", antes de arrancar.
    Execute Command    include @${CURDIR}${/}sim_helpers.py

Enviar Bytes
    [Documentation]    Escribe bytes exactos (hexadecimal, p. ej. "6f 63 0d") en la RX de la consola.
    [Arguments]    ${hex}
    Execute Command    python "send_hex('${hex}')"

Enviar
    [Documentation]    Envía ${texto} (ASCII) terminado en ${fin} ("0d" = \\r por defecto).
    ...                Devuelve el instante virtual del envío (la emulación debe estar en pausa).
    [Arguments]    ${texto}    ${fin}=0d
    ${hex}=    Evaluate    ' '.join(['%02x' % b for b in $texto.encode('ascii')] + [$fin])
    ${t}=    Tiempo Virtual
    Enviar Bytes    ${hex}
    RETURN    ${t}

Siguiente Linea Debe Ser
    [Documentation]    La siguiente línea de la consola (sin saltarse ninguna) es exactamente
    ...                ${esperada}. Pausa en ese instante y lo devuelve.
    [Arguments]    ${esperada}    ${req}    ${timeout}=1
    ${ok}    ${r}=    Run Keyword And Ignore Error
    ...    Wait For Next Line On Uart    timeout=${timeout}    pauseEmulation=true
    IF    $ok != 'PASS'
        Fail    ${req}: se esperaba la línea "${esperada}" y no llegó ninguna en ${timeout} s virtuales
    END
    Should Be Equal    ${r.Line}    ${esperada}
    ...    ${req}: se esperaba la línea "${esperada}" y llegó "${r.Line}"    values=False
    ${t}=    Tiempo Virtual
    RETURN    ${t}

Respuesta
    [Documentation]    Envía ${comando} con la emulación en pausa y comprueba que la siguiente
    ...                línea es exactamente ${esperada} y que llega en <= ${LATENCIA_MAX} s
    ...                virtuales (NFR-001-3). Devuelve la latencia en segundos.
    [Arguments]    ${comando}    ${esperada}    ${req}    ${fin}=0d
    ${t0}=    Enviar    ${comando}    ${fin}
    ${t1}=    Siguiente Linea Debe Ser    ${esperada}    ${req} ("${comando}")
    ${lat}=    Evaluate    ${t1} - ${t0}
    Should Be True    ${lat} <= ${LATENCIA_MAX}
    ...    NFR-001-3: "${esperada}" llegó ${lat} s después de enviar "${comando}" (máximo ${LATENCIA_MAX} s)
    RETURN    ${lat}

Ocupar
    [Documentation]    En reposo: "ocupado ${hab}" -> "ok ${hab}" (en pausa en ese instante).
    [Arguments]    ${hab}
    Respuesta    ocupado ${hab}    ok ${hab}    REQ-001-02
    ${t}=    Tiempo Virtual
    RETURN    ${t}

Cuentas Hasta Listo
    [Documentation]    Consume, sin saltarse ninguna línea, "cuenta ${desde}" ... "cuenta 30" y
    ...                "listo" (REQ-001-04, REQ-001-05: sin saltos ni líneas en medio).
    ...                ${tick} es el periodo de la cuenta del .elf en segundos.
    [Arguments]    ${desde}=1    ${tick}=0.1
    ${to}=    Evaluate    ${tick} * 2
    FOR    ${n}    IN RANGE    ${desde}    31
        Siguiente Linea Debe Ser    cuenta ${n}    REQ-001-04    timeout=${to}
    END
    Siguiente Linea Debe Ser    listo    REQ-001-04: tras "cuenta 30" debe llegar "listo"    timeout=${to}

Silencio
    [Documentation]    Ninguna línea que case con ${patron} durante ${segundos} s virtuales.
    ...                Guarda: comprueba con el reloj virtual que el silencio duró lo pedido.
    [Arguments]    ${segundos}    ${req}    ${patron}=.+
    ${t0}=    Tiempo Virtual
    ${ok}=    Run Keyword And Return Status
    ...    Should Not Be On Uart    ${patron}    treatAsRegex=true    timeout=${segundos}
    Execute Command    pause
    Should Be True    ${ok}    ${req}: llegó una línea "${patron}" en los ${segundos} s de silencio esperados
    ${t1}=    Tiempo Virtual
    ${d}=    Evaluate    ${t1} - ${t0}
    Should Be True    ${d} >= ${segundos} - 0.01
    ...    Guarda del test: el silencio se comprobó solo ${d} s virtuales de ${segundos}

Mantener Encendido
    [Documentation]    El LED está encendido ya y sigue encendido ${hold} s virtuales.
    [Arguments]    ${tester}    ${name}    ${hold}    ${req}
    ${ok}=    Run Keyword And Return Status
    ...    Assert And Hold LED State    true    timeoutAssert=0    timeoutHold=${hold}    testerId=${tester}    pauseEmulation=true
    Should Be True    ${ok}    ${req}: el LED ${name} no siguió encendido ${hold} s virtuales

Marcar LEDs
    [Documentation]    Marca el registro de eventos de LEDs; devuelve el índice de la marca.
    ${out}=    Execute Command    python "led_mark()"
    ${idx}=    Evaluate    int('''${out}'''.strip())
    RETURN    ${idx}

Cambios De LEDs Desde
    [Documentation]    Devuelve (cambios, máximo de LEDs encendidos a la vez, secuencia) desde la marca.
    [Arguments]    ${marca}
    ${out}=    Execute Command    python "led_changes(${marca})"
    ${chg}    ${mx}    ${seq}=    Evaluate    (lambda p: (int(p[0]), int(p[1]), p[2]))('''${out}'''.strip().split('|', 2))
    RETURN    ${chg}    ${mx}    ${seq}

Sin Cambios De LEDs Desde
    [Arguments]    ${marca}    ${req}    ${cuando}
    ${chg}    ${mx}    ${seq}=    Cambios De LEDs Desde    ${marca}
    Should Be Equal As Integers    ${chg}    0
    ...    ${req}: los LEDs cambiaron ${cuando} (${seq}); no debía cambiar ninguno    values=False

Nunca Dos LEDs Desde
    [Arguments]    ${marca}    ${req}
    ${chg}    ${mx}    ${seq}=    Cambios De LEDs Desde    ${marca}
    Should Be True    ${mx} <= 1
    ...    ${req}: hubo ${mx} LEDs encendidos a la vez (${seq})
    RETURN    ${seq}

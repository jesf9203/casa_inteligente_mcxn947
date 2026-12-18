*** Settings ***
Documentation       Arranque del firmware real (casa_inteligente.elf, HOUSE_TICK_MS=1000) en la
...                 FRDM-MCXN947 simulada.
...                 RN-01 (REQ-001-01, REQ-001-08): rojo -> verde -> azul, cada color en solitario
...                 150..500 ms, luego todo apagado, luego el banner "casa_inteligente v..." y a
...                 continuación "ready", todo en <= 3 s virtuales desde el reset.
...                 RN-02 (REQ-001-08): los LEDs siguen apagados tras "ready" (no hay reporte) y el
...                 TSI no se inicializa (reloj apagado, registros y P1_3 en reset) y tocar el pad no
...                 hace nada.
...                 Todos los tiempos son virtuales: los testers pausan la emulación justo en el
...                 evento (pauseEmulation=true) y se lee el reloj virtual de la máquina.
Library             Collections
Resource            %{SIM_DIR}/renode/robot/frdm_mcxn947.resource
Test Setup          Preparar Placa
Test Teardown       Terminar Prueba
Suite Teardown      Reset Emulation

*** Variables ***
${ELF}                  ${BUILD_DIR}${/}casa_inteligente.elf
${S4_MIN_ON}            0.150
${S4_MAX_ON}            0.500
${BOOT_BUDGET}          3.0
${BANNER_REGEX}         ^casa_inteligente v\\d+\\.\\d+\\.\\d+(-[0-9A-Za-z.-]+)?$
${TOUCH_CHANNEL}        3
${SYSCON_AHBCLKCTRL3}   0x20C
${PORT1_PCR3}           0x8C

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
    [Arguments]    ${on}    ${color}
    FOR    ${tester}    ${name}    IN    ${RED}    rojo    ${GREEN}    verde    ${BLUE}    azul
        ${expected}=    Evaluate    ${tester} == ${on}
        ${ok}=    Run Keyword And Return Status
        ...    Assert LED State    ${expected}    timeout=0    testerId=${tester}
        Run Keyword And Continue On Failure    Should Be True    ${ok}
        ...    REQ-001-08: con ${color} encendido, el LED ${name} debía estar ${expected} (un color cada vez)
    END

Todos Apagados
    [Arguments]    ${cuando}
    FOR    ${tester}    ${name}    IN    ${RED}    rojo    ${GREEN}    verde    ${BLUE}    azul
        ${ok}=    Run Keyword And Return Status
        ...    Assert LED State    false    timeout=0    testerId=${tester}
        Run Keyword And Continue On Failure    Should Be True    ${ok}
        ...    REQ-001-08: el LED ${name} está encendido ${cuando}; deben estar los tres apagados
    END

Duracion En S4
    [Arguments]    ${color}    ${t_on}    ${t_off}
    ${d}=    Evaluate    ${t_off} - ${t_on}
    Should Be True    ${S4_MIN_ON} <= ${d} <= ${S4_MAX_ON}
    ...    REQ-001-08 (S-4): ${color} encendido ${d} s, debe estar entre ${S4_MIN_ON} y ${S4_MAX_ON} s
    Log    ${color}: encendido de ${t_on} s a ${t_off} s (${d} s)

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

Esperar LEDs Inicializados
    [Documentation]    El modelo de LED del simulador arranca encendido (pin a 0 en reset, LED
    ...                activo en bajo) hasta que leds_init() configura los pines. La secuencia
    ...                se mide desde que los tres están apagados por primera vez.
    FOR    ${tester}    IN    ${RED}    ${GREEN}    ${BLUE}
        Assert LED State    false    timeout=0.1    testerId=${tester}    pauseEmulation=true
    END
    Todos Apagados    tras leds_init()

*** Test Cases ***
RN-01 Secuencia Rojo Verde Azul Y Luego Banner Y Ready En Menos De 3 s
    [Documentation]    REQ-001-08 criterio 1 y REQ-001-01 criterio 1.
    Esperar LEDs Inicializados
    ${r_on}=     LED En Instante    ${RED}      true     REQ-001-08: el rojo no se encendió (primer paso)
    Solo Encendido    ${RED}    rojo
    ${r_off}=    LED En Instante    ${RED}      false    REQ-001-08: el rojo no se apagó
    Todos Apagados    entre rojo y verde
    ${g_on}=     LED En Instante    ${GREEN}    true     REQ-001-08: el verde no se encendió tras el rojo
    Solo Encendido    ${GREEN}    verde
    ${g_off}=    LED En Instante    ${GREEN}    false    REQ-001-08: el verde no se apagó
    Todos Apagados    entre verde y azul
    ${b_on}=     LED En Instante    ${BLUE}     true     REQ-001-08: el azul no se encendió tras el verde
    Solo Encendido    ${BLUE}    azul
    ${b_off}=    LED En Instante    ${BLUE}     false    REQ-001-08: el azul no se apagó
    Todos Apagados    al terminar la secuencia

    Duracion En S4    rojo     ${r_on}    ${r_off}
    Duracion En S4    verde    ${g_on}    ${g_off}
    Duracion En S4    azul     ${b_on}    ${b_off}
    # Cada color empieza cuando el anterior ya se apagó (en solitario y en orden).
    Should Be True    ${r_off} <= ${g_on} and ${g_off} <= ${b_on}
    ...    REQ-001-08: los colores se solapan o no van en orden R -> G -> B

    # El banner llega después de apagar el azul, no antes.
    ${banner}=    Wait For Line On Uart    ${BANNER_REGEX}    treatAsRegex=true
    ...    timeout=${BOOT_BUDGET}    pauseEmulation=true
    ${t_banner}=    Tiempo Virtual
    Should Be True    ${t_banner} >= ${b_off}
    ...    REQ-001-08: el banner llegó (${t_banner} s) antes de apagar el azul (${b_off} s)
    Todos Apagados    al llegar el banner

    # "ready" es la línea siguiente al banner, y llega en <= 3 s desde el reset.
    ${ready}=    Wait For Next Line On Uart    timeout=1    pauseEmulation=true
    Should Be Equal    ${ready.Line}    ready
    ...    REQ-001-01: tras el banner la siguiente línea debe ser exactamente "ready" y fue "${ready.Line}"
    ${t_ready}=    Tiempo Virtual
    Should Be True    ${t_ready} <= ${BOOT_BUDGET}
    ...    REQ-001-01: "ready" llegó a los ${t_ready} s virtuales (máximo ${BOOT_BUDGET} s)
    Log    banner "${banner.Line}" a ${t_banner} s, ready a ${t_ready} s
    Todos Apagados    al llegar ready

RN-01c Ningun Otro Color Se Enciende Durante La Secuencia
    [Documentation]    REQ-001-08 criterio 1: muestrea los tres LEDs cada 5 ms virtuales durante
    ...                el primer segundo (desde 5 ms, tras leds_init()) y comprueba que los
    ...                estados distintos, en orden, son exactamente: R, G, B, apagado. Detecta
    ...                colores extra, solapes o destellos de 5 ms o más que RN-01 (que mide
    ...                flancos) no ve.
    @{seq}=    Create List
    ${prev}=    Set Variable    -
    FOR    ${i}    IN RANGE    200
        Execute Command    emulation RunFor "0.005"
        ${st}=    Estado De Los LEDs
        IF    $st != $prev
            Append To List    ${seq}    ${st}
            ${prev}=    Set Variable    ${st}
        END
    END
    ${seen}=    Evaluate    ' -> '.join(x or 'apagado' for x in $seq)
    Should Be Equal    ${seen}    R -> G -> B -> apagado
    ...    REQ-001-08: la secuencia observada fue "${seen}" y debe ser R -> G -> B -> apagado    values=False

RN-01b El Banner Es La Primera Linea De La Consola
    [Documentation]    REQ-001-01: nada se imprime antes del banner (ni basura de la secuencia).
    ${first}=    Wait For Next Line On Uart    timeout=${BOOT_BUDGET}    pauseEmulation=true
    Should Match Regexp    ${first.Line}    ${BANNER_REGEX}
    ...    REQ-001-01: la primera línea debe ser el banner y fue "${first.Line}"

RN-02 LEDs Apagados Tras Ready Sin Reporte
    [Documentation]    REQ-001-08 criterio 1: los LEDs siguen apagados hasta el primer reporte
    ...                aceptado (en este escenario no se envía ninguno).
    Pasar El Arranque
    Mantener Apagado    ${RED}    rojo    1    tras ready sin ningún reporte
    Mantener Apagado    ${GREEN}    verde    1    tras ready sin ningún reporte
    Mantener Apagado    ${BLUE}    azul    1    tras ready sin ningún reporte

RN-02 El TSI No Se Inicializa Ni Se Escanea
    [Documentation]    REQ-001-08 criterio 3 (parte SIL; la ausencia de fsl_tsi y de símbolos
    ...                *tsi* la verifica el CI): no se inicializa TSI0 ni se configura P1_3.
    ...                - el reloj del TSI (AHBCLKCTRL3[22]) sigue apagado: cualquier acceso
    ...                de la CPU a tsi0 sería un acceso sin reloj y "Terminar Prueba"
    ...                (Comprobar Relojes) hace fallar el test si lo hubo;
    ...                - los registros de tsi0 siguen en su valor de reset y no hubo escaneos;
    ...                - el PCR de P1_3 (PORT1 + 0x8C) no cambia respecto al reset.
    ...                Que el arranque llegue a "ready" muestra que el TSI no lo bloquea.
    ${pcr_reset}=    Leer Registro    port1    ${PORT1_PCR3}
    Pasar El Arranque
    Execute Command    emulation RunFor "1"

    ${ahb3}=       Leer Registro    syscon    ${SYSCON_AHBCLKCTRL3}
    ${tsi_clk}=    Evaluate    (${ahb3} >> 22) & 1
    Should Be Equal As Integers    ${tsi_clk}    0
    ...    REQ-001-08: el firmware habilitó el reloj del TSI (AHBCLKCTRL3=${ahb3})

    ${out}=      Execute Command    tsi0 ScanCount
    ${scans}=    Evaluate    int('''${out}'''.strip(), 0)
    Should Be Equal As Integers    ${scans}    0
    ...    REQ-001-08: el TSI hizo ${scans} escaneos; no debe inicializarse
    FOR    ${off}    IN    0x00    0x04    0x08    0x108    0x10C
        ${v}=    Leer Registro    tsi0    ${off}
        Should Be Equal As Integers    ${v}    0
        ...    REQ-001-08: el registro tsi0+${off} vale ${v}; el firmware configuró el TSI
    END

    ${pcr}=    Leer Registro    port1    ${PORT1_PCR3}
    Should Be Equal As Integers    ${pcr}    ${pcr_reset}
    ...    REQ-001-08: el firmware configuró P1_3 (PCR ${pcr_reset} -> ${pcr})

RN-02 Tocar El Pad No Tiene Efecto
    [Documentation]    REQ-001-08 criterio 2 (en H1, sin ocupación: con cocina ocupada es RN-30
    ...                en commands.robot): tras tocar el pad no aparece ninguna línea en 1 s y
    ...                los LEDs no cambian.
    Pasar El Arranque
    ${t0}=    Tiempo Virtual
    Execute Command    tsi0 Touch ${TOUCH_CHANNEL} true
    Run Keyword And Continue On Failure    Should Not Be On Uart    .+    treatAsRegex=true    timeout=1
    Execute Command    pause
    ${t1}=    Tiempo Virtual
    # Guarda del propio test: la comprobación de silencio tiene que haber corrido 1 s virtual.
    Should Be True    ${t1} - ${t0} >= 0.99    El silencio se comprobó solo ${t1} - ${t0} s virtuales
    Todos Apagados    1 s después de tocar el pad
    Mantener Apagado    ${RED}    rojo    0.3    tras tocar el pad
    Mantener Apagado    ${GREEN}    verde    0.3    tras tocar el pad
    Mantener Apagado    ${BLUE}    azul    0.3    tras tocar el pad
    Execute Command    tsi0 Touch ${TOUCH_CHANNEL} false
    Run Keyword And Continue On Failure    Should Not Be On Uart    .+    treatAsRegex=true    timeout=0.5
    Todos Apagados    tras soltar el pad

<#
.SYNOPSIS
  Corre los tests SIL de Renode (Robot Framework) contra el firmware de build/debug.

.EXAMPLE
  .\renode\run_tests.ps1               # todas las suites de renode/tests
  .\renode\run_tests.ps1 boot          # solo renode/tests/boot.robot
  .\renode\run_tests.ps1 boot commands

.NOTES
  Requiere haber compilado antes:  cmake --build --preset debug
  (genera build\debug\casa_inteligente.elf y build\debug\casa_inteligente_fast.elf).
  Rutas (se pueden cambiar con variables de entorno):
    RENODE_DIR   Renode portable      (por defecto ..\tools\renode junto al repo)
    RENODE_VENV  venv con robot etc.  (por defecto ..\tools\renode-venv)
    SIM_DIR      simulador            (por defecto build\sim: la versión de sim.json,
                 que se descarga sola). Para probar cambios del simulador sin
                 publicarlos: $env:SIM_DIR = '<ruta a tu clon de MCXN947_Visual_SIM>'
  Resultados: build\renode-results\report.html y log.html
#>
param([string[]]$Suites)

$ErrorActionPreference = 'Stop'
$repo = Resolve-Path (Join-Path $PSScriptRoot '..')

$renodeDir = $env:RENODE_DIR
if (-not $renodeDir) { $renodeDir = Join-Path $repo '..\tools\renode' }
$venv = $env:RENODE_VENV
if (-not $venv) { $venv = Join-Path $repo '..\tools\renode-venv' }

$runner = Join-Path $renodeDir 'renode-test.bat'
if (-not (Test-Path $runner)) {
    throw "No encuentro Renode en '$renodeDir'. Instala el portable (ver renode\README.md) o define RENODE_DIR."
}
if (-not (Test-Path (Join-Path $venv 'Scripts\python.exe'))) {
    throw "No encuentro el venv de Python en '$venv'. Crealo (ver renode\README.md) o define RENODE_VENV."
}

foreach ($elf in 'casa_inteligente.elf', 'casa_inteligente_fast.elf') {
    if (-not (Test-Path (Join-Path $repo "build\debug\$elf"))) {
        throw "Falta build\debug\$elf. Compila primero: cmake --build --preset debug"
    }
}

if ($env:SIM_DIR) {
    $simDir = (Resolve-Path $env:SIM_DIR).Path
    Write-Host "Simulador: $simDir (SIM_DIR)"
} else {
    cmake -P (Join-Path $repo 'cmake\get_sim.cmake')
    if ($LASTEXITCODE -ne 0) { throw 'No se pudo obtener el simulador (ver sim.json).' }
    $simDir = Join-Path $repo 'build\sim'
}

# Rutas relativas al repo: run_tests.py de Renode corta las rutas en ':' (D:\...).
if ($Suites) {
    $files = @($Suites | ForEach-Object { "renode\tests\$_.robot" })
    foreach ($f in $files) {
        if (-not (Test-Path (Join-Path $repo $f))) { throw "No existe la suite $f" }
    }
} else {
    $files = @(Get-ChildItem (Join-Path $repo 'renode\tests\*.robot') | ForEach-Object { "renode\tests\$($_.Name)" })
}

$results = 'build\renode-results'
New-Item -ItemType Directory -Force (Join-Path $repo $results) | Out-Null

# renode-test.bat usa el "python" del PATH; Robot falla con PYTHONIOENCODING raros.
$oldPath = $env:PATH
$env:PATH = "$(Join-Path $venv 'Scripts');$env:PATH"
$env:PYTHONIOENCODING = 'utf-8'

$oldSim, $oldElf = $env:SIM_DIR, $env:SIM_ELF_DIR
$env:SIM_DIR = $simDir
$env:SIM_ELF_DIR = Join-Path $repo 'build\debug'

Push-Location $repo
try {
    & $runner @files -r $results
    $code = $LASTEXITCODE
} finally {
    Pop-Location
    $env:SIM_DIR, $env:SIM_ELF_DIR = $oldSim, $oldElf
    $env:PATH = $oldPath
}
Write-Host "Reporte: $(Join-Path $repo "$results\report.html")"
exit $code

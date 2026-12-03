param([ValidateSet('app', 'test')] [string]$Alvo = 'app')
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot

$zig = (Get-Command zig -ErrorAction SilentlyContinue).Source
if (-not $zig) {
    # winget instala fora do PATH até abrir um terminal novo.
    $zig = Get-ChildItem "$env:LOCALAPPDATA\Microsoft\WinGet\Packages\zig.zig_*\*\zig.exe" -ErrorAction SilentlyContinue |
        Select-Object -First 1 -ExpandProperty FullName
}
if (-not $zig) { throw 'zig não encontrado: winget install -e --id zig.zig' }

$comum = @('-O2', '-std=c11', '-Wall', '-Wextra', '-target', 'x86_64-windows-gnu')

if ($Alvo -eq 'test') {
    & $zig cc @comum tests/test_pet.c src/pet.c -o test_pet.exe
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
    & .\test_pet.exe
    exit $LASTEXITCODE
}

# Ícone do exe sai do próprio sprite, então nunca fica desatualizado.
& $zig cc @comum tools/gerar_icone.c -o gerar_icone.exe
if ($LASTEXITCODE) { exit $LASTEXITCODE }
& .\gerar_icone.exe src/pet.ico
if ($LASTEXITCODE) { exit $LASTEXITCODE }

& $zig cc @comum -s src/main.c src/pet.c src/pet.rc -o claude-pet.exe -luser32 -lgdi32 -ldwmapi -lshell32 -lole32 '-Wl,--subsystem,windows'
if ($LASTEXITCODE) { exit $LASTEXITCODE }
$kb = [math]::Round((Get-Item claude-pet.exe).Length / 1KB, 1)
"claude-pet.exe: $kb KB"

param(
    [ValidateSet('app', 'test', 'install')] [string]$Alvo = 'app',
    # tag da release (o workflow passa); 'dev' nunca se atualiza sozinho
    [ValidatePattern('^(dev|v\d+\.\d+\.\d+)$')] [string]$Versao = 'dev'
)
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
    # sim_main.c inclui o main.c de verdade sobre um Windows falso (testes da luta): precisa das libs do app
    & $zig cc @comum tests/test_pet.c tests/sim_main.c tests/outlook_falso.c tests/cli_teste.c src/pet.c src/cenas.c src/rede.c src/rede_cli.c src/rede_srv.c src/bomba.c src/versao.c src/atualizar.c src/hd.c src/skin.c src/balao.c src/camera.c src/camera_net.c src/ponte.c src/ponte_net.c src/avisos.c src/lembretes_md.c src/versiculos.c src/biblia.c src/outlook.c src/outlook_net.c src/clima.c src/clima_net.c src/agente.c src/cli_proc.c -o test_pet.exe -luser32 -lgdi32 -ldwmapi -lshell32 -lole32 -lwinhttp -lws2_32 -lbcrypt -ladvapi32 -loleaut32
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
    & .\test_pet.exe
    exit $LASTEXITCODE
}

# Bloco de versão do exe (nome e versão nas propriedades e no Gerenciador de Tarefas); sai da tag, 'dev' vira 0.0.0.
if ($Versao -match '^v(\d+)\.(\d+)\.(\d+)$') { $num = "$($Matches[1]),$($Matches[2]),$($Matches[3]),0"; $txt = $Versao.Substring(1) } else { $num = '0,0,0,0'; $txt = 'dev' }
@"
1 VERSIONINFO
FILEVERSION $num
PRODUCTVERSION $num
FILEOS 0x40004
FILETYPE 0x1
BEGIN
  BLOCK "StringFileInfo"
  BEGIN
    BLOCK "041604B0"
    BEGIN
      VALUE "CompanyName", "Codigo Capixaba"
      VALUE "FileDescription", "Pixel Pet"
      VALUE "ProductName", "Pixel Pet"
      VALUE "InternalName", "pixel-pet"
      VALUE "OriginalFilename", "pixel-pet.exe"
      VALUE "FileVersion", "$txt"
      VALUE "ProductVersion", "$txt"
    END
  END
  BLOCK "VarFileInfo"
  BEGIN
    VALUE "Translation", 0x0416, 0x04B0
  END
END
"@ | Set-Content src/versao_exe.rc -Encoding ascii

# Ícone do exe sai do próprio sprite, então nunca fica desatualizado.
& $zig cc @comum tools/gerar_icone.c -o gerar_icone.exe
if ($LASTEXITCODE) { exit $LASTEXITCODE }
& .\gerar_icone.exe src/pet.ico
if ($LASTEXITCODE) { exit $LASTEXITCODE }

& $zig cc @comum -s "-DVERSAO=$Versao" src/main.c src/pet.c src/cenas.c src/rede.c src/rede_cli.c src/rede_srv.c src/bomba.c src/versao.c src/atualizar.c src/hd.c src/skin.c src/balao.c src/camera.c src/camera_net.c src/ponte.c src/ponte_net.c src/avisos.c src/lembretes_md.c src/versiculos.c src/biblia.c src/outlook.c src/outlook_net.c src/clima.c src/clima_net.c src/agente.c src/cli_proc.c src/pet.rc -o pixel-pet.exe -luser32 -lgdi32 -ldwmapi -lshell32 -lole32 -lwinhttp -lws2_32 -lbcrypt -ladvapi32 -loleaut32 '-Wl,--subsystem,windows'
if ($LASTEXITCODE) { exit $LASTEXITCODE }
$kb = [math]::Round((Get-Item pixel-pet.exe).Length / 1KB, 1)
"pixel-pet.exe ($Versao): $kb KB"

if ($Alvo -eq 'install') {
    # Mesmo caminho dos hooks do README; o exe em uso fica travado, então o pet é fechado antes.
    $destino = "$env:USERPROFILE\tools\pixel-pet"
    Get-Process pixel-pet, claude-pet -ErrorAction SilentlyContinue | Stop-Process -Force
    Start-Sleep -Milliseconds 300
    New-Item -ItemType Directory -Force $destino | Out-Null
    Copy-Item pixel-pet.exe "$destino\pixel-pet.exe" -Force
    Start-Process "$destino\pixel-pet.exe"
    "instalado em $destino\pixel-pet.exe"
}

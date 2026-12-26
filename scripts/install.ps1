# Установка MONOSCRIPT на Windows.
#
#   irm https://raw.githubusercontent.com/MONOPTICAL/MONOSCRIPT/main/scripts/install.ps1 | iex
#
# Через iex параметры не передать, поэтому у каждого есть переменная окружения:
#   $env:MONOSCRIPT_VERSION = "0.3.0"   версия, по умолчанию последний релиз
#   $env:MONOSCRIPT_INSTALL = "D:\ms"   куда ставить
# Или с параметрами:
#   & ([scriptblock]::Create((irm <url>))) -Version 0.3.0
#   & ([scriptblock]::Create((irm <url>))) -Uninstall
#
# Релиз должен содержать два файла:
#   monoscript-windows-x86_64.zip         bin\ms.exe и lib\monoscript\ (раскладка из loader.cpp)
#   monoscript-windows-x86_64.zip.sha256  его хеш
# Имя без версии, чтобы releases/latest/download работал без запроса к API GitHub (у API есть лимит)

param(
    [string]$Version = $env:MONOSCRIPT_VERSION,
    [string]$InstallDir = $env:MONOSCRIPT_INSTALL,
    [string]$BaseUrl = "https://github.com/MONOPTICAL/MONOSCRIPT/releases",
    [switch]$Uninstall
)

$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue" # с полосой прогресса Invoke-WebRequest в PowerShell 5.1 качает в разы медленнее

if (-not $InstallDir) { $InstallDir = Join-Path $env:LOCALAPPDATA "Programs\monoscript" }
$BinDir = Join-Path $InstallDir "bin"
$Asset = "monoscript-windows-x86_64.zip"

function Fail([string]$Message) {
    Write-Host "error: $Message" -ForegroundColor Red
    # exit закрыл бы окно PowerShell, если скрипт запущен через iex
    throw $Message
}

# PATH читаем и пишем через реестр, а не [Environment]: тот раскрывает записи вида %USERPROFILE%\bin
# и сохраняет их уже раскрытыми как REG_SZ, то есть навсегда портит PATH пользователя
function Get-UserPath {
    $key = Get-Item "HKCU:\Environment"
    $path = $key.GetValue("Path", "", "DoNotExpandEnvironmentNames")
    if ($path) { return $path.Split(";") | Where-Object { $_ } }
    return @()
}

function Set-UserPath([string[]]$Entries) {
    # Тип значения оставляем прежним, ExpandString только для нового
    $key = Get-Item "HKCU:\Environment"
    $kind = "ExpandString"
    if ($key.GetValueNames() -contains "Path") { $kind = $key.GetValueKind("Path").ToString() }
    New-ItemProperty -Path "HKCU:\Environment" -Name "Path" -PropertyType $kind -Value ($Entries -join ";") -Force | Out-Null
    # Запись в реестр никому не сообщает об изменении, а SetEnvironmentVariable рассылает WM_SETTINGCHANGE:
    # без этого новые терминалы из проводника не увидят PATH до перезахода в систему
    [Environment]::SetEnvironmentVariable("MONOSCRIPT_PATH_REFRESH", "1", "User")
    [Environment]::SetEnvironmentVariable("MONOSCRIPT_PATH_REFRESH", $null, "User")
}

# Удаляем папку только если в ней наша установка: InstallDir мог прийти из переменной окружения с опечаткой
function Remove-Installation {
    if (-not (Test-Path $InstallDir)) { return }
    if (-not (Test-Path (Join-Path $BinDir "ms.exe"))) {
        Fail "$InstallDir exists but does not look like a MONOSCRIPT installation (no bin\ms.exe), not touching it"
    }
    Remove-Item -Recurse -Force $InstallDir
}

if ($Uninstall) {
    Remove-Installation
    if (Test-Path "$InstallDir.monoscript-old") { Remove-Item -Recurse -Force "$InstallDir.monoscript-old" -ErrorAction SilentlyContinue }
    Set-UserPath (Get-UserPath | Where-Object { $_ -ne $BinDir })
    Write-Host "MONOSCRIPT removed from $InstallDir"
    return
}

# ARM64 Windows запускает x64 через эмуляцию, а 32-битную систему не поддерживаем
$arch = $env:PROCESSOR_ARCHITEW6432
if (-not $arch) { $arch = $env:PROCESSOR_ARCHITECTURE }
if ($arch -ne "AMD64" -and $arch -ne "ARM64") { Fail "unsupported architecture $arch, only 64-bit Windows is supported" }

# В PowerShell 5.1 по умолчанию может быть выключен TLS 1.2, а GitHub без него не отвечает
[Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12

if ($Version) {
    $tag = "v" + $Version.TrimStart("v")
    $url = "$BaseUrl/download/$tag/$Asset"
} else {
    $tag = "latest"
    $url = "$BaseUrl/latest/download/$Asset"
}

$temp = Join-Path ([IO.Path]::GetTempPath()) ("monoscript-" + [Guid]::NewGuid())
New-Item -ItemType Directory -Path $temp | Out-Null
try {
    $zip = Join-Path $temp $Asset
    Write-Host "Downloading MONOSCRIPT ($tag)..."
    try {
        Invoke-WebRequest -UseBasicParsing -Uri $url -OutFile $zip
        $expected = (Invoke-WebRequest -UseBasicParsing -Uri "$url.sha256").Content
    } catch {
        Fail "could not download $url : $($_.Exception.Message)"
    }

    # Файл .sha256 в формате sha256sum: "<хеш>  <имя>", а Content бывает байтами, если сервер не сказал charset
    if ($expected -is [byte[]]) { $expected = [Text.Encoding]::ASCII.GetString($expected) }
    $expected = ($expected.Trim() -split "\s+")[0].ToLower()
    $actual = (Get-FileHash -Algorithm SHA256 $zip).Hash.ToLower()
    if ($expected -ne $actual) { Fail "checksum mismatch for $Asset (expected $expected, got $actual)" }

    $unpacked = Join-Path $temp "unpacked"
    Expand-Archive -Path $zip -DestinationPath $unpacked
    if (-not (Test-Path (Join-Path $unpacked "bin\ms.exe"))) { Fail "$Asset has no bin\ms.exe" }

    # Проверяем DLL и MONOSAFE до замены старой установки, включая поддержку старых архивов.
    $candidate = Join-Path $unpacked "bin\ms.exe"
    $helpText = & $candidate --help
    if ($LASTEXITCODE -ne 0) { Fail "Cannot start ms.exe, check the DLLs in the release archive" }
    if ($helpText -match "--verify-strict") {
        $check = Join-Path $temp "check.ms"
        "[i32]main()`n|   ensures result == 0`n|   return 0`n" | Set-Content -Encoding Ascii $check
        $log = Join-Path $temp "check.log"
        $proc = Start-Process -FilePath $candidate -NoNewWindow -Wait -PassThru `
            -ArgumentList @("--verify-strict", ('"' + $check + '"')) -RedirectStandardError $log -RedirectStandardOutput "$log.out"
        if ($proc.ExitCode -ne 0) {
            Get-Content $log | Write-Host
            Fail "MONOSAFE self-test failed, keeping the current installation"
        }
        Write-Host "MONOSAFE self-test passed"
    }

    # Сначала копируем рядом, потом меняем папки местами: при нехватке места или запущенном ms.exe старая версия
    # остаётся целой. Copy, а не Move: Move-Item в PowerShell 5.1 не переносит папку на другой диск
    New-Item -ItemType Directory -Force -Path (Split-Path $InstallDir) | Out-Null
    $fresh = "$InstallDir.monoscript-new" # имена, которых не может быть у чужой папки
    $old = "$InstallDir.monoscript-old"
    foreach ($left in $fresh, $old) {
        if (Test-Path $left) { Remove-Item -Recurse -Force $left -ErrorAction SilentlyContinue }
        if (Test-Path $left) { Fail "$left is in use. Close running ms programs, then try again" }
    }
    if ((Test-Path $InstallDir) -and -not (Test-Path (Join-Path $BinDir "ms.exe"))) {
        Fail "$InstallDir exists but does not look like a MONOSCRIPT installation (no bin\ms.exe), not touching it"
    }
    Copy-Item -Recurse -Path $unpacked -Destination $fresh
    if (Test-Path $InstallDir) {
        try {
            Move-Item $InstallDir $old
        } catch {
            Remove-Item -Recurse -Force $fresh
            Fail "$InstallDir is in use. Close running ms programs and terminals opened in it, then try again"
        }
    }
    Move-Item $fresh $InstallDir
    # Папку с запущенным ms.exe Windows даёт переименовать, но не удалить. Остаток уберёт следующая установка или -Uninstall
    if (Test-Path $old) { Remove-Item -Recurse -Force $old -ErrorAction SilentlyContinue }
    if (Test-Path $old) { Write-Host "Note: the previous version is still running. After it stops, you can delete $old" }
} finally {
    Remove-Item -Recurse -Force $temp -ErrorAction SilentlyContinue
}

if ((Get-UserPath) -notcontains $BinDir) {
    Set-UserPath (@(Get-UserPath) + $BinDir)
    Write-Host "Added $BinDir to your PATH, new terminals will see it"
}
# В текущей сессии PATH сам не обновится
if (($env:Path.Split(";")) -notcontains $BinDir) { $env:Path = "$env:Path;$BinDir" }

$ms = Join-Path $BinDir "ms.exe"
$installed = & $ms --version 2>$null
if ($LASTEXITCODE -eq 0 -and $installed) {
    Write-Host "Installed $installed to $InstallDir" -ForegroundColor Green
} else {
    Write-Host "Installed to $InstallDir, but 'ms --version' did not run, the build may be missing a DLL" -ForegroundColor Yellow
}
if (-not (Get-Command gcc -ErrorAction SilentlyContinue)) {
    Write-Host "Note: 'ms --compile' needs gcc in PATH, 'ms run' works without it"
}
# MonoVM пока собирается только под Linux
if ($helpText -match "plugin build") {
    Write-Host "Note: calling .wasm plugins is not supported on Windows yet"
}
# Другой ms раньше в PATH: без этого кажется, что обновление не сработало
$found = Get-Command ms -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
if ($found -and $found.Source -ne $ms) {
    Write-Host "Note: 'ms' runs $($found.Source), not the version just installed" -ForegroundColor Yellow
}
Write-Host "Try it: ms new hello; cd hello; ms run"

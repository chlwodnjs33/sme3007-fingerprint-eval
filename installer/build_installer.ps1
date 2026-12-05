# FpEval 설치 파일 만들기
#
#   powershell -ExecutionPolicy Bypass -File installer\build_installer.ps1            # 빌드 + 테스트 + 설치 파일
#   powershell -ExecutionPolicy Bypass -File installer\build_installer.ps1 -SkipBuild # 이미 빌드된 파일로 설치 파일만
#
# 필요한 것: Visual Studio 2022 (C++), Qt 6.8 (msvc2022_64), Inno Setup 6
# 결과: build-installer\FpEval-Setup-<버전>.exe
param(
    [switch]$SkipBuild,
    [string]$QtDir = "C:\Qt\6.8.3\msvc2022_64"
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

function Invoke-Step([string]$title, [scriptblock]$action) {
    Write-Host "==> $title" -ForegroundColor Cyan
    $global:LASTEXITCODE = 0
    & $action
    if ($LASTEXITCODE -and $LASTEXITCODE -ne 0) { throw "$title failed (exit code $LASTEXITCODE)" }
}

# 버전은 최상위 CMakeLists.txt 의 project(... VERSION x.y.z) 를 따른다
$cmakeText = Get-Content -Raw -Encoding UTF8 "CMakeLists.txt"
if ($cmakeText -notmatch 'project\(\w+ VERSION (\d+\.\d+\.\d+)') { throw "CMakeLists.txt 에서 VERSION 을 찾지 못했습니다" }
$version = $Matches[1]
Write-Host "FpEval $version"

# ------------------------------------------------------------------ 1. 빌드와 테스트
if (-not $SkipBuild) {
    # 32-bit 먼저: FpAlgo.dll, AlgoHost32.exe, 시험용 DLL (x64 GUI 빌드가 AlgoHost32.exe 를 복사해 간다)
    Invoke-Step "Win32 빌드" {
        if (-not (Test-Path "build-win32\CMakeCache.txt")) { cmake -S . -B build-win32 -G "Visual Studio 17 2022" -A Win32 }
        cmake --build build-win32 --config Release
    }
    Invoke-Step "x64 빌드 (GUI)" {
        if (-not (Test-Path "build-x64\CMakeCache.txt")) {
            cmake -S . -B build-x64 -G "Visual Studio 17 2022" -A x64 "-DCMAKE_PREFIX_PATH=$QtDir"
        }
        cmake --build build-x64 --config Release
    }
    if (-not (Test-Path "build-x64\Release\FpAlgo.dll")) { throw "64-bit FpAlgo.dll 이 없습니다 (build-x64\Release)" }
    Invoke-Step "단위 테스트" { & "build-x64\eval\Release\evaltests.exe" }
    if (Test-Path "data") {
        Invoke-Step "KISA DLL 호출 검사 (64-bit)" { & "build-x64\Release\dllcheck.exe" "build-x64\Release\FpAlgo.dll" "data" }
        Invoke-Step "KISA DLL 호출 검사 (32-bit)" { & "build-win32\Release\dllcheck.exe" "build-win32\Release\FpAlgo.dll" "data" }
    }
}

# ------------------------------------------------------------------ 2. 설치할 파일 모으기
$stage = Join-Path $root "build-installer\stage"
Invoke-Step "파일 모으기 ($stage)" {
    if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
    foreach ($dir in "app", "algorithm", "algorithm\x86", "testdll", "examples", "docs\licenses") { New-Item -ItemType Directory -Force (Join-Path $stage $dir) | Out-Null }

    # 평가 프로그램: GUI 폴더(windeployqt 로 Qt 런타임이 들어 있음) + 명령줄 프로그램
    $gui = "build-x64\eval\gui\Release"
    Copy-Item -Recurse "$gui\*" "$stage\app" -Exclude *.pdb, *.lib, *.exp, *.ilk
    Copy-Item "build-x64\eval\Release\FpEvalCli.exe" "$stage\app"
    foreach ($exe in "FpEval.exe", "FpEvalCli.exe", "AlgoHost32.exe", "AlgoHost64.exe", "Qt6Core.dll", "platforms\qwindows.dll") {
        if (-not (Test-Path "$stage\app\$exe")) { throw "$exe 가 없습니다. 빌드를 확인하세요." }
    }

    # VC++ 런타임을 프로그램 폴더에 함께 넣는다 (재배포 패키지를 따로 설치하지 않아도 되게)
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    $crt = Get-ChildItem "$vs\VC\Redist\MSVC\*\x64\Microsoft.VC143.CRT" | Sort-Object FullName | Select-Object -Last 1
    if (-not $crt) { throw "VC++ 재배포 파일(Microsoft.VC143.CRT)을 찾지 못했습니다" }
    foreach ($dll in "msvcp140.dll", "msvcp140_1.dll", "msvcp140_2.dll", "vcruntime140.dll", "vcruntime140_1.dll") {
        Copy-Item (Join-Path $crt.FullName $dll) "$stage\app"
    }

    # 알고리즘 DLL: 기본은 64-bit (제출 기준). 같은 알고리즘의 32-bit DLL은 algorithm\x86 (점수 동일)
    Copy-Item "build-x64\Release\FpAlgo.dll" "$stage\algorithm"
    Copy-Item "build-win32\Release\FpAlgo.dll" "$stage\algorithm\x86"
    # 오류 감지 시험용 DLL (32-bit)
    Copy-Item "build-win32\eval\Release\dummy_*.dll" "$stage\testdll"

    # 비교쌍 목록 예시 (부분 평가)
    Copy-Item "installer\examples\*" "$stage\examples"

    # 문서
    Copy-Item "installer\사용 안내.txt", "installer\THIRD_PARTY_NOTICES.txt" "$stage\docs"
    Copy-Item "installer\licenses\*" "$stage\docs\licenses"
}

# ------------------------------------------------------------------ 3. 설치 파일 컴파일
$iscc = @(
    "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe",
    "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe",
    "$env:ProgramFiles\Inno Setup 6\ISCC.exe"
) | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { throw "Inno Setup 6 이 없습니다: winget install JRSoftware.InnoSetup" }

$output = Join-Path $root "build-installer"
Invoke-Step "설치 파일 만들기" {
    & $iscc /Q "/DAppVersion=$version" "/DStageDir=$stage" "/DOutputDir=$output" "installer\FpEval.iss"
}
$setup = Join-Path $output "FpEval-Setup-$version.exe"
$size = [math]::Round((Get-Item $setup).Length / 1MB, 1)
Write-Host "완료: $setup ($size MB)" -ForegroundColor Green

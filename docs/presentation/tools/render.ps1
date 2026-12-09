# pptx → 슬라이드별 PNG (PowerPoint 자동화). 사용: powershell -File render.ps1 <deck.pptx> <출력 폴더> [가로 픽셀]
param([string]$Deck, [string]$Out, [int]$Width = 1600)
$ErrorActionPreference = "Stop"
New-Item -ItemType Directory -Force $Out | Out-Null
Get-ChildItem $Out -Filter "slide-*.png" -ErrorAction SilentlyContinue | Remove-Item -Force
$job = Start-Job -ArgumentList $Deck, $Out, $Width -ScriptBlock {
    param($Deck, $Out, $Width)
    $app = New-Object -ComObject PowerPoint.Application
    try {
        # 읽기 전용, 제목 없음, 창 없이 연다
        $p = $app.Presentations.Open($Deck, -1, 0, 0)
        $h = [int]($Width * $p.PageSetup.SlideHeight / $p.PageSetup.SlideWidth)
        $i = 0
        foreach ($s in $p.Slides) {
            $i++
            $s.Export((Join-Path $Out ("slide-{0:D2}.png" -f $i)), "PNG", $Width, $h)
        }
        $p.Close()
        "exported $i"
    } finally { $app.Quit() }
}
if (Wait-Job $job -Timeout 300) { Receive-Job $job } else { Stop-Job $job; "TIMEOUT"; Get-Process POWERPNT -ErrorAction SilentlyContinue | Stop-Process -Force }
Remove-Job $job -Force

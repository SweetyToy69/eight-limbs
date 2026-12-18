# Copies the web game into the app's assets and swaps CDN links for the bundled files.
# Usage:  powershell -ExecutionPolicy Bypass -File sync-game.ps1 [path\to\index.html]   (default: ..\web\index.html)
param([string]$Source = (Join-Path $PSScriptRoot "..\web\index.html"))
$dest = Join-Path $PSScriptRoot 'app\src\main\assets\index.html'
$h = [IO.File]::ReadAllText($Source) -replace "`r`n", "`n"
$fontLinks = '<link rel="preconnect" href="https://fonts.googleapis.com">' + "`n" +
             '<link href="https://fonts.googleapis.com/css2?family=Anton&family=Barlow:wght@500;700&display=swap" rel="stylesheet">'
$faces = "<style>@font-face{font-family:Anton;src:url(fonts/anton-400.woff2) format('woff2');font-weight:400}" +
         "@font-face{font-family:Barlow;src:url(fonts/barlow-500.woff2) format('woff2');font-weight:500}" +
         "@font-face{font-family:Barlow;src:url(fonts/barlow-700.woff2) format('woff2');font-weight:700}" +
         "#fs{display:none!important}</style>"
$cdn = 'https://cdnjs.cloudflare.com/ajax/libs/three.js/r128/three.min.js'
if (-not $h.Contains($fontLinks) -or -not $h.Contains($cdn)) { throw "Source no longer has the expected font/three.js tags; update sync-game.ps1." }
$h = $h.Replace($fontLinks, $faces).Replace($cdn, 'three.min.js')
[IO.File]::WriteAllText($dest, $h, (New-Object Text.UTF8Encoding $false))
"Synced $Source -> $dest"

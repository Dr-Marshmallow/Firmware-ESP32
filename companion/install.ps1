<#
.SYNOPSIS
Prepara PC Deck su questo PC.

.PARAMETER Autostart
Avvia PC Deck a ogni accesso a Windows, senza finestra.

.PARAMETER RemoveAutostart
Annulla l'avvio automatico.
#>
param(
    [switch]$Autostart,
    [switch]$RemoveAutostart
)

$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$shortcutPath = Join-Path ([Environment]::GetFolderPath('Startup')) 'PC Deck.lnk'

if ($RemoveAutostart) {
    if (Test-Path $shortcutPath) { Remove-Item $shortcutPath }
    'Avvio automatico rimosso.'
    return
}

$python = Join-Path $root '.venv\Scripts\python.exe'
if (-not (Test-Path $python)) {
    python -m venv (Join-Path $root '.venv')
    if ($LASTEXITCODE) { throw 'Serve Python 3.11 o successivo: https://www.python.org/downloads/' }
}
& $python -m pip install --quiet --disable-pip-version-check -r (Join-Path $root 'requirements.txt')
if ($LASTEXITCODE) { throw 'Installazione delle dipendenze non riuscita.' }

if ($Autostart) {
    $shortcut = (New-Object -ComObject WScript.Shell).CreateShortcut($shortcutPath)
    $shortcut.TargetPath = Join-Path $root '.venv\Scripts\pythonw.exe'
    $shortcut.Arguments = '-m pcdeck'
    $shortcut.WorkingDirectory = $root
    $shortcut.Save()
    'PC Deck partirà a ogni accesso a Windows.'
}
'Installazione completata.'

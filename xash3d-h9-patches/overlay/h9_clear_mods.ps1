# h9_clear_mods.ps1 -- turn off or delete your mods without the game, for a game that no longer opens.
# clear_mods.bat starts it. It touches ts_mods\ beside it and nothing else, and follows no link.
#
#   ts_mods\mods.lst         which mods are on; "turn all off" makes every "on" an "off"
#   ts_mods\<number>\        a mod from havoc9.org
#   ts_mods\local\<name>\    a mod put in by hand: deleted only after a question of its own
#
# terms_seen.ini, ts\ and everything else of the game stay as they are.
# The game does the same itself (Browse Content, Installed) when it opens.
#
# -Do off | delete | none, -Local and -Root are for the test: no questions are asked with -Do.
#
# Source: xash3d-h9-patches\overlay\h9_clear_mods.ps1 -- edit it there, not in H9XASH.
param([string]$Root = $PSScriptRoot, [string]$Do = '', [switch]$Local)

$ErrorActionPreference = 'Stop'
$Root = [IO.Path]::GetFullPath($Root).TrimEnd('\')
# the long form of a path: names with a dot or a space at the end, and paths over 260 letters, are deleted too
if ($Root.StartsWith('\\')) { $Base = '\\?\UNC\' + $Root.Substring(2) } else { $Base = '\\?\' + $Root }
$Mods = $Base + '\ts_mods'
$Hand = $Mods + '\local'
$List = $Mods + '\mods.lst'
$Bytes = [Text.Encoding]::GetEncoding(28591)   # each byte of the list as it is
$script:Failed = 0

function Get-Kind([string]$Path) {
    try { $a = [IO.File]::GetAttributes($Path) } catch { return 'none' }
    if ($a -band [IO.FileAttributes]::ReparsePoint) { return 'link' }
    if ($a -band [IO.FileAttributes]::Directory) { return 'folder' }
    'file'
}

# A link goes, what it leads to stays.
function Remove-Tree([string]$Path) {
    try {
        $a = [IO.File]::GetAttributes($Path)
        $folder = $a -band [IO.FileAttributes]::Directory
        if (-not ($a -band [IO.FileAttributes]::ReparsePoint)) {
            if ($folder) { foreach ($e in [IO.Directory]::GetFileSystemEntries($Path)) { Remove-Tree $e } }
            [IO.File]::SetAttributes($Path, [IO.FileAttributes]::Normal)
        }
        if ($folder) { [IO.Directory]::Delete($Path, $false) } else { [IO.File]::Delete($Path) }
    } catch {
        $script:Failed++
        if ($script:Failed -le 5) { Write-Host ('  could not delete ' + $Path.Substring($Base.Length + 1) + ': ' + $_.Exception.InnerException.Message) }
    }
}

function Get-Size([string]$Path) {
    [double]$n = 0
    foreach ($e in [IO.Directory]::GetFileSystemEntries($Path)) {
        switch (Get-Kind $e) { 'folder' { $n += Get-Size $e } 'file' { $n += (New-Object IO.FileInfo $e).Length } }
    }
    $n
}

function Show-Size([double]$n) {
    if ($n -ge 1GB) { '{0:N1} GB' -f ($n / 1GB) } elseif ($n -ge 1MB) { '{0:N0} MB' -f ($n / 1MB) } else { '{0:N0} KB' -f [Math]::Ceiling($n / 1KB) }
}

function Read-List {
    if ((Get-Kind $List) -ne 'file') { return @() }
    @($Bytes.GetString([IO.File]::ReadAllBytes($List)) -split "`r?`n" | Where-Object { $_ -ne '' })
}

# A new file in the old one's place: were it a link, what it leads to is not written.
function Write-List($Lines) {
    if ((Get-Kind $List) -ne 'none') { [IO.File]::Delete($List) }
    if (@($Lines).Count) { [IO.File]::WriteAllBytes($List, $Bytes.GetBytes((@($Lines) -join "`n") + "`n")) }
}

function Set-AllOff {
    Write-List @(Read-List | ForEach-Object { $_ -replace '^on ', 'off ' })
    if ((Get-Kind ($Mods + '\starting.txt')) -ne 'none') { [IO.File]::Delete($Mods + '\starting.txt') }
}

function Get-Mods {
    $on = @{}
    foreach ($l in Read-List) { $w, $key = $l -split ' ', 2; if ($key -and -not $on.ContainsKey($key)) { $on[$key] = $w } }
    $places = @(@{ At = $Mods; Hand = $false })
    if ((Get-Kind $Hand) -eq 'folder') { $places += @{ At = $Hand; Hand = $true } }
    foreach ($p in $places) {
        foreach ($e in [IO.Directory]::GetFileSystemEntries($p.At)) {
            $name = $e.Substring($p.At.Length + 1)
            $kind = Get-Kind $e
            if ($kind -eq 'file' -or (-not $p.Hand -and $name -notmatch '^[1-9][0-9]{0,9}$')) { continue }
            $key = $name; if ($p.Hand) { $key = 'local/' + $name }
            $title = $name; $size = 0
            if ($kind -eq 'folder') {
                $size = Get-Size $e
                $record = $e + '\record.txt'
                if (-not $p.Hand -and (Get-Kind $record) -eq 'file') {
                    foreach ($l in [IO.File]::ReadAllLines($record)) { if ($l -match '^name (.+)$') { $title = $Matches[1] -replace '[^\x20-\x7e]', '?'; break } }
                }
            }
            New-Object PSObject -Property @{ Path = $e; Key = $key; Title = $title; Hand = $p.Hand; Size = $size; On = $on[$key] -eq 'on' }
        }
    }
}

function Remove-Mods($Which) {
    Set-AllOff   # first: a mod that cannot be deleted whole is not loaded either
    foreach ($m in @($Which)) { Remove-Tree $m.Path }
    $gone = @($Which | Where-Object { (Get-Kind $_.Path) -eq 'none' } | ForEach-Object { $_.Key })
    Write-List @(Read-List | Where-Object { $gone -notcontains ($_ -split ' ', 2)[1] })
    Write-Host ('  ' + $gone.Count + ' of ' + @($Which).Count + ' deleted.')
}

Write-Host ''
Write-Host 'HAVOC 9: your mods, without the game'
Write-Host ''
$kind = Get-Kind $Mods
if ($kind -eq 'link') { Write-Host 'ts_mods is a link to another place. It is left alone: look at it yourself.'; exit 1 }
if ($kind -ne 'folder') { Write-Host 'You have no mods. There is nothing to clear.'; exit 0 }
if ((Get-Kind $Hand) -eq 'link') { Write-Host 'ts_mods\local is a link to another place. It is left alone.'; Write-Host '' }

$running = @(Get-Process -Name 'HAVOC 9' -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path.StartsWith($Root + '\', [StringComparison]::OrdinalIgnoreCase) })
if ($running.Count) { Write-Host 'The game is running. Close it, then start this again.'; exit 1 }

$all = @(Get-Mods)
if (-not $all.Count) { Write-Host 'You have no mods. There is nothing to clear.'; exit 0 }
$site = @($all | Where-Object { -not $_.Hand })
$byHand = @($all | Where-Object { $_.Hand })
foreach ($m in $all) {
    $state = 'off'; if ($m.On) { $state = 'on' }
    $from = 'from havoc9.org'; if ($m.Hand) { $from = 'put in by hand' }
    Write-Host ('  {0,-3}  {1,9}  {2}  ({3})' -f $state, (Show-Size $m.Size), ($m.Title -replace '[^\x20-\x7e]', '?'), $from)
}
Write-Host ''

$ask = -not $Do
if ($ask) {
    Write-Host '  1  Turn all mods off. Nothing is deleted; you can turn them on again in the game.'
    Write-Host '  2  Delete mods.'
    Write-Host '  Anything else: change nothing.'
    Write-Host ''
    $answer = Read-Host 'Your choice'
    if ($answer -eq '1') { $Do = 'off' } elseif ($answer -eq '2') { $Do = 'delete' }
}

if ($Do -eq 'off') {
    Set-AllOff
    Write-Host 'All mods are off. Start the game as always.'
} elseif ($Do -eq 'delete') {
    $which = @()
    if ($site.Count) {
        $yes = $true
        if ($ask) { $yes = (Read-Host ('Delete the {0} from havoc9.org ({1})? No copy is kept. y or n' -f $site.Count, (Show-Size ($site | Measure-Object Size -Sum).Sum))) -eq 'y' }
        if ($yes) {
            $which += $site
            if ((Get-Kind ($Mods + '\.job')) -ne 'none') { Remove-Tree ($Mods + '\.job') }   # downloads that were not finished
        }
    }
    if ($byHand.Count) {
        $yes = [bool]$Local
        if ($ask) { $yes = (Read-Host ('Delete the {0} you put in by hand too ({1})? No copy is kept. y or n' -f $byHand.Count, (Show-Size ($byHand | Measure-Object Size -Sum).Sum))) -eq 'y' }
        if ($yes) { $which += $byHand }
    }
    if ($which.Count) { Remove-Mods $which } else { Write-Host 'Nothing was deleted.' }
} else { Write-Host 'Nothing was changed.' }

if ($script:Failed) { Write-Host 'Some files could not be deleted. The mods are off all the same. Is the game or an editor still open?'; exit 1 }
exit 0

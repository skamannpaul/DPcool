param([Parameter(Mandatory=$true)][string]$Build)
$ErrorActionPreference = 'Stop'
$pipeName = 'DPcool.Test.' + [guid]::NewGuid().ToString('N')
$profileFile = Join-Path $Build ('test-' + [guid]::NewGuid().ToString('N') + '.json')
function Start-TestMonitor {
    $psi=[Diagnostics.ProcessStartInfo]::new((Join-Path $Build 'DPcoolService.exe'))
    $psi.WorkingDirectory = $Build
    $psi.UseShellExecute = $false
    $psi.CreateNoWindow = $true
    $psi.WindowStyle = [Diagnostics.ProcessWindowStyle]::Hidden
    $psi.RedirectStandardInput = $true
    $psi.ArgumentList.Add('--simulate')
    $psi.ArgumentList.Add($pipeName)
    $psi.ArgumentList.Add($profileFile)
    return [Diagnostics.Process]::Start($psi)
}
function Stop-TestMonitor($handle) {
    if (!$handle.HasExited) {
        $handle.StandardInput.WriteLine('stop')
        if (!$handle.WaitForExit(7000)) { throw 'Simulation shutdown timed out' }
    }
    if ($handle.ExitCode -ne 0) { throw "Test monitor exited $($handle.ExitCode)" }
    $handle.Dispose()
}
function Invoke-MonitorRequest($obj) {
    $p=[IO.Pipes.NamedPipeClientStream]::new('.', $pipeName,[IO.Pipes.PipeDirection]::InOut)
    try {
        $p.Connect(5500)
        $bytes=[Text.Encoding]::UTF8.GetBytes(($obj|ConvertTo-Json -Compress -Depth 12))
        $w=[IO.BinaryWriter]::new($p)
        $r=[IO.BinaryReader]::new($p)
        $w.Write([int]$bytes.Length)
        $w.Write($bytes)
        $w.Flush()
        $n=$r.ReadInt32()
        if($n -lt 2 -or $n -gt 4194304){throw 'Invalid response length'}
        $msg=$r.ReadBytes($n)
        $w.Write([byte]1)
        $w.Flush()
        [Text.Encoding]::UTF8.GetString($msg) | ConvertFrom-Json
    } finally { $p.Dispose() }
}
function Assert-Monitor($condition,$description) {
    if (!$condition) { throw "Test failed - $description" }
    Write-Output "PASS $description"
}
$proc = Start-TestMonitor
try {
    $a=Invoke-MonitorRequest @{op='status'}
    Assert-Monitor ($a.version -eq 1 -and $a.present -and !$a.linked -and !$a.frames) 'new service starts idle'
    $b=Invoke-MonitorRequest @{op='tick';values=@{'cpu.temp'=999}}
    Assert-Monitor ($b.error -and $b.values.'cpu.temp' -ne 999) 'reject forged internal samples'
    $p1=@{theme=3;rotation=0;name='测试一';items=@(@{metric='cpu.temp';style=2;x=0;y=0;w=130;h=80})}
    $p2=@{theme=5;rotation=90;name='测试二';items=@(@{metric='gpu.power';style=2;x=0;y=0;w=150;h=72})}
    $b=Invoke-MonitorRequest @{op='push';pages=@($p1,$p2);period=5;light=67}
    Assert-Monitor ($b.stream -and $b.frames -eq 1 -and $b.display.pages.Count -eq 2) 'first frame commits playlist'
    $bad=Invoke-MonitorRequest @{op='push';pages=@(@{theme=0;rotation=0;items=@()})}
    Assert-Monitor ($bad.error -and $bad.revision -eq $b.revision) 'invalid push preserves last good page'
    $off=Invoke-MonitorRequest @{op='prefs';hardwareEnabled=$false}
    Assert-Monitor ($off.hardwareEnabled -eq $false -and !$off.fallback) 'hardware and vendor switches independent'
    $prefs=Invoke-MonitorRequest @{op='prefs';hardwareEnabled=$true;interval=500;resume=$true;pump='/test/fan/1'}
    Assert-Monitor ($prefs.interval -eq 500 -and $prefs.pump -eq '/test/fan/1') 'preferences'
    Start-Sleep -Milliseconds 5800
    $c=Invoke-MonitorRequest @{op='status';revision=$b.revision}
    Assert-Monitor ($c.stream -and $c.frames -gt 3 -and $c.shown -eq 1 -and !$c.display) 'background rendering and rotation without client'
} finally { Stop-TestMonitor $proc }
$proc = Start-TestMonitor
try {
    $c = Invoke-MonitorRequest @{op='status'}
    Assert-Monitor ($c.stream -and $c.display.pages.Count -eq 2 -and $c.display.light -eq 67 -and $c.interval -eq 500 -and $c.hardwareEnabled) 'service restart restores playlist'
    $d = Invoke-MonitorRequest @{op='disconnect'}
    Assert-Monitor (!$d.linked -and !$d.stream) 'explicit disconnect'
} finally { Stop-TestMonitor $proc }
$proc = Start-TestMonitor
try {
    $d=Invoke-MonitorRequest @{op='status'}
    Assert-Monitor (!$d.linked -and !$d.stream -and $d.frames -eq 0) 'disconnected remains idle after restart'
    Assert-Monitor ($d.gameClock) 'backend advertises top-bar clock support'
    $pref=Invoke-MonitorRequest @{op='prefs';interval=5000}
    $timer=[Diagnostics.Stopwatch]::StartNew()
    do {
        Start-Sleep -Milliseconds 50
        $current=Invoke-MonitorRequest @{op='status'}
    } until ($current.tick -gt $pref.tick -or $timer.ElapsedMilliseconds -gt 3000)
    Assert-Monitor ($current.tick -gt $pref.tick) 'five-second sample period applied'
    $clock=@{theme=16;rotation=0;gameClock=@{date=$true;weekday=$true;year=$true;seconds=$true};
             items=@(@{metric='clock';slot=0;style=5;x=0;y=0;w=320;h=22})}
    $start=Invoke-MonitorRequest @{op='push';pages=@($clock)}
    Assert-Monitor ($start.stream -and $start.display.pages[0].gameClock.year) 'commit clock settings'
    Start-Sleep -Milliseconds 2250
    $live=Invoke-MonitorRequest @{op='status'}
    Assert-Monitor ($live.tick -eq $start.tick -and $live.frames -ge ($start.frames+2)) 'clock frames advance independently of telemetry'
    $clock.gameClock.seconds=$false
    $minute=[DateTime]::Now.Minute
    $silent=Invoke-MonitorRequest @{op='push';pages=@($clock)}
    Start-Sleep -Milliseconds 1220
    $end=Invoke-MonitorRequest @{op='status'}
    $boundary=if ($minute -ne [DateTime]::Now.Minute) { 1 } else { 0 }
    Assert-Monitor ($end.tick -eq $silent.tick -and $end.frames -le ($silent.frames+$boundary)) 'seconds disabled stops per-second frames'
} finally { Stop-TestMonitor $proc }
$proc = Start-TestMonitor
try {
    $saved=Invoke-MonitorRequest @{op='status'}
    $options=$saved.display.pages[0].gameClock
    Assert-Monitor ($saved.stream -and $options.date -and $options.weekday -and $options.year -and !$options.seconds) 'clock options survive service restart'
    $clock.gameClock.seconds=$true
    $started=Invoke-MonitorRequest @{op='push';pages=@($clock)}
    $stopped=Invoke-MonitorRequest @{op='disconnect'}
    Start-Sleep -Milliseconds 1200
    $idle=Invoke-MonitorRequest @{op='status'}
    Assert-Monitor (!$idle.stream -and !$idle.linked -and $idle.frames -eq $stopped.frames) 'clock cannot reconnect a disconnected screen'
} finally { Stop-TestMonitor $proc }
if (Test-Path -LiteralPath $profileFile) { Remove-Item -LiteralPath $profileFile -Force }

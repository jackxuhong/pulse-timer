# CI only: runs build\pulsetimer.exe against a real Pulse Hub (in hub\) and checks what arrives. See build.yml.
$ErrorActionPreference = 'Stop'
$api = 'http://127.0.0.1:8080/api/v1'
$env:PGHOST = '127.0.0.1'; $env:PGUSER = 'postgres'; $env:PGPASSWORD = 'root'; $env:PGDATABASE = 'postgres'
$env:PULSE_ADMIN_PASSWORD = 'ci-only-password'
$svc = Get-Service 'postgresql*' | Select-Object -First 1
Set-Service $svc.Name -StartupType Manual
Start-Service $svc.Name

Push-Location hub
npm ci --omit=dev --no-audit --no-fund
if ($LASTEXITCODE) { throw 'npm ci failed' }
Pop-Location
function Start-Hub {
    $script:hub = Start-Process node -ArgumentList 'server/index.js' -WorkingDirectory hub -PassThru -RedirectStandardOutput hub-out.txt -RedirectStandardError hub-err.txt
    foreach ($i in 1..30) { try { Invoke-RestMethod "$api/health" | Out-Null; return } catch { Start-Sleep 1 } }
    Get-Content hub-out.txt, hub-err.txt
    throw "the hub didn't start"
}
function Wait-For($what, $seconds, $test) {
    foreach ($i in 1..$seconds) { if (& $test) { return }; Start-Sleep 1 }
    Get-Content (Join-Path $data 'History\*.txt'), hub-out.txt, hub-err.txt
    throw "timed out: $what"
}

# Someone on the hub, and the same person on the tablet under an old name.
Start-Hub
$token = (Invoke-RestMethod "$api/admin/login" -Method Post -ContentType 'application/json' -Body '{"password":"ci-only-password"}').token
$body = [Text.Encoding]::UTF8.GetBytes('{"name":"Sam","names":{"zh":"' + [char]0x6885 + '"}}')
$id = (Invoke-RestMethod "$api/profiles" -Method Post -Headers @{ Authorization = "Bearer $token" } -ContentType 'application/json; charset=utf-8' -Body $body).id
Stop-Process $hub.Id; Start-Sleep 1

$data = Join-Path $env:RUNNER_TEMP 'hub-data'
New-Item -ItemType Directory -Force (Join-Path $data 'History') | Out-Null
function Write-Data($name, $text) { Set-Content -NoNewline -Encoding utf8BOM (Join-Path $data $name) $text }
$t = [DateTime]::UtcNow.AddHours(-3).ToFileTimeUtc() / 10000
$t = [long][Math]::Floor($t)
$strength = "when=$t`nsecs=1800`nfinished=1`nkind=strength`nhub=waiting`nlift=3|90|Squat`nliftex=squat|weighted`nlift=1|60|Plank`nliftex=plank|hold`nset=0|5|800`nset=0|5|825`nset=1|0|0|45`n`n"
$tabata = "when=$($t + 7200000)`nsecs=240`nfinished=0`nkind=workout`nhub=waiting`nkey=preset.tabata`nmode=tabata`nwarmup=10`nwork=20`nrest=10`nrounds=8`nrounds_done=6`n`n"
$older = "when=$($t - 86400000)`nsecs=600`nfinished=1`nkind=workout`nmode=countdown`nwork=600`n`n"
$broken = "when=1000`nsecs=60`nfinished=1`nkind=workout`nhub=waiting`nmode=countdown`n`n"   # in 1601, so the hub refuses it
Write-Data 'History\Samuel.txt' ($broken + $older + $strength + $tabata)
Write-Data 'History\Kid.txt' ($tabata -replace "hub=waiting`n", '')
Write-Data 'profiles.txt' "profile=Samuel`nhub=$id`nname.en=Samuel`n`n"
Write-Data 'settings.txt' "profile=Samuel`nlb=0`nhub=http://127.0.0.1:8080`n"
$sam = Join-Path $data 'History\Samuel.txt'

# With the hub down: the app keeps running, and everything keeps waiting.
$app = Start-Process build\pulsetimer.exe -ArgumentList '--window', '--data', $data -PassThru
Start-Sleep 8
if ($app.HasExited) { throw 'the app stopped with the hub down' }
if ((Select-String 'hub=waiting' $sam).Count -ne 3) { throw 'something stopped waiting with the hub down' }

# The hub comes back: the app finds it by itself within a minute or so, without a restart.
Start-Hub
Wait-For 'the waiting workouts' 100 { -not (Select-String 'hub=waiting' $sam) }
$all = (Invoke-RestMethod "$api/workouts").workouts
$all | ConvertTo-Json -Depth 5
if ($all.Count -ne 2) { throw "expected 2 workouts on the hub, got $($all.Count)" }   # not the older one, nor the unmatched person's
if ($all | Where-Object { $_.profile_name -ne 'Sam' }) { throw 'a workout went to the wrong person' }
$s = Invoke-RestMethod "$api/workouts/$(($all | Where-Object kind -eq 'strength').id)"
$s | ConvertTo-Json -Depth 5
if ($s.sets.Count -ne 3 -or $s.sets[0].exercise_name -ne 'Back squat' -or -not $s.sets[0].exercise_id -or [double]$s.sets[1].weight_kg -ne 82.5 -or $s.sets[2].duration_s -ne 45) { throw 'the sets are wrong' }
$ms = [long]([DateTimeOffset]$s.started_at).ToUnixTimeMilliseconds()
if ($ms -ne $t - 11644473600000) { throw "the start time is wrong: $ms" }
$w = $all | Where-Object kind -eq 'other'
if ($w.program.name -ne 'Classic Tabata' -or $w.ended -ne 'early' -or $w.duration_s -ne 240) { throw 'the timer workout is wrong' }
if ((Select-String 'hub=sent' $sam).Count -ne 2 -or (Select-String 'hub=refused' $sam).Count -ne 1) { throw "the history doesn't say what was sent" }
$people = Get-Content -Raw -Encoding utf8 (Join-Path $data 'profiles.txt')
if ($people -notmatch 'name.en=Sam\s' -or $people -notmatch ('name.zh-Hans=' + [char]0x6885)) { throw "the hub's names weren't used: $people" }
Stop-Process $app.Id; Start-Sleep 1

# A reply that got lost: the same workout is sent again, and the hub still has it once.
(Get-Content -Raw -Encoding utf8 $sam) -replace 'hub=sent', 'hub=waiting' | Set-Content -NoNewline -Encoding utf8BOM $sam
$app = Start-Process build\pulsetimer.exe -ArgumentList '--window', '--data', $data -PassThru
Wait-For 'sending again' 30 { (Select-String 'hub=sent' $sam).Count -eq 2 }
if ((Invoke-RestMethod "$api/workouts").workouts.Count -ne 2) { throw 'sending again made a copy' }
Stop-Process $app.Id, $hub.Id
'Pulse Hub test passed'

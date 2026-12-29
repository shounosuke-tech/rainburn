<#
.SYNOPSIS
  開発の入口。AI も人もここから実行する。使い方: powershell -File unreal/tools/dev.ps1 <命令>
    doctor           必要な物がそろっているか調べる
    core [絞り込み]  エンジンなしの単体テスト (数秒)。ロジックを変えたら毎回
    build            エディタ用に C++ をビルドする
    test [絞り込み]  Unreal の自動テスト (画面なし)。既定は Riot
    check            core → build → test をまとめて行う。完了報告の前に
    start            題名画面から、買った人と同じ始め方で起動する (設定、待合室、Steam)
    play [マップ]    ボットとの試合を、窓で起動する (alley、rooftop、arena)。環境変数 RIOT_BOTS=3 で数を変える。終わるときは Alt+F4
    range [マップ]   射撃場: 的だけを置き、N キーで全部の銃、M キーで全部のキャラクターを試せる (K キーで技をすぐ使える)
                     play、range、host、join は、環境変数 RIOT_CHARACTER=medic で自分のキャラクターを選べる
    host [マップ]    試合の部屋を、待合室なしで立てる (開発用。途中からでも入れる)。join の窓が入ると、ボットの席と入れ替わる
    join [住所]      部屋に入る (既定はこの PC)
    python <ファイル> 画面なしのエディタで Python を実行する (素材を作る、直す)
    art new|build|check|shot <種類>/<名前>  素材を1つだけ作る、検査する、撮る (スキル riot-asset)。build は <種類>/all でその種類の全部、check は名前を省くと全部
    view <マップ> "x,y,z,yaw,pitch/…"  決めた視点 (m、度) から撮り、1枚の重さを測る。環境変数 RIOT_VIEW_SIZE=2560x1440 で大きさ、RIOT_VIEW_CROWD=7 で前に立つ人数、RIOT_VIEW_CMDS で命令を足す。RIOT_BOTS=7 で的の代わりにボットの試合
    art list         素材の担当、状態、権利の一覧
    editor           エディタを開く (Unreal MCP の接続先)
    package [構成]   ほかの PC で遊べる形に書き出す (unreal/Build/Package/Windows をフォルダごと渡す)。構成は Shipping が既定。記録を残して調べるなら Development
    golden           Godot 版から正解の値を作り直す
  失敗すると終了コードは 0 以外になる。記録は unreal/Saved/dev/ に残る。
#>
param([Parameter(Position = 0)][string]$Command = 'help', [Parameter(Position = 1)][string]$Filter = '', [Parameter(Position = 2)][string]$Asset = '')
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8
$Root = Split-Path $PSScriptRoot -Parent
$Repo = Split-Path $Root -Parent
$Project = Join-Path $Root 'Riot.uproject'
$Out = Join-Path $Root 'Saved\dev'
New-Item -ItemType Directory -Force $Out | Out-Null

function Get-EngineVersion { (Get-Content $Project -Raw -Encoding UTF8 | ConvertFrom-Json).EngineAssociation }

# UE_ROOT で場所を指定できる。なければランチャーの記録を見る。
function Find-Engine {
    if ($env:UE_ROOT) { return $env:UE_ROOT }
    $version = Get-EngineVersion
    # 新しいランチャー (2026-12 から) は、1行に1件の記録を後ろへ足していく。同じ番号は後の行が正しい。
    $record = Join-Path $env:LOCALAPPDATA 'com.epicgames.eglv2\installations.jsonl'
    if (Test-Path $record) {
        $found = @{}
        foreach ($line in Get-Content $record -Encoding UTF8 | Select-Object -Skip 1) {
            try { $entry = $line | ConvertFrom-Json } catch { continue }
            if (-not $entry.installationId) { continue }
            if ($entry.deleted) { $found.Remove($entry.installationId) } else { $found[$entry.installationId] = $entry }
        }
        foreach ($entry in $found.Values) {
            if ($entry.complete -and $entry.artifactId -eq "UE_$version" -and -not $entry.parentInstallationId) { return $entry.dir }
        }
    }
    # 古いランチャー
    $key = "HKLM:\SOFTWARE\EpicGames\Unreal Engine\$version"
    if (Test-Path $key) { return (Get-ItemProperty $key).InstalledDirectory }
    return $null
}
function Get-Engine {
    $engine = Find-Engine
    if (-not $engine -or -not (Test-Path "$engine\Engine\Build\BatchFiles\Build.bat")) {
        throw "Unreal Engine $(Get-EngineVersion) が見つからない。docs/UNREAL_SETUP.md を見て入れる (場所を変えたなら環境変数 UE_ROOT)。"
    }
    return $engine
}
function Find-VisualStudio([string]$Property) {
    $where = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (-not (Test-Path $where)) { return $null }
    & $where -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property $Property
}

# 出力は記録に残し、画面には要る行だけを出す (AI が読む量を減らす)。空白を含み得る引数は、呼ぶ側で " で囲む。
function Invoke-Logged([string]$Name, [string]$Exe, [string[]]$Arguments, [string]$Pattern) {
    $log = Join-Path $Out "$Name.log"
    $line = $Arguments -join ' '
    $timer = [Diagnostics.Stopwatch]::StartNew()
    $process = Start-Process $Exe $line -NoNewWindow -PassThru -RedirectStandardOutput $log -RedirectStandardError "$log.err"
    $null = $process.Handle
    $process.WaitForExit()
    Get-Content $log, "$log.err" -Encoding UTF8 | Where-Object { $_ -match $Pattern } | Select-Object -Unique -First 12 | Out-Host
    Write-Host ("{0}: 終了コード {1}, {2:N1} 秒, 記録 {3}" -f $Name, $process.ExitCode, $timer.Elapsed.TotalSeconds, $log)
    return $process.ExitCode
}

function Invoke-Core {
    $vs = Find-VisualStudio 'installationPath'
    if (-not $vs) { throw 'C++ の入った Visual Studio が見つからない。docs/UNREAL_SETUP.md を見る。' }
    $work = Join-Path $Out 'core'
    New-Item -ItemType Directory -Force $work | Out-Null
    $sources = @(Get-ChildItem "$Root\Source\RiotCore\Private\*.cpp" | Where-Object Name -ne 'RiotCoreModule.cpp') + @(Get-ChildItem "$Root\Tests\*.cpp")
    $options = @('/nologo', '/std:c++20', '/utf-8', '/EHsc', '/W4', '/WX', '/Od', '/MP', "/I`"$Root\Source\RiotCore\Public`"", "/Fo`"$work\\`"", "/Fe`"$work\core_tests.exe`"")
    ($options + ($sources | ForEach-Object { '"' + $_.FullName + '"' })) -join "`r`n" | Set-Content "$work\build.rsp" -Encoding Unicode
    @('@echo off', 'set "PATH=%PATH%;%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"', "call `"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul || exit /b 1", "cl `"@$work\build.rsp`"") -join "`r`n" | Set-Content "$work\build.cmd" -Encoding Default
    $timer = [Diagnostics.Stopwatch]::StartNew()
    & cmd /c "`"$work\build.cmd`"" | Where-Object { $_ -match 'error|warning' } | Out-Host
    if ($LASTEXITCODE -ne 0) { Write-Host 'core: ビルド失敗'; return 1 }
    Push-Location $Root
    try { & "$work\core_tests.exe" $Filter | Out-Host; $code = $LASTEXITCODE } finally { Pop-Location }
    Write-Host ("core: 終了コード {0}, {1:N1} 秒" -f $code, $timer.Elapsed.TotalSeconds)
    return $code
}

function Invoke-Build {
    $engine = Get-Engine
    return Invoke-Logged 'build' "$engine\Engine\Build\BatchFiles\Build.bat" @('RiotEditor', 'Win64', 'Development', "-Project=`"$Project`"", '-WaitMutex', '-NoHotReloadFromIDE') 'error|warning|Result:'
}

function Invoke-Test {
    $engine = Get-Engine
    $name = if ($Filter) { $Filter } else { 'Riot' }
    $report = Join-Path $Out 'report'
    if (Test-Path $report) { Remove-Item $report -Recurse -Force }
    $arguments = @("`"$Project`"", "-ExecCmds=`"Automation RunTest $name;Quit`"", '-unattended', '-nopause', '-nosplash', '-nullrhi', '-nosound', '-nosteam', '-stdout', '-FullStdOutLogOutput', "-ReportExportPath=`"$report`"")
    $code = Invoke-Logged 'test' "$engine\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $arguments 'LogAutomationController: (Error|Warning)|Fatal error|Assertion failed'
    # 終了コードだけでは、テストが1件も見つからなかった場合に気付けない。報告の中身で決める。
    $index = Join-Path $report 'index.json'
    if (-not (Test-Path $index)) { Write-Host 'test: 報告がない (起動に失敗したか、途中で落ちた)'; return 1 }
    $result = Get-Content $index -Raw -Encoding UTF8 | ConvertFrom-Json
    foreach ($test in $result.tests | Where-Object { $_.state -ne 'Success' }) { Write-Host "FAIL $($test.fullTestPath) ($($test.state))" }
    Write-Host "test: 成功 $($result.succeeded), 警告付き $($result.succeededWithWarnings), 失敗 $($result.failed), 未実行 $($result.notRun)"
    $passed = [int]$result.succeeded + [int]$result.succeededWithWarnings
    if ($passed -eq 0 -or $result.failed -gt 0 -or $result.notRun -gt 0) { return 1 }
    return $code
}

function Invoke-Python([string]$File) {
    $script = (Resolve-Path $File).Path -replace '\\', '/'
    return Invoke-Logged 'python' "$(Get-Engine)\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" @("`"$Project`"", '-run=pythonscript', "-script=`"$script`"", '-EnablePlugins=PythonScriptPlugin,GeometryScripting', '-AllowCommandletRendering', '-unattended', '-nosplash', '-stdout', '-FullStdOutLogOutput') 'LogPython: Error|LogMaterial: Error|RiotPython'
}

function Invoke-Art([string]$Action, [string]$Name) {
    if ($Action -eq 'check') {
        $script:Filter = if ($Name) { "Riot.Art.$($Name -replace '/', '.')" } else { 'Riot.Art' }
        return Invoke-Test
    }
    if ($Action -eq 'list') {
        Get-ChildItem "$Root\Art\*\*\about.json" | ForEach-Object {
            $about = Get-Content $_.FullName -Raw -Encoding UTF8 | ConvertFrom-Json
            [pscustomobject]@{ 素材 = "$($_.Directory.Parent.Name)/$($_.Directory.Name)"; 担当 = $about.owner; 状態 = $about.status; AI = $about.ai; ライセンス = $about.license; 出典 = $about.origin }
        } | Format-Table -Wrap | Out-Host
        return 0
    }
    if ($Name -cnotmatch '^[A-Z][A-Za-z]*/[a-z][a-z0-9_]*$') { Write-Host 'art: 名前は <種類>/<小文字の名前>。例: Guns/rifle'; return 1 }
    $source = Join-Path $Root "Art\$Name"
    $kind, $short = $Name -split '/'
    if ($Action -eq 'new') {
        $contract = (Get-Content "$Root\Art\contracts.json" -Raw -Encoding UTF8 | ConvertFrom-Json).$kind
        if (-not $contract) { Write-Host "art: 種類 $kind は Art/contracts.json にない"; return 1 }
        if (Test-Path $source) { Write-Host "art: もうある: $source"; return 1 }
        New-Item -ItemType Directory -Force $source | Out-Null
        $recipe = if ($kind -in 'Audio', 'Music') { "{`n`t`"loop`": false`n}`n" } else {
            $sockets = ($contract.sockets | ForEach-Object { "`t`t`"$_`": [0.0, 0.0, 0.0]" }) -join ",`n"
            "{`n`t`"materials`": {`n`t`t`"Metal`": {`"color`": `"#45414F`", `"metallic`": 1.0, `"roughness`": 0.4}`n`t},`n`t`"sockets`": {`n$sockets`n`t}`n}`n"
        }
        $utf8 = New-Object Text.UTF8Encoding $false
        [IO.File]::WriteAllText("$source\asset.json", $recipe, $utf8)
        [IO.File]::WriteAllText("$source\about.json", "{`n`t`"owner`": `"`",`n`t`"status`": `"draft`",`n`t`"origin`": `"`",`n`t`"license`": `"`",`n`t`"ai`": true`n}`n", $utf8)
        Write-Host "art: $source を作った。次は元の形か音を置いて art build $Name"
        return 0
    }
    if (-not (Test-Path "$source\asset.json") -and $kind -ne 'Shared' -and $short -ne 'all') { Write-Host "art: $source がない。先に art new $Name"; return 1 }
    if ($Action -eq 'build') {
        $env:RIOT_ART = $Name
        return Invoke-Python "$PSScriptRoot\art.py"
    }
    if ($Action -ne 'shot') { Write-Host 'art: new、build、check、shot、list のどれか'; return 1 }
    $shots = Join-Path $Out 'art'
    New-Item -ItemType Directory -Force $shots | Out-Null
    Remove-Item "$shots\[1-4].png"
    $result = Invoke-Logged 'shot' "$(Get-Engine)\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" @("`"$Project`"", "/Engine/Maps/Entry?game=/Script/Riot.RiotGameMode?RiotShow=$Name", '-game', '-RenderOffscreen', '-ForceRes', '-ResX=1600', '-ResY=1000', '-unattended', '-nosound', '-nosplash', '-stdout') 'Error: Riot|Fatal error|Assertion failed'
    if ($result -eq 0) {
        # AI が1回で見られるよう、4つの向きを1枚にまとめる。
        Add-Type -AssemblyName System.Drawing
        $files = @(Get-ChildItem "$shots\[1-4].png" | Sort-Object Name)
        if ($files.Count -ne 4) { Write-Host 'art: 4枚そろわない。記録の Error を見る'; return 1 }
        $sheet = New-Object Drawing.Bitmap 1600, 1000
        $canvas = [Drawing.Graphics]::FromImage($sheet)
        for ($i = 0; $i -lt $files.Count; $i++) {
            $image = [Drawing.Image]::FromFile($files[$i].FullName)
            $canvas.DrawImage($image, ($i % 2) * 800, [math]::Floor($i / 2) * 500, 800, 500)
            $image.Dispose()
        }
        $canvas.Dispose()
        $sheet.Save("$shots\$kind-$short.png")
        $files | Remove-Item
        Write-Host "art: $shots\$kind-$short.png"
    }
    return $result
}

function Invoke-View([string]$Map, [string]$Spots) {
    $shots = Join-Path $Out 'art'
    New-Item -ItemType Directory -Force $shots | Out-Null
    Remove-Item "$shots\[1-9].png"
    $width, $height = $(if ($env:RIOT_VIEW_SIZE) { $env:RIOT_VIEW_SIZE } else { '1600x900' }) -split 'x'
    $code = Invoke-Logged 'view' "$(Get-Engine)\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" @("`"$Project`"", "/Engine/Maps/Entry?game=/Script/Riot.RiotGameMode?RiotMap=${Map}$(if ($env:RIOT_BOTS) { "?RiotBots=$env:RIOT_BOTS" } else { '?RiotTargets=1' })?RiotView=$($Spots.Trim())?RiotCrowd=$([int]$env:RIOT_VIEW_CROWD)", '-game', '-RenderOffscreen', '-ForceRes', "-ResX=$width", "-ResY=$height", "-ExecCmds=`"t.MaxFPS 0,r.VSync 0$(if ($env:RIOT_VIEW_CMDS) { ',' + $env:RIOT_VIEW_CMDS })`"", '-unattended', '-nosound', '-nosplash', '-stdout') 'RiotView|LogRiot\w*: (Error|Warning)|Error: Riot|Fatal error|Assertion failed'
    Get-ChildItem "$shots\[1-9].png" | ForEach-Object { Move-Item $_.FullName "$shots\$Map-$($_.Name)" -Force; Write-Host "view: $shots\$Map-$($_.Name)" }
    return $code
}

function Invoke-Doctor {
    $script:Missing = 0
    function Show-Item([string]$Label, [bool]$Ok, [string]$Detail) {
        if (-not $Ok) { $script:Missing++ }
        Write-Host ("{0} {1}: {2}" -f $(if ($Ok) { 'OK  ' } else { 'NG  ' }), $Label, $Detail)
    }
    $version = Get-EngineVersion
    $engine = Find-Engine
    Show-Item "Unreal Engine $version" ([bool]$engine) $(if ($engine) { $engine } else { '入っていない' })
    $where = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $studios = @(if (Test-Path $where) { & $where -all -products '*' -format json -utf8 | Out-String | ConvertFrom-Json | ForEach-Object { $_ } })
    $usable = @($studios | Where-Object { [version]$_.installationVersion -ge [version]'17.14' })
    Show-Item 'Visual Studio (2022 17.14 以上か 2026)' ($usable.Count -gt 0) (($studios | ForEach-Object { $_.installationVersion }) -join ', ')
    # 使ってよい版は Engine/Config/Windows/Windows_SDK.json (5.9)。14.51 などは、誤ったコードを作るため禁止されている。
    # フォルダの名前は細かい版を表さない (14.44.35207 の中に 14.44.35230 が入る)。cl.exe の版 (19.44...) で見る。
    $msvc = @($studios | ForEach-Object { Get-Item "$($_.installationPath)\VC\Tools\MSVC\*\bin\Hostx64\x64\cl.exe" -ErrorAction SilentlyContinue } |
        ForEach-Object { $f = $_.VersionInfo; "$($f.FileMajorPart - 5).$($f.FileMinorPart).$($f.FileBuildPart)" } | Sort-Object -Unique)
    $good = @($msvc | Where-Object {
        $v = [version]$_
        ($v -ge [version]'14.50.35723' -and $v -lt [version]'14.51') -or ($v -ge [version]'14.44.35211' -and $v -lt [version]'14.45') -or ($v -ge [version]'14.38.33130' -and $v -lt [version]'14.39')
    })
    Show-Item 'MSVC (14.44.35211 以上の 14.44、または 14.50.35723 以上の 14.50)' ($good.Count -gt 0) "入っている版: $($msvc -join ', ')"
    $sdk = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\Include" -ErrorAction SilentlyContinue | Where-Object Name -match '^10\.' | Sort-Object { [version]$_.Name } | Select-Object -Last 1 -ExpandProperty Name
    Show-Item 'Windows SDK (10.0.22621 以上)' ($sdk -and [version]$sdk -ge [version]'10.0.22621.0') $sdk
    Show-Item 'Git LFS' ([bool](Get-Command git-lfs -ErrorAction SilentlyContinue)) 'uasset の管理に使う'
    $free = [int]((Get-PSDrive C).Free / 1GB)
    Show-Item 'C: の空き (60 GB 以上)' ($free -ge 60) "$free GB"
    Write-Host "足りない物: $($script:Missing) 件 (入れ方は docs/UNREAL_SETUP.md)"
    if ($script:Missing -gt 0) { return 1 } else { return 0 }
}

$code = 0
switch ($Command) {
    'doctor' { $code = Invoke-Doctor }
    'core' { $code = Invoke-Core }
    'build' { $code = Invoke-Build }
    'test' { $code = Invoke-Test }
    'check' {
        $code = Invoke-Core
        if ($code -eq 0) { $code = Invoke-Build }
        if ($code -eq 0) { $code = Invoke-Test }
        Write-Host $(if ($code -eq 0) { 'check: すべて成功' } else { 'check: 失敗' })
    }
    { $_ -in 'start', 'play', 'range', 'host', 'join' } {
        $map = if ($Filter) { $Filter } else { 'alley' }
        $bots = if ($env:RIOT_BOTS) { "?RiotBots=$env:RIOT_BOTS" } else { '' }
        $who = if ($env:RIOT_CHARACTER) { "?RiotCharacter=$env:RIOT_CHARACTER" } else { '' }
        $url = switch ($Command) {
            'start' { '' }
            'play' { "/Engine/Maps/Entry?game=/Script/Riot.RiotGameMode?RiotMap=${map}$bots$who" }
            'range' { "/Engine/Maps/Entry?game=/Script/Riot.RiotGameMode?RiotMap=${map}?RiotTargets=1$who" }
            'host' { "/Engine/Maps/Entry?game=/Script/Riot.RiotGameMode?listen?RiotMap=${map}$bots$who" }
            'join' { "$(if ($Filter) { $Filter } else { '127.0.0.1' })$who" }
        }
        $process = Start-Process "$(Get-Engine)\Engine\Binaries\Win64\UnrealEditor.exe" "`"$Project`" $url -game -windowed -ResX=1600 -ResY=900 -log=$Command.log" -PassThru
        Write-Host "${Command}: $url, プロセス $($process.Id), 記録 unreal/Saved/Logs/$Command.log"
    }
    'python' { $code = Invoke-Python $Filter }
    'view' { $code = Invoke-View $(if ($Filter) { $Filter } else { 'alley' }) $Asset }
    'art' { $code = Invoke-Art $Filter $Asset }
    'editor' { Start-Process "$(Get-Engine)\Engine\Binaries\Win64\UnrealEditor.exe" "`"$Project`"" }
    'package' {
        $kind = if ($Filter) { $Filter } else { 'Shipping' }
        $code = Invoke-Logged 'package' "$(Get-Engine)\Engine\Build\BatchFiles\RunUAT.bat" @('BuildCookRun', "-project=`"$Project`"", '-noP4', '-platform=Win64', "-clientconfig=$kind", '-build', '-cook', '-stage', '-pak', '-prereqs', '-archive', "-archivedirectory=`"$Root\Build\Package`"") 'ERROR|Error:|BUILD SUCCESSFUL|BUILD FAILED'
        if ($code -eq 0) {
            # Steam から起動しない間は、この番号のファイルがないと Steam につながらない。Steam に上げるときは入れない。
            $id = (Get-Content "$Root\Content\Data\net.json" -Raw -Encoding UTF8 | ConvertFrom-Json).steam_app_id
            [IO.File]::WriteAllText("$Root\Build\Package\Windows\Riot\Binaries\Win64\steam_appid.txt", "$id")
            Write-Host "package: $Root\Build\Package\Windows"
        }
    }
    'golden' {
        $godot = "$Repo\godot\Godot_v4.7.2-stable_win64_console.exe"
        if (-not (Test-Path $godot)) {
            # 正解の値は unreal/Tests/golden に凍結してあるので、Godot 版がなくてもテストは通る。
            Write-Host "golden: Godot 版がない ($godot)。正解の値は作り直せない"
            exit 1
        }
        $code = Invoke-Logged 'golden' $godot @('--headless', '--path', "`"$Repo`"", '-s', 'unreal/tools/export_from_godot.gd') 'ERROR|書き出し'
    }
    default { Get-Help $PSCommandPath | Out-Host; $code = 1 }
}
exit $code

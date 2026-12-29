$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$root = Split-Path -Parent $PSScriptRoot
$encoding = New-Object System.Text.UTF8Encoding $false

function Fail($text) {
        Write-Host "build: $text"
        exit 1
}

function Tool($folder, $name) {
        foreach ($each in @("$name.exe", $name)) {
                $path = Join-Path $folder $each
                if (Test-Path -LiteralPath $path -PathType Leaf) {
                        return $path
                }
        }
        return $null
}

function Fetched($name, $version, $archive, $sha256, $base, $find) {
        $folder = Join-Path $root "build\$name"
        $marker = Join-Path $folder "FETCHED"
        if ((Test-Path -LiteralPath $marker) -and [System.IO.File]::ReadAllText($marker) -eq $version) {
                return $folder
        }
        if ($env:PROCESSOR_ARCHITECTURE -ne "AMD64") {
                Fail "$name $version is fetched for 64-bit x86 Windows only: install it yourself and set $(($name.ToUpperInvariant() -replace '-', '_') + '_PATH')"
        }
        New-Item -ItemType Directory -Force -Path (Join-Path $root "build") | Out-Null
        $work = Join-Path $root ("build\fetch-" + [System.Guid]::NewGuid().ToString("N"))
        New-Item -ItemType Directory -Path $work | Out-Null
        try {
                $download = Join-Path $work $archive
                Write-Host "fetching $name $version ($archive)"
                (New-Object System.Net.WebClient).DownloadFile($base + $archive, $download)
                $got = (Get-FileHash -Algorithm SHA256 -LiteralPath $download).Hash.ToLowerInvariant()
                if ($got -ne $sha256) {
                        Fail "$archive has SHA-256 $got, not $sha256"
                }
                $unpacked = Join-Path $work "unpacked"
                New-Item -ItemType Directory -Path $unpacked | Out-Null
                if ($archive.EndsWith(".zip")) {
                        Add-Type -AssemblyName System.IO.Compression.FileSystem
                        [System.IO.Compression.ZipFile]::ExtractToDirectory($download, $unpacked)
                } else {
                        & tar.exe -xzf $download -C $unpacked
                        if ($LASTEXITCODE -ne 0) {
                                Fail "$archive couldn't be unpacked"
                        }
                }
                $top = @(Get-ChildItem -LiteralPath $unpacked -Force)
                $kept = if ($top.Count -eq 1 -and $top[0].PSIsContainer) { $top[0].FullName } else { $unpacked }
                if (-not (& $find $kept)) {
                        Fail "$archive didn't hold $name where it was expected"
                }
                if (Test-Path -LiteralPath $folder) {
                        Remove-Item -LiteralPath $folder -Recurse -Force
                }
                Move-Item -LiteralPath $kept -Destination $folder
                [System.IO.File]::WriteAllText($marker, $version, $encoding)
                return $folder
        } finally {
                Remove-Item -LiteralPath $work -Recurse -Force -ErrorAction SilentlyContinue
        }
}

function WasiSdk() {
        if ($env:WASI_SDK_PATH) {
                if (-not (Tool (Join-Path $env:WASI_SDK_PATH "bin") "clang++")) {
                        Fail "WASI_SDK_PATH ($env:WASI_SDK_PATH) holds no bin\clang++"
                }
                return $env:WASI_SDK_PATH
        }
        return Fetched "wasi-sdk" "35.0" "wasi-sdk-35.0-x86_64-windows.tar.gz" "1b7b1a913800d15a033e70ec0d2ea5809023e683e08d0d57fd88c752545935ab" "https://github.com/WebAssembly/wasi-sdk/releases/download/wasi-sdk-35/" { param($top) Tool (Join-Path $top "bin") "clang++" }
}

function Blood() {
        $folder = if ($env:BLOOD_PATH) { $env:BLOOD_PATH } else { Fetched "blood" "0.0.22" "blood-0.0.22-windows-x86_64.zip" "52292dd17861f8f33edab7b8f395e52487d184c5da01c6e2392d2cb2132cfbff" "https://github.com/anomalyco/blood/releases/download/v0.0.22/" { param($top) (Tool (Join-Path $top "bin") "blood") -or (Tool $top "blood") } }
        $exe = if (Tool (Join-Path $folder "bin") "blood") { Tool (Join-Path $folder "bin") "blood" } else { Tool $folder "blood" }
        if (-not $exe) {
                Fail "$folder holds no blood"
        }
        return $exe
}

function Place($built) {
        if ($built -ne $part) {
                Copy-Item -LiteralPath $built -Destination $part -Force
        }
        if (Test-Path -LiteralPath $output) {
                [System.IO.File]::Replace($part, $output, [NullString]::Value)
        } else {
                Move-Item -LiteralPath $part -Destination $output
        }
}

$kinds = @(".c", ".cpp", ".blood", ".cs")
if ($args.Count -ne 1 -or -not (Test-Path -LiteralPath $args[0])) {
        Fail "usage: build.ps1 <resource folder> | <file>.c|.cpp|.blood|.cs"
}
$given = (Resolve-Path -LiteralPath $args[0]).Path
if (Test-Path -LiteralPath $given -PathType Container) {
        $folder = $given.TrimEnd("\")
        $entry = "main.wasm"
        $ini = Join-Path $folder "resource.ini"
        if (Test-Path -LiteralPath $ini) {
                $line = Get-Content -LiteralPath $ini | Where-Object { $_ -match "^\s*entry\s*=\s*(\S.*?)\s*$" } | Select-Object -First 1
                if ($line -and $line -match "^\s*entry\s*=\s*(\S.*?)\s*$") {
                        $entry = $Matches[1]
                }
        }
        $sources = @(Get-ChildItem -LiteralPath $folder -Recurse -File | Where-Object { $kinds -contains $_.Extension.ToLowerInvariant() -and ($_.FullName.Substring($folder.Length) -split "\\" | Where-Object { $_ -match "^(\.|bin$|obj$|build$)" }).Count -eq 0 } | Sort-Object FullName | ForEach-Object { $_.FullName })
        $output = Join-Path $folder $entry
} elseif ($kinds -contains [System.IO.Path]::GetExtension($given).ToLowerInvariant()) {
        $folder = Split-Path -Parent $given
        $sources = @($given)
        $output = [System.IO.Path]::ChangeExtension($given, ".wasm")
} else {
        Fail "usage: build.ps1 <resource folder> | <file>.c|.cpp|.blood|.cs"
}
if ($sources.Count -eq 0) {
        Fail "$folder has no .c, .cpp, .cs or .blood files"
}
$languages = @($sources | ForEach-Object { switch ([System.IO.Path]::GetExtension($_).ToLowerInvariant()) { ".cs" { "C#" } ".blood" { "Blood" } default { "C and C++" } } } | Sort-Object -Unique)
if ($languages.Count -ne 1) {
        Fail "$folder mixes $($languages -join ' and '): a resource is written in one of C and C++, C# or Blood"
}
$part = "$output.part"

$natives = Join-Path $root "ext\natives"
$newest = @(@("natives.json", "..\..\tools\natives.ps1") | ForEach-Object { (Get-Item -LiteralPath (Join-Path $natives $_)).LastWriteTimeUtc } | Sort-Object)[-1]
$current = @("natives.h", "natives.blood", "natives.cs") | Where-Object { (Test-Path -LiteralPath (Join-Path $natives $_)) -and (Get-Item -LiteralPath (Join-Path $natives $_)).LastWriteTimeUtc -ge $newest }
if (@($current).Count -ne 3) {
        & (Join-Path $PSScriptRoot "natives.ps1")
        if ($LASTEXITCODE -ne 0) {
                Fail "the native bindings couldn't be generated"
        }
}

if ($languages[0] -eq "C#") {
        $dotnet = Tool (Fetched "dotnet" "10.0.203" "dotnet-sdk-10.0.203-win-x64.zip" "cec8a6aeb262d61e8f23eb22540218eb44b6e510920f3dd2fb91080c44532121" "https://builds.dotnet.microsoft.com/dotnet/Sdk/10.0.203/" { param($top) Tool $top "dotnet" }) "dotnet"
        $wasi = Fetched "dotnet-wasi-sdk" "29.0" "wasi-sdk-29.0-x86_64-windows.tar.gz" "6c19b820577486f00332ad8d04ac506da67b0892316b8d485371a58cbf216dee" "https://github.com/WebAssembly/wasi-sdk/releases/download/wasi-sdk-29/" { param($top) Tool (Join-Path $top "bin") "clang" }
        $work = Join-Path ([System.IO.Path]::GetTempPath()) ("dotnet-" + [System.Guid]::NewGuid().ToString("N"))
        try {
                New-Item -ItemType Directory -Force -Path $work | Out-Null
                $compiles = ($sources | ForEach-Object { '    <Compile Include="' + $_ + '" />' + "`n" }) -join ''
                $files = @{
                        "resource.csproj" = "<Project Sdk=`"Microsoft.NET.Sdk`">`n  <PropertyGroup>`n    <OutputType>Library</OutputType>`n    <TargetFramework>net10.0</TargetFramework>`n    <RuntimeIdentifier>wasi-wasm</RuntimeIdentifier>`n    <AllowUnsafeBlocks>true</AllowUnsafeBlocks>`n    <PublishTrimmed>true</PublishTrimmed>`n    <SelfContained>true</SelfContained>`n    <MSBuildEnableWorkloadResolver>false</MSBuildEnableWorkloadResolver>`n    <InvariantGlobalization>true</InvariantGlobalization>`n    <OptimizationPreference>Size</OptimizationPreference>`n    <DebugType>none</DebugType>`n    <EnableDefaultCompileItems>false</EnableDefaultCompileItems>`n  </PropertyGroup>`n  <ItemGroup>`n    <Compile Include=`"$(Join-Path $root 'scripthook.cs')`" />`n    <Compile Include=`"$(Join-Path $natives 'natives.cs')`" />`n$compiles    <PackageReference Include=`"Microsoft.DotNet.ILCompiler.LLVM`" Version=`"10.0.0-rc.1.26357.1`" />`n    <PackageReference Include=`"runtime.`$(NETCoreSdkPortableRuntimeIdentifier).Microsoft.DotNet.ILCompiler.LLVM`" Version=`"10.0.0-rc.1.26357.1`" />`n  </ItemGroup>`n</Project>`n"
                        "NuGet.Config" = "<?xml version=`"1.0`" encoding=`"utf-8`"?>`n<configuration>`n  <packageSources>`n    <clear />`n    <add key=`"nuget.org`" value=`"https://api.nuget.org/v3/index.json`" />`n    <add key=`"dotnet-experimental`" value=`"https://pkgs.dev.azure.com/dnceng/public/_packaging/dotnet-experimental/nuget/v3/index.json`" />`n  </packageSources>`n</configuration>`n"
                }
                foreach ($name in $files.Keys) {
                        [System.IO.File]::WriteAllText((Join-Path $work $name), $files[$name], $encoding)
                }
                $env:DOTNET_CLI_TELEMETRY_OPTOUT = "1"
                $env:DOTNET_NOLOGO = "1"
                $env:NUGET_PACKAGES = Join-Path $root "build\nuget"
                & $dotnet publish (Join-Path $work "resource.csproj") -c Release -o (Join-Path $work "out") -p:IlcLlvmTarget=wasm32-wasi -p:LinkerFlavor=lld "-p:WASI_SDK_PATH=$wasi" | Where-Object { $_ -match "error|warning" -and $_ -notmatch "Wasi SDK version|Woverride-module|warning generated" }
                if ($LASTEXITCODE -ne 0) {
                        Fail "$given didn't compile"
                }
                Place (Join-Path $work "out\resource.wasm")
        } finally {
                Remove-Item -LiteralPath $work -Recurse -Force -ErrorAction SilentlyContinue
                foreach ($name in @("DOTNET_CLI_TELEMETRY_OPTOUT", "DOTNET_NOLOGO", "NUGET_PACKAGES")) {
                        Remove-Item -LiteralPath "Env:$name" -ErrorAction SilentlyContinue
                }
        }
} elseif ($languages[0] -eq "Blood") {
        $blood = Blood
        $sdk = WasiSdk
        $work = Join-Path ([System.IO.Path]::GetTempPath()) ("blood-" + [System.Guid]::NewGuid().ToString("N"))
        try {
                foreach ($member in @("engine", "resource", "glue")) {
                        New-Item -ItemType Directory -Force -Path (Join-Path $work $member) | Out-Null
                }
                foreach ($name in @("scripthook.blood", "ext\natives\natives.blood")) {
                        Copy-Item -LiteralPath (Join-Path $root $name) -Destination (Join-Path $work "engine")
                }
                foreach ($each in $sources) {
                        $relative = $each.Substring($folder.Length).TrimStart("\")
                        $target = Join-Path (Join-Path $work "resource") $relative
                        New-Item -ItemType Directory -Force -Path (Split-Path -Parent $target) | Out-Null
                        Copy-Item -LiteralPath $each -Destination $target
                }
                $files = @{
                        "workspace.blood" = "Workspace { members: [`"engine`", `"resource`", `"glue`"] }`n"
                        "engine\package.blood" = "Package {`n        name: `"engine`"`n        ffi: Ffi {`n                symbols: [`"log`", `"now`", `"native`", `"native_text`", `"native_ref`", `"notify`", `"emit`", `"next_event`", `"export_call`", `"export_args`", `"export_return`", `"export_result`", `"keep`", `"kept`", `"input`", `"storage_get`", `"storage_set`", `"storage_remove`", `"storage_clear`", `"storage_count`", `"storage_key`", `"resource_name`", `"metadata`", `"global`", `"script_call`", `"script_hook`", `"script_hook_before`", `"script_unhook`", `"hook_args`", `"hook_return`", `"game_image`", `"memory_read`", `"memory_write`", `"memory_find`", `"function_call`", `"task_status`", `"task_result`", `"task_cancel`", `"task_free`"]`n                common: Link { ld_flags: [`"--allow-undefined`"] }`n        }`n}`n"
                        "resource\package.blood" = "Package {`n        name: `"resource`"`n        deps: [Dep { name: `"engine`", allow_ffi: true }]`n}`n"
                        "glue\package.blood" = "Package {`n        name: `"glue`"`n        deps: [Dep { name: `"engine`", allow_ffi: true }, Dep { name: `"resource`" }]`n        ffi: Ffi {`n                symbols: [`"__engine_*`"]`n                common: Link { ld_flags: [`"--allow-undefined`"] }`n        }`n}`n"
                        "glue\glue.blood" = "namespace glue`n`n@export(`"__engine_start`") pub fn engine_start() needs { engine.Host } {`n        engine.run_start<resource.State>() { => resource.start() }`n}`n`n@export(`"__engine_tick`") pub fn engine_tick(now: i64) needs { engine.Host } {`n        engine.run_tick<resource.State>(now) { mut s, e => resource.event(mut s, e) }`n}`n`n@export(`"__engine_export`") pub fn engine_export() needs { engine.Host } {`n        engine.run_export<resource.State>() { mut s, e => resource.event(mut s, e) }`n}`n`n@export(`"__engine_hook`") pub fn engine_hook(hook: i32) needs { engine.Host } {`n        engine.run_hook<resource.State>(hook) { mut s, e => resource.event(mut s, e) }`n}`n`n@export(`"__engine_stop`") pub fn engine_stop() needs { engine.Host } {`n        engine.run_stop<resource.State>() { mut s, e => resource.event(mut s, e) }`n}`n"
                }
                foreach ($name in $files.Keys) {
                        [System.IO.File]::WriteAllText((Join-Path $work $name), $files[$name], $encoding)
                }
                $env:BLOOD_WASM_LD = Tool (Join-Path $sdk "bin") "wasm-ld"
                $env:BLOOD_CC = Tool (Join-Path $sdk "bin") "clang"
                $env:BLOOD_OFFLINE = "1"
                $env:BLOOD_TOOLCHAIN_AUTO = "0"
                $env:NO_COLOR = "1"
                $built = Join-Path $work "module.wasm"
                Push-Location $work
                & $blood build glue --target wasm32-unknown-unknown --emit cdylib --symbols -o $built
                $status = $LASTEXITCODE
                Pop-Location
                if ($status -ne 0) {
                        Fail "$given didn't compile"
                }
                Place $built
        } finally {
                Remove-Item -LiteralPath $work -Recurse -Force -ErrorAction SilentlyContinue
                foreach ($name in @("BLOOD_WASM_LD", "BLOOD_CC", "BLOOD_OFFLINE", "BLOOD_TOOLCHAIN_AUTO", "NO_COLOR")) {
                        Remove-Item -LiteralPath "Env:$name" -ErrorAction SilentlyContinue
                }
        }
} else {
        $sdk = WasiSdk
        $compiler = Tool (Join-Path $sdk "bin") "clang++"
        $target = @("--target=wasm32-wasip1", "--sysroot=$(Join-Path $sdk 'share\wasi-sysroot')", "-fwasm-exceptions")
        $work = Join-Path ([System.IO.Path]::GetTempPath()) ("native-" + [System.Guid]::NewGuid().ToString("N"))
        try {
                New-Item -ItemType Directory -Force -Path $work | Out-Null
                $objects = @()
                $index = 0
                foreach ($each in $sources) {
                        $language = @(if ($each.EndsWith(".c")) { "-x", "c", "-std=c17" } else { "-std=c++23" })
                        $object = Join-Path $work ("{0}.o" -f $index++)
                        & $compiler @target -mllvm -wasm-use-legacy-eh=false -O2 -Wall -I $root -I $folder @language -c $each -o $object
                        if ($LASTEXITCODE -ne 0) {
                                Fail "$given didn't compile"
                        }
                        $objects += $object
                }
                & $compiler @target -mexec-model=reactor "-Wl,--export-memory" @objects -o $part -lunwind
                if ($LASTEXITCODE -ne 0) {
                        Remove-Item -LiteralPath $part -Force -ErrorAction SilentlyContinue
                        Fail "$given didn't link"
                }
                Place $part
        } finally {
                Remove-Item -LiteralPath $work -Recurse -Force -ErrorAction SilentlyContinue
        }
}
Write-Host ("built {0} ({1} KB)" -f $output, [int]((Get-Item -LiteralPath $output).Length / 1024))
exit 0

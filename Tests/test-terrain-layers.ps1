param([ValidateSet('Debug','Release')][string]$Configuration = 'Debug')
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$vs = & $vswhere -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual Studio C++ desktop tools were not found.' }
$msbuild = Join-Path $vs 'MSBuild/Current/Bin/MSBuild.exe'
$devcmd = Join-Path $vs 'VC/Auxiliary/Build/vcvars64.bat'
Push-Location $root
try {
    foreach ($project in @('Engine/Engine.vcxproj','Game/Game.vcxproj')) {
        & $msbuild $project /p:Configuration=$Configuration /p:Platform=x64 /m /v:minimal /nologo
        if ($LASTEXITCODE -ne 0) { throw "Build failed: $project" }
    }
    $testDir = Join-Path $root 'obj/TerrainLayersTests'
    New-Item -ItemType Directory -Force $testDir | Out-Null
    $compileArgs = @('/nologo','/std:c++20','/EHsc','/DNOMINMAX','/DWIN32_LEAN_AND_MEAN')
    $libraryDir = 'C:/vcpkg/installed/x64-windows/lib'
    if ($Configuration -eq 'Debug') { $compileArgs += @('/MDd','/D_DEBUG'); $libraryDir = 'C:/vcpkg/installed/x64-windows/debug/lib' }
    else { $compileArgs += @('/MD','/DNDEBUG') }
    foreach ($include in @('Engine/Editor/src','Engine/Core/src','Engine/vendor','Engine/vendor/glad/include','Engine/vendor/imgui')) {
        $compileArgs += '/I"' + (Join-Path $root $include) + '"'
    }
    $compileArgs += '/I"C:/vcpkg/installed/x64-windows/include"'
    $compileArgs += '"' + (Join-Path $root 'Tests/terrain_layers_tests.cpp') + '"'
    $compileArgs += '/Fo"' + (Join-Path $testDir 'terrain_layers_tests.obj') + '"'
    $executable = Join-Path $root "bin/x64/$Configuration/TerrainLayersTests.exe"
    $compileArgs += '/Fe"' + $executable + '"'
    Get-ChildItem (Join-Path $root "obj/Engine/x64/$Configuration") -Filter '*.obj' | Where-Object Name -ne 'main.obj' | ForEach-Object {
        $compileArgs += '"' + $_.FullName + '"'
    }
    $compileArgs += @('/link', ('/LIBPATH:"' + $libraryDir + '"'),'glfw3dll.lib','opengl32.lib')
    $response = Join-Path $testDir 'test.rsp'
    [System.IO.File]::WriteAllText($response, ($compileArgs -join ' '))
    $build = Join-Path $testDir 'build.cmd'
    [System.IO.File]::WriteAllLines($build, @('@echo off', ('call "' + $devcmd + '" >nul'), ('cl @"' + $response + '"')))
    & $env:ComSpec /c $build
    if ($LASTEXITCODE -ne 0) { throw 'Test compilation failed.' }
    & $executable $root
    if ($LASTEXITCODE -ne 0) { throw 'Terrain layer tests failed.' }
} finally { Pop-Location }

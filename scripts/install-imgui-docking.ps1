# The existing vendor/imgui gitlink has no .gitmodules entry. Use this installer
# on fresh checkouts until dependency tracking is repaired. Preserve imconfig.h.
$ErrorActionPreference = 'Stop'
$release = 'v1.92.5-docking'
$projectRoot = Split-Path $PSScriptRoot -Parent
$destination = Join-Path $projectRoot 'vendor/imgui'
$staging = Join-Path ([System.IO.Path]::GetTempPath()) ([guid]::NewGuid().ToString())
$files = @(
    'imgui.h', 'imgui_internal.h', 'imgui.cpp', 'imgui_draw.cpp',
    'imgui_tables.cpp', 'imgui_widgets.cpp', 'imgui_demo.cpp',
    'imstb_rectpack.h', 'imstb_textedit.h', 'imstb_truetype.h', 'LICENSE.txt',
    'backends/imgui_impl_glfw.h', 'backends/imgui_impl_glfw.cpp',
    'backends/imgui_impl_opengl3.h', 'backends/imgui_impl_opengl3.cpp',
    'backends/imgui_impl_opengl3_loader.h'
)
if (!(Test-Path -LiteralPath (Join-Path $destination 'imconfig.h'))) {
    $files += 'imconfig.h'
}
foreach ($file in $files) {
    $target = Join-Path $staging $file
    New-Item -ItemType Directory -Force -Path (Split-Path $target -Parent) | Out-Null
    Invoke-WebRequest -Uri "https://raw.githubusercontent.com/ocornut/imgui/$release/$file" -OutFile $target
}
# Only replace installed files after the entire matching release is downloaded.
foreach ($file in $files) {
    $target = Join-Path $destination $file
    New-Item -ItemType Directory -Force -Path (Split-Path $target -Parent) | Out-Null
    Copy-Item -LiteralPath (Join-Path $staging $file) -Destination $target -Force
}
Write-Output "Installed Dear ImGui $release. Download cache: $staging"

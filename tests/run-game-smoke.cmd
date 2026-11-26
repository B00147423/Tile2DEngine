@echo off
setlocal
cd /d "%~dp0.."
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /MDd /Zi /Isrc /Ivendor /Ivendor\glad\include /IC:\vcpkg\installed\x64-windows\include tests\GameSmoke.cpp /Fo:x64\Debug\GameSmoke.obj /Fd:x64\Debug\GameSmokeCompile.pdb /Fe:x64\Debug\GameSmoke.exe Tile2DEngine\x64\Debug\Game.obj Tile2DEngine\x64\Debug\SpriteRenderer.obj Tile2DEngine\x64\Debug\AssetManager.obj Tile2DEngine\x64\Debug\TextureData.obj Tile2DEngine\x64\Debug\SceneSerializer.obj Tile2DEngine\x64\Debug\camera.obj Tile2DEngine\x64\Debug\Shader.obj Tile2DEngine\x64\Debug\stb_impl.obj Tile2DEngine\x64\Debug\glad.obj /link /LIBPATH:C:\vcpkg\installed\x64-windows\lib glfw3dll.lib opengl32.lib
if errorlevel 1 exit /b 1
x64\Debug\GameSmoke.exe

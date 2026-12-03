@echo off
setlocal EnableExtensions
cd /d "%~dp0"
title ARENA DOS NUMEROS - compilar e jogar

set "EXE=%~dp0ARENA_DOS_NUMEROS.exe"
set "SLN=ARENA_DOS_NUMEROS.sln"
set "ALLEGRO_TARGETS=packages\Allegro.5.2.11.2\build\native\Allegro.targets"

echo ============================================================
echo    ARENA DOS NUMEROS - Duelo de Expressoes
echo ============================================================
echo.

rem --- 1) procura o MSBuild do Visual Studio (precisa do componente "Desenvolvimento para desktop com C++") ---
set "MSBUILD="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto :sem_vs
for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find MSBuild\**\Bin\MSBuild.exe`) do set "MSBUILD=%%I"
if not defined MSBUILD goto :sem_vs

echo Visual Studio encontrado.
echo.

rem --- 2) baixa o Allegro (pacotes NuGet) se ainda nao estiver na pasta "packages" ---
if exist "%ALLEGRO_TARGETS%" goto :compilar
echo Primeira vez: baixando o Allegro (precisa de internet)...
"%MSBUILD%" "%SLN%" -t:Restore -p:RestorePackagesConfig=true -p:Configuration=Release -p:Platform=x64 -nologo -v:minimal
if exist "%ALLEGRO_TARGETS%" goto :compilar

echo Tentando de outro jeito (baixando o nuget.exe)...
if not exist "nuget.exe" powershell -NoProfile -ExecutionPolicy Bypass -Command "[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12; Invoke-WebRequest 'https://dist.nuget.org/win-x86-commandline/latest/nuget.exe' -OutFile 'nuget.exe'"
if exist "nuget.exe" "nuget.exe" restore "%SLN%" -PackagesDirectory "packages"
if not exist "%ALLEGRO_TARGETS%" goto :sem_allegro

rem --- 3) compila (se nada mudou, termina rapidinho) ---
:compilar
echo.
echo Compilando o jogo (na primeira vez demora um pouco)...
"%MSBUILD%" "%SLN%" -p:Configuration=Release -p:Platform=x64 -m -nologo -v:minimal
if errorlevel 1 goto :erro_compilar
if not exist "%EXE%" goto :erro_compilar

rem --- 4) joga ---
:jogar
echo.
echo Abrindo o jogo... (esta janela mostra avisos, por exemplo se faltar alguma imagem ou som)
"%EXE%"
if errorlevel 1 goto :jogo_com_erro
exit /b 0

:jogo_com_erro
echo.
echo O jogo fechou com erro (codigo %ERRORLEVEL%).
echo Copie as mensagens que apareceram acima e mande para o Claude.
echo.
pause
exit /b 1

:sem_vs
rem sem Visual Studio, mas ja existe um .exe compilado: so joga
if exist "%EXE%" goto :jogar
echo NAO ACHEI O VISUAL STUDIO COM C++ INSTALADO.
echo.
echo Abra o "Visual Studio Installer", clique em Modificar e marque
echo "Desenvolvimento para desktop com C++". Depois de instalar, de dois cliques
echo neste JOGAR.bat de novo.
echo.
pause
exit /b 1

:sem_allegro
echo.
echo NAO CONSEGUI BAIXAR O ALLEGRO. Confira se o computador esta com internet e tente de novo.
echo Se continuar assim, abra o ARENA_DOS_NUMEROS.sln no Visual Studio, clique com o botao direito
echo na Solucao e escolha "Restaurar Pacotes NuGet".
echo.
pause
exit /b 1

:erro_compilar
echo.
echo DEU ERRO NA COMPILACAO. Copie as linhas acima que tem a palavra "error"
echo e mande para o Claude que ele corrige.
echo.
pause
exit /b 1

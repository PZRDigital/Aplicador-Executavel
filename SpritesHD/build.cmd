@echo off
rem Gera hdspr.dll, que o Aplicador embute (fonte\aplicador.rc). Depois recompile fonte\Aplicador.vcxproj.
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars32.bat" >nul
cd /d %~dp0
cl /nologo /c /TP /O2 /Oi /GS- /GR- /EHs-c- /Zl /arch:SSE2 /fp:fast /W3 hdspr.cpp || exit /b 1
link /nologo /DLL /NOENTRY /NODEFAULTLIB /BASE:0x10000000 /MERGE:.rdata=.text /MERGE:.data=.text /SECTION:.text,ERW hdspr.obj /OUT:hdspr.dll || exit /b 1
del hdspr.obj hdspr.lib hdspr.exp
echo BUILD_OK

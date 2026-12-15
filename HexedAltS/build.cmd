@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars32.bat" >nul
cd /d C:\Temp\blob
cl /nologo /c /TP /O1 /Oi- /GS- /Gy- /GR- /EHs-c- /Zl /Gd /W3 skillwnd.cpp || exit /b 1
link /nologo /DLL /NOENTRY /NODEFAULTLIB /BASE:0x10000000 /FIXED:NO /MERGE:.rdata=.text /MERGE:.data=.text /SECTION:.text,ERW /OPT:REF /MAP skillwnd.obj /OUT:skillwnd.dll || exit /b 1
echo BUILD_OK

#!/bin/bash
# Gera tudo do cliente de teste "Cliente - Novo hexed": dados -> bloco -> patch WARP -> hexed -> Aplicador -> instala.
# Uso: [EQUIP=0] ./publicar.sh [--dll]   (feche o jogo antes: o NexusRO.exe é substituído)
#   EQUIP=1 : Alt+Q (janela Personagem) pelo patch, sem a DLL (a DLL recompilada tem o gate FEAT_EQUIPWND)
set -e
EQUIP="${EQUIP-1}"; [ "$EQUIP" = 0 ] && EQUIP=""   # Alt+Q pelo patch por padrão; EQUIP=0 volta ao da DLL
AQUI="$(cd "$(dirname "$0")" && pwd)"
RAIZ="$AQUI/../.."                                  # NexusRO\
CLIENTE="$RAIZ/Cliente - Novo hexed"
APLIC="$AQUI/.."
WARPDIR="/mnt/d/Servidor Ragnarok/Sistemas/WARP E HEXED CUSTOM"
TMP=/tmp/claude-1001/s/828934942382/scratchpad
mkdir -p "$TMP"

# imagens e dados da Pokedex (antes do GRF ser montado no passo --dll)
if [ "$1" == "--dll" ] || [ ! -f "$AQUI/pdxdados.h" ]; then python3 "$AQUI/gerar_pdx.py" "$APLIC/CharSelectPanorama/dist/charselect" "$AQUI/pdxdados.h" "$APLIC/CharSelectPanorama/dist/hexed_extra"; fi
python3 "$AQUI/gerar_quests.py" "$APLIC/CharSelectPanorama/dist/charselect" "$APLIC/CharSelectPanorama/dist/hexed_extra" "$APLIC/CharSelectPanorama/dist/hexed_data"
# 0. (opcional, --dll) mudou a DLL ou as imagens: recompila a DLL, regenera o skin/GRF e recompila o Aplicador
if [ "$1" == "--dll" ]; then
	( cd "$APLIC/CharSelectPanorama" && SAIDA=$(powershell.exe -ExecutionPolicy Bypass -File testar.ps1 compilar 2>&1 || true); echo "$SAIDA" | grep -E " error |Falha" && { echo "ERRO: compilacao da DLL falhou"; exit 1; }; echo "$SAIDA" | tail -1 )
	( cd "$APLIC/CharSelectPanorama/tools" && python3 substituicoes.py "$(cd "$CLIENTE" && pwd)" | tail -1 )
	( cd "$APLIC/fonte" && powershell.exe -Command "& 'C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe' 'Aplicador.vcxproj' /p:Configuration=Release /p:Platform=Win32 /m /v:minimal /nologo" 2>&1 | tail -1 )
fi

# 1. dados das abas + compilação do bloco (build.cmd usa C:\Temp\blob)
python3 "$AQUI/gerar_dados.py" "$APLIC/CharSelectPanorama/dist/charselect/habilidades.txt" "$AQUI/dados.h"
mkdir -p /mnt/c/Temp/blob
cp "$AQUI"/*.cpp "$AQUI"/*.h "$AQUI/build.cmd" /mnt/c/Temp/blob/
SAIDA=$(cmd.exe /c 'C:\Temp\blob\build.cmd' 2>&1 | iconv -f cp850 -t utf-8 -c)
echo "$SAIDA" | grep -a -E "error" | head -10
echo "$SAIDA" | grep -a -q BUILD_OK || { echo "ERRO: build do bloco"; exit 1; }
python3 "$AQUI/gerar_patch.py" /mnt/c/Temp/blob/skillwnd.dll "$WARPDIR/WARP 2025 - Peuzera CUSTOM/Scripts/Patches/NexusWindowsHexed.qjs" ${EQUIP:+--equip}

# 2. WARP (perfil de Produção, copiado sem acento)
cp "$WARPDIR"/NexusRO\ -\ Produ*.yml "$TMP/producao.yml"
( cd "$WARPDIR/WARP 2025 - Peuzera CUSTOM/win32" && ./WARP_console.exe -using "$(wslpath -w "$TMP/producao.yml")" \
  -from 'D:\Servidor Ragnarok\Sistemas\WARP E HEXED CUSTOM\2025-06-04_Ragexe_1748494356_clientinfo.xml\2025-06-04_Ragexe_1748494356_clientinfo.xml.exe' \
  -to "$(wslpath -w "$TMP/hexed_pub.exe")" -language 'Portuguese (BR)' 2>&1 | tail -1 )

# 3. dados da interface para o Aplicador, que os insere na nexus_custom.grf do cliente (aplicador.ini, [grf])
( cd "$APLIC/CharSelectPanorama" && python3 tools/criar_grf.py dist/charselect dist/char.grf | tail -1 )
cp "$APLIC/CharSelectPanorama/dist/char.grf" "$APLIC/char.grf"
cp "$APLIC/CharSelectPanorama/dist/nexus_hexed.grf" "$APLIC/nexus_hexed.grf"

# 4. Aplicador (sem Guardião; sem "habilidades": o Alt+S vem do patch)
taskkill.exe /F /IM NexusRO.exe >/dev/null 2>&1 || true
sleep 2
if [ -n "$EQUIP" ]; then PADRAO="login,selecao,criacao,chave,combate,fade,status,item,menu,lgp"; else PADRAO="login,selecao,criacao,chave,combate,fade,status,item,equip,menu,quests,lgp"; fi  # EQUIP=1: o Alt+Q vem do patch
ALT="${ALTERACOES:-$PADRAO}"
( cd "$APLIC" && ./"Aplicador NexusRO.exe" "$(wslpath -w "$TMP/hexed_pub.exe")" "/alteracoes=$ALT" )
D=$(ls -t "$APLIC/Aplicados" | head -1)
cp "$APLIC/Aplicados/$D/NexusRO.exe" "$CLIENTE/NexusRO.exe"
echo "OK: cliente de teste atualizado ($(ls -la "$CLIENTE/NexusRO.exe" | awk '{print $6,$7,$8}'))"

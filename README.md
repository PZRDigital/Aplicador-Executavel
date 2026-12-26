# Aplicador-Executavel

**Aplicador NexusRO**: aplica a interface NexusRO (login, seleção e criação de personagem, barra de status,
janelas de item, equipamentos, inventário e habilidades, transição rápida) num `NexusRO.exe` gerado pelo WARP.

## Uso
1. Abra `Aplicador NexusRO.exe`.
2. Escolha o executável gerado pelo WARP (ou arraste para a janela).
3. Marque as alterações desejadas e clique em **APLICAR INTERFACE**.
4. Copie o `NexusRO.exe` de `Aplicados\<data e hora>\` para a pasta do cliente. Os dados da interface são inseridos direto na `nexus_custom.grf` do cliente (feche o jogo antes).

Detalhes, opções e uso pela linha de comando: [LEIA-ME.txt](LEIA-ME.txt).

## Arquivos
- `Aplicador NexusRO.exe` — o aplicador já compilado (a interface vai embutida nele).
- `char.grf` e `nexus_hexed.grf` — dados da interface (mapa 3D, imagens, fontes, tabelas); o aplicador os insere na `nexus_custom.grf`.
- `fonte/` — código do aplicador (Visual Studio 2022, Win32).

## Compilar
- `fonte/` — o aplicador. O `fonte/aplicador.rc` embute a interface compilada
  (`CharSelectPanorama\bin\Release\d3d9.dll`), as fontes de `CharSelectPanorama\dist\charselect\`, o logo (`fonte/logo.png`) e o fundo da janela (`fonte/fundo.jpg`).
- `SpritesHD/` — correção dos sprites HD, incluída em todo executável gerado. Mudou `hdspr.cpp`? Rode `SpritesHD\build.cmd` e recompile o aplicador.
- `CharSelectPanorama/` — o projeto da interface (C++ em `src/`, ferramentas Python em `tools/`, dados em `dist/charselect/`).
  `base/Codex_warp.exe` é o executável do WARP sem a interface; troque-o ao refazer o diff.

Para gerar tudo de uma vez (interface, `char.grf`, cliente e o próprio aplicador), no WSL:

```
cd CharSelectPanorama
tools/publicar.sh
```

Requer Visual Studio 2022 (MSBuild, Win32), Python 3 com Pillow, numpy e PyYAML, e a estrutura de pastas do NexusRO:
`NexusRO\Aplicador de Executavel\` (este repositório), `NexusRO\Cliente 2025\` e `NexusRO\Emulador\`
(usados para ler as GRFs do cliente e a db do rAthena). Para compilar só o aplicador, use `fonte/Aplicador.vcxproj`
em Release | Win32 depois de compilar a interface (`CharSelectPanorama.vcxproj`).

"""Tira do skin da DLL as imagens que devem vir direto do GRF (via DATA.INI, sem DLL) e as grava numa GRF
com os caminhos originais do cliente.

Uso: python3 skin_para_grf.py <pasta skin (dist/charselect/skin)> <saida .grf>
  - le skin\\lista.txt (nome_hash=caminho), separa as entradas de FILTROS abaixo, grava a GRF e remove
    essas entradas do skin e da lista (a DLL deixa de servi-las).
  - Hoje: Alt+S (skill_upbar_*, skill_botbar_*, skill_up_*).
"""
import os, struct, sys, zlib

FILTROS = ('basic_interface\\skill_', 'codex\\habilidades_bg', 'codex\\sk_', 'codex\\fechar', 'codex\\inventario_bg', 'codex\\inv_',
           'codex\\personagem_', 'codex\\equipamento_bg', 'codex\\slot', 'codex\\visual', 'codex\\titulos', 'codex\\dano', 'codex\\mais', 'codex\\caixa',
           'codex\\armazem_bg', 'codex\\st_', 'codex\\carrinho_bg', 'codex\\pesquisa_bg')


def main():
    skin, dst = sys.argv[1], sys.argv[2]
    lista = os.path.join(skin, 'lista.txt')
    linhas = [l.rstrip('\n') for l in open(lista, encoding='utf-8') if l.strip()]
    ficam, vao = [], []
    for l in linhas:
        nome, cam = l.split('=', 1)
        (vao if any(f in cam.lower() for f in FILTROS) else ficam).append((nome, cam))
    body = bytearray(); table = bytearray()
    entradas = [( cam, os.path.join(skin, nome) ) for nome, cam in vao]
    # extras gerados por HexedAltS/gerar_pdx.py (dist/hexed_extra): vão em data\\texture\\<유저인터페이스>\\codex\\<relativo>
    extras = os.path.join(skin, '..', '..', 'hexed_extra')
    prefixo = 'data\\texture\\\uc720\uc800\uc778\ud130\ud398\uc774\uc2a4\\codex\\'
    if os.path.isdir(extras):
        for raiz, _, nomes in os.walk(extras):
            for n in sorted(nomes):
                rel = os.path.relpath(os.path.join(raiz, n), extras).replace('/', '\\')
                entradas.append(( prefixo + rel, os.path.join(raiz, n) ))
    dados = os.path.join(skin, '..', '..', 'hexed_data')   # arquivos soltos: data\\<relativo> (ex.: data\\codex\\quests.txt)
    if os.path.isdir(dados):
        for raiz, _, nomes in os.walk(dados):
            for n in sorted(nomes):
                rel = os.path.relpath(os.path.join(raiz, n), dados).replace('/', '\\')
                entradas.append(( 'data\\' + rel, os.path.join(raiz, n) ))
    for cam, arq in entradas:
        raw = open(arq, 'rb').read()
        comp = zlib.compress(raw, 9)
        table += cam.encode('cp949') + b'\0' + struct.pack('<IIIBI', len(comp), len(comp), len(raw), 1, len(body))
        body += comp
    tc = zlib.compress(bytes(table), 9)
    hdr = b'Master of Magic\0' + bytes(range(1, 15)) + struct.pack('<IIII', len(body), 0, len(entradas) + 7, 0x200)
    with open(dst, 'wb') as f:
        f.write(hdr); f.write(body); f.write(struct.pack('<II', len(tc), len(table))); f.write(tc)
    for nome, _ in vao:
        arq = os.path.join(skin, nome)
        if os.path.exists(arq): os.remove(arq)
    open(lista, 'w', encoding='utf-8').write('\n'.join('%s=%s' % x for x in ficam) + '\n')
    print('%s: %d imagens (%d do skin da DLL, %d extras; restam %d)' % (dst, len(entradas), len(vao), len(entradas) - len(vao), len(ficam)))


if __name__ == '__main__':
    main()

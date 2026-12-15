#!/usr/bin/env python3
"""Gera o manifesto dos arquivos do jogo para o Guardião (conferido pelo map-server).

Uso:
    python guardiao_manifesto.py <pasta do cliente> <executavel> <saida.txt>
    ex.: python guardiao_manifesto.py "D:\\Cliente" NexusRO.exe "D:\\Emulador\\conf\\import\\guardiao_arquivos.txt"

Rode DEPOIS de gerar o NexusRO.exe e a char.grf finais (o hash do executável muda a cada versão).
O que entra no manifesto é o mesmo que o cliente relata (guardiao.cpp):
  - na raiz: arquivos .grf .dll .asi .exe .ocx .sys .m3d .ini .epi (o executável vira "@exe");
  - tudo em data\\ e system\\ (recursivo).
Arquivos fora disso (savedata, capturas de tela, .bat...) não são conferidos.

Regra do hash (GARQ1, igual à do cliente):
  H = SHA-256( "GARQ1" || tamanho (uint64 LE) || conteúdo ), conteúdo =
    arquivo comum até 64 MiB: inteiro; maior: 16 janelas de 64 KiB em ((tam-65536)*k)//15, k = 0..15;
    GRF (cabeçalho "Master of Magic") até 192 MiB: inteiro; maior: cabeçalho (46 B) + tabela de arquivos
    (8 B de tamanhos + bloco comprimido) + as 16 janelas.
Nomes: caminho relativo, "/" como separador, A-Z em minúsculas, UTF-8; mais de 200 bytes vira "#" + 32 hex do
SHA-256 do nome.

Edite o arquivo gerado à mão para liberar coisas:
  P <prefixo>   aceita qualquer arquivo sob o prefixo (ex.: P data/custom/)
  X <nome>      aceita o arquivo com qualquer conteúdo e sem exigir que exista
"""
import hashlib
import os
import struct
import sys

LIMITE_COMUM = 64 << 20
LIMITE_GRF = 192 << 20
JANELA = 65536
EXTENSOES = {'.grf', '.dll', '.asi', '.exe', '.ocx', '.sys', '.m3d', '.ini', '.epi'}


def soma_trecho(f, h, off, n):
    f.seek(off)
    while n > 0:
        dado = f.read(min(n, 1 << 20))
        if len(dado) == 0:
            raise OSError('leitura curta')
        h.update(dado)
        n -= len(dado)


def hash_arquivo(caminho, eh_grf):
    size = os.path.getsize(caminho)
    h = hashlib.sha256()
    h.update(b'GARQ1')
    h.update(struct.pack('<Q', size))
    with open(caminho, 'rb') as f:
        cab = f.read(46) if (eh_grf and size >= 54) else b''
        grf = len(cab) == 46 and cab[:15] == b'Master of Magic'
        if size <= (LIMITE_GRF if grf else LIMITE_COMUM):
            soma_trecho(f, h, 0, size)
        else:
            if grf:
                h.update(cab)
                pos = 46 + struct.unpack_from('<I', cab, 30)[0]
                if pos + 8 <= size:
                    f.seek(pos)
                    tab = f.read(8)
                    h.update(tab)
                    comp = struct.unpack_from('<I', tab, 0)[0]
                    resto = size - pos - 8
                    soma_trecho(f, h, pos + 8, min(comp, resto))
            for k in range(16):
                soma_trecho(f, h, ((size - JANELA) * k) // 15, JANELA)
    return h.hexdigest()


def nome_manifesto(rel):
    n = rel.replace('\\', '/')
    n = ''.join(chr(ord(c) + 32) if 'A' <= c <= 'Z' else c for c in n)
    if len(n.encode('utf-8')) > 200:
        n = '#' + hashlib.sha256(n.encode('utf-8')).hexdigest()[:32]
    return n


def listar_pasta(raiz, rel):
    saida = []
    base = os.path.join(raiz, rel)
    for dirpath, _dirs, arquivos in os.walk(base):
        for nome in arquivos:
            saida.append(os.path.relpath(os.path.join(dirpath, nome), raiz))
    return saida


def main():
    if len(sys.argv) != 4:
        print(__doc__)
        return 1
    raiz, exe, saida = sys.argv[1], sys.argv[2], sys.argv[3]
    if not os.path.isfile(os.path.join(raiz, exe)):
        print('executavel nao encontrado: %s' % os.path.join(raiz, exe))
        return 1
    rels = []
    for nome in os.listdir(raiz):
        if os.path.isfile(os.path.join(raiz, nome)) and os.path.splitext(nome)[1].lower() in EXTENSOES:
            rels.append(nome)
    for pasta in os.listdir(raiz):  # "data" e "System" em qualquer caixa
        if os.path.isdir(os.path.join(raiz, pasta)) and pasta.lower() in ('data', 'system'):
            rels += listar_pasta(raiz, pasta)
    linhas = []
    for rel in rels:
        nome = '@exe' if rel.lower() == exe.lower() else nome_manifesto(rel)
        linhas.append((nome, hash_arquivo(os.path.join(raiz, rel), rel.lower().endswith('.grf'))))
        print('  %s' % nome, file=sys.stderr)
    linhas.sort()
    with open(saida, 'w', encoding='utf-8', newline='\n') as f:
        f.write('# Manifesto do Guardiao: %d arquivos de "%s" (executavel: %s)\n' % (len(linhas), raiz, exe))
        f.write('# Gerado por tools/guardiao_manifesto.py. H <hash> <nome> | P <prefixo> | X <nome>\n')
        for nome, h in linhas:
            f.write('H %s %s\n' % (h, nome))
    print('%d arquivos -> %s' % (len(linhas), saida))
    return 0


if __name__ == '__main__':
    sys.exit(main())

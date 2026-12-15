#!/usr/bin/env python3
"""Grava no guardiao.dll a referência dos sprites das classes e do cursor (como o gepard.grf do Gepard).

Uso:
    python guardiao_sprites.py <pasta do cliente ORIGINAL> <guardiao.dll>   (grava no próprio DLL)

Escopo: tudo em data\\sprite\\인간족\\몸통\\ (corpos das classes, .spr/.act/.imf) e o cursor do mouse
(data\\sprite\\cursors.spr/.act). O hash é do conteúdo que o jogo enxerga: pasta data\\ primeiro e,
depois, as GRFs na ordem do DATA.INI. O DLL confere de novo a cada 10 minutos (ocorrência 12 se algo mudou).
Entrada que o DLL não consegue ler (criptografada/LZMA) é gravada com hash zerado (só o nome é conferido).
Rode DEPOIS de gravar a chave (guardiao_chave.py) e regenere o manifesto (o hash do DLL muda).
"""
import hashlib, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import grf

PREFIXOS = ['data\\sprite\\인간족\\몸통\\']
EXATOS = ['data\\sprite\\cursors.spr', 'data\\sprite\\cursors.act']
MAX = 4096

def fnv(nome):
    h = 1469598103934665603
    for c in nome:
        if c == 0x2F: c = 0x5C
        elif 0x41 <= c <= 0x5A: c += 32
        h ^= c
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return h

def alvo(k):
    t = k.decode('cp949', 'replace')
    return any(t.startswith(p) for p in PREFIXOS) or t in EXATOS

def main():
    if len(sys.argv) != 3:
        print(__doc__); return 1
    cli, dll = sys.argv[1], sys.argv[2]
    v = grf.Vfs(cli)
    nomes = {}
    for g in v.grfs:
        for k in g.entries:
            if alvo(k): nomes[k] = None
    for raiz, _d, arqs in os.walk(os.path.join(cli, 'data')):
        for a in arqs:
            rel = os.path.relpath(os.path.join(raiz, a), cli).replace('/', '\\')
            try:
                k = grf.Vfs.key(rel)
            except UnicodeEncodeError:
                continue
            if alvo(k): nomes[k] = None
    for k in EXATOS:
        nomes.setdefault(grf.Vfs.key(k), None)
    ref = []
    ilegiveis = 0
    for k in sorted(nomes):
        local = os.path.join(cli, k.decode('cp949').replace('\\', os.sep))
        h = b'\0' * 16
        try:
            if os.path.isfile(local):
                h = hashlib.sha256(open(local, 'rb').read()).digest()[:16]
            else:
                for g in v.grfs:
                    if k in g.entries:
                        cl, cla, rl, fl, of, _n = g.entries[k]
                        if fl & 6: raise ValueError('criptografado')
                        g.f.seek(of + 46)
                        dados = g.f.read(cla)
                        h = hashlib.sha256(zlib.decompress(dados[:cl])).digest()[:16]  # só zlib: é o que o DLL lê
                        break
        except Exception:
            h = b'\0' * 16
        if h == b'\0' * 16: ilegiveis += 1
        ref.append((fnv(k), h))
    if len(ref) > MAX:
        print('referência grande demais: %d > %d' % (len(ref), MAX)); return 1
    d = bytearray(open(dll, 'rb').read())
    m = d.find(b'CODEX_SPRT01')
    if m < 0 or d.find(b'CODEX_SPRT01', m + 1) >= 0:
        print('marcador CODEX_SPRT01 ausente ou duplicado no DLL'); return 1
    blob = struct.pack('<I', len(ref)) + b''.join(struct.pack('<Q', n) + h for n, h in ref)
    d[m + 12:m + 12 + len(blob)] = blob
    open(dll, 'wb').write(d)
    print('%d arquivos de referência (%d ilegíveis) gravados em %s' % (len(ref), ilegiveis, dll))
    return 0

if __name__ == '__main__':
    sys.exit(main())

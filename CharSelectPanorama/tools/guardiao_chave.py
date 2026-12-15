#!/usr/bin/env python3
"""Grava a chave do Guardião no guardiao.dll (marcador CODEX_GUARD1 + 32 bytes, mascarada).

Uso:
    python guardiao_chave.py <guardiao.dll sem chave> <saida guardiao.dll> [chave 64 hex | arquivo]
    sem o 3o argumento usa tools/guardiao_chave.txt; "--gerar" cria uma chave nova e imprime a linha do conf.
A mesma chave tem de estar em conf/import/guardiao.conf do emulador ("chave: ...").
Depois de gravar, regenere o manifesto (guardiao_manifesto.py): o hash do guardiao.dll muda.
"""
import hashlib, os, secrets, sys

def main():
    if len(sys.argv) < 3:
        print(__doc__); return 1
    src, dst = sys.argv[1], sys.argv[2]
    arg = sys.argv[3] if len(sys.argv) > 3 else os.path.join(os.path.dirname(os.path.abspath(__file__)), 'guardiao_chave.txt')
    if arg == '--gerar':
        hexa = secrets.token_hex(32)
        open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'guardiao_chave.txt'), 'w').write(hexa + '\n')
        print('chave: ' + hexa)
    elif os.path.isfile(arg):
        hexa = open(arg).read().strip()
    else:
        hexa = arg.strip()
    chave = bytes.fromhex(hexa)
    if len(chave) != 32:
        print('a chave precisa ter 64 caracteres hexadecimais'); return 1
    d = bytearray(open(src, 'rb').read())
    marca = d.find(b'CODEX_GUARD1')
    if marca < 0 or d.find(b'CODEX_GUARD1', marca + 1) >= 0:
        print('marcador CODEX_GUARD1 ausente ou duplicado no DLL'); return 1
    mascara = hashlib.sha256(b'GUARD-MASK-v1' + b'CODEX_GUARD1').digest()
    d[marca + 12:marca + 44] = bytes(a ^ b for a, b in zip(chave, mascara))
    open(dst, 'wb').write(d)
    print('chave gravada em %s' % dst)
    return 0

if __name__ == '__main__':
    sys.exit(main())

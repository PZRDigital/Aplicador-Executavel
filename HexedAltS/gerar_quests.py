"""Missões (Alt+U) para o exe: imagens do Zero em BMP (cor-chave magenta) e quests.txt em cp1252.

Uso: python3 gerar_quests.py <dist/charselect> <pasta extras (hexed_extra)> <pasta dados (hexed_data)>
  - extras/quest/<nome>.bmp  <- img/zero/quest/<nome>.png  (vai para data\\texture\\<유저인터페이스>\\codex\\quest\\)
  - dados/codex/quests.txt   <- quests.txt (UTF-8 -> cp1252, a fonte do cliente; vai para data\\codex\\quests.txt)
"""
import os, sys
from PIL import Image

MAG = (255, 0, 255)


def chave(im):
    im = im.convert('RGBA')
    out = Image.new('RGB', im.size, MAG)
    px, po = im.load(), out.load()
    for y in range(im.height):
        for x in range(im.width):
            r, g, b, a = px[x, y]
            if a >= 128:
                if (r, g, b) == MAG: g = 1
                po[x, y] = (r, g, b)
    return out


def main():
    src, extra, dados = sys.argv[1:4]
    qd = os.path.join(extra, 'quest'); os.makedirs(qd, exist_ok=True)
    n = 0
    for f in sorted(os.listdir(os.path.join(src, 'img', 'zero', 'quest'))):
        if f.endswith('.png'):
            chave(Image.open(os.path.join(src, 'img', 'zero', 'quest', f))).save(os.path.join(qd, f[:-4] + '.bmp')); n += 1
    os.makedirs(os.path.join(dados, 'codex'), exist_ok=True)
    txt = open(os.path.join(src, 'quests.txt'), encoding='utf-8').read()
    open(os.path.join(dados, 'codex', 'quests.txt'), 'wb').write(txt.encode('cp1252', errors='replace'))
    print('quests: %d imagens, %d bytes de texto' % (n, len(txt)))


if __name__ == '__main__':
    main()

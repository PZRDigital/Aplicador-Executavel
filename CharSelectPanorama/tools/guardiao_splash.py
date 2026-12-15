"""Gera a splash do Guardião (350x306, mesmo tamanho da do LionShield) em dist/charselect/guardiao/splash.png
(vai para a char.grf; o cliente lê na abertura).

Uso: python3 tools/guardiao_splash.py [imagem de origem]
Padrão: tools/guardiao/Guardiao_original.webp (logo quadrada sobre fundo preto).
A imagem é aparada em cima/embaixo (só fundo preto) para a proporção 350:306 e reduzida.
"""
import os, sys
from PIL import Image

AQUI = os.path.dirname(os.path.abspath(__file__))
L, A = 350, 306

def main():
    origem = sys.argv[1] if len(sys.argv) > 1 else os.path.join(AQUI, 'guardiao', 'Guardiao_original.webp')
    im = Image.open(origem).convert('RGB')
    w, h = im.size
    alvo = round(w * A / L)          # altura com a proporção da splash
    corte = h - alvo
    topo = round(corte * 0.25)       # o emblema começa mais perto do topo que o texto do fim
    im = im.crop((0, topo, w, topo + alvo)).resize((L, A), Image.LANCZOS)
    pasta = os.path.join(AQUI, '..', 'dist', 'charselect', 'guardiao')
    os.makedirs(pasta, exist_ok=True)
    png = os.path.join(pasta, 'splash.png')
    im.save(png, optimize=True)
    print('splash: %s (%d bytes)' % (os.path.normpath(png), os.path.getsize(png)))

if __name__ == '__main__':
    main()

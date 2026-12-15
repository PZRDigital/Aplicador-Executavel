"""Dados e imagens da Pokédex (Alt+J) para o bloco gravado no exe.

Uso: python3 gerar_pdx.py <CharSelectPanorama/dist/charselect> <saida pdxdados.h> <pasta extras (dist/hexed_extra)>
  - pokedex.bmp: img/pokedex.png (575x490) com o alfa virando magenta (cor-chave do cliente)
  - pet/<classe>_<quadro>.bmp: quadros das tiras img/pet/anim/<classe>.png, já na escala usada na tela (até 2x, cabendo)
  - transp48.bmp: botão de fechar invisível (48x48 magenta)
  - pdxdados.h: PETS (classe, quadros, ms, largura, altura já escaladas), ELE_ATTR e ELE_PET (elementos.txt)
O skin_para_grf.py empacota <pasta extras> no nexus_hexed.grf, em data\\texture\\<유저인터페이스>\\codex\\.
"""
import os, re, sys
from PIL import Image

AREA_W, AREA_H = 208 - 16, 206 - 34  # tela do pet menos as margens (ui.cpp: PDX_SCR_*)
MAG = (255, 0, 255)


def chave(im):
    """RGBA -> RGB com magenta onde o alfa é baixo"""
    im = im.convert('RGBA')
    bg = Image.new('RGB', im.size, MAG)
    px = im.load(); out = bg.load()
    for y in range(im.height):
        for x in range(im.width):
            r, g, b, a = px[x, y]
            if a >= 128:
                if (r, g, b) == MAG: g = 1  # não confundir com a cor-chave
                out[x, y] = (r, g, b)
    return bg


def main():
    src, hdr, extra = sys.argv[1], sys.argv[2], sys.argv[3]
    os.makedirs(os.path.join(extra, 'pet'), exist_ok=True)
    chave(Image.open(os.path.join(src, 'img', 'pokedex.png'))).save(os.path.join(extra, 'pokedex.bmp'))
    Image.new('RGB', (48, 48), MAG).save(os.path.join(extra, 'transp48.bmp'))
    Image.new('RGB', (48, 48), MAG).save(os.path.join(extra, 'transp26.bmp'))
    Image.new('RGB', (48, 48), MAG).save(os.path.join(extra, 'transp18.bmp'))
    pets = []
    for l in open(os.path.join(src, 'pets_anim.txt'), encoding='utf-8'):
        l = l.strip()
        if not l or l[0] == ';' or '=' not in l: continue
        job, v = l.split('=', 1)
        frames, w, h, ms = [int(x) for x in v.split(',')]
        png = os.path.join(src, 'img', 'pet', 'anim', job + '.png')
        if not os.path.exists(png): continue
        strip = Image.open(png).convert('RGBA')
        k = min(2.0, AREA_W / w, AREA_H / h)
        sw, sh = max(1, int(round(w * k))), max(1, int(round(h * k)))
        for f in range(frames):
            fr = strip.crop((f * w, 0, (f + 1) * w, h)).resize((sw, sh), Image.NEAREST)
            chave(fr).save(os.path.join(extra, 'pet', '%s_%d.bmp' % (job, f)))
        pets.append((int(job), frames, ms, sw, sh))
    pets.sort()
    # elementos.txt: attrN=atacante:v0..v9 (dano % por elemento do alvo, nível N) e id=elemento,nível (monstro/pet)
    attr = [[[100] * 10 for _ in range(10)] for _ in range(4)]
    petele = {}
    ids = {p[0] for p in pets}
    for l in open(os.path.join(src, 'elementos.txt'), encoding='utf-8'):
        l = l.strip()
        if not l or l[0] == ';': continue
        m = re.match(r'attr(\d+)=(\d+):([\d,]+)$', l)
        if m:
            lv, atk, vals = int(m.group(1)), int(m.group(2)), [int(x) for x in m.group(3).split(',')]
            if 1 <= lv <= 4 and 0 <= atk < 10 and len(vals) == 10: attr[lv - 1][atk] = vals
            continue
        m = re.match(r'(\d+)=(\d+),(\d+)$', l)
        if m and int(m.group(1)) in ids: petele[int(m.group(1))] = (int(m.group(2)), int(m.group(3)))
    out = ['// gerado por gerar_pdx.py: nao editar',
           'struct PetAnimInfo { unsigned short job; unsigned char frames; unsigned char pad; unsigned short ms, w, h; };',
           'static const PetAnimInfo PETS[] = {']
    out.append(',\n'.join('{%d,%d,0,%d,%d,%d}' % (j, f, ms, w, h) for j, f, ms, w, h in pets) + ',\n{0,0,0,0,0,0}};')
    out.append('static const unsigned char ELE_ATTR[4][10][10] = {')
    out.append(',\n'.join('{' + ','.join('{' + ','.join(str(min(255, v)) for v in row) + '}' for row in lv) + '}' for lv in attr) + '};')
    out.append('// valores acima de 255 nao ha na tabela; ELE_PET: classe, elemento, nivel')
    out.append('struct PetEle { unsigned short job; unsigned char ele, lv; };')
    out.append('static const PetEle ELE_PET[] = {' + ','.join('{%d,%d,%d}' % (j, e, l) for j, (e, l) in sorted(petele.items())) + ',{0,0,0}};')
    open(hdr, 'w', encoding='utf-8').write('\n'.join(out) + '\n')
    mx = max(v for lv in attr for row in lv for v in row)
    print('pets: %d, quadros BMP: %d, elementos de pets: %d, maior dano na tabela: %d' % (len(pets), sum(p[1] for p in pets), len(petele), mx))


if __name__ == '__main__':
    main()

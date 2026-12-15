"""Gera dados.h (tabelas de classe para os nomes das abas do Alt+S) a partir de CharSelectPanorama/dist/charselect/habilidades.txt.
JOBS: pares (classe, classe anterior) terminados em 0xFFFF; TREE: (classe, n, habilidades...) terminado em 0xFFFF."""
import sys
src = sys.argv[1]; dst = sys.argv[2]
jobs, tree = [], []
for l in open(src, encoding='utf-8'):
    l = l.rstrip('\n')
    if len(l) < 3 or '=' not in l: continue
    k, v = l[2:].split('=', 1)
    if l[0] == 'J': jobs.append((int(k), int(v)))
    elif l[0] == 'T' and v:
        ids = [int(p.split(':')[1]) for p in v.split(',') if ':' in p]
        tree.append((int(k), ids))
out = ['// gerado por gerar_dados.py: nao editar', 'static const unsigned short JOBS[] = {']
out.append(','.join('%d,%d' % j for j in jobs) + ',0xFFFF};')
out.append('static const unsigned short TREE[] = {')
parts = []
for j, ids in tree:
    parts.append('%d,%d,' % (j, len(ids)) + ','.join(str(i) for i in ids))
out.append(',\n'.join(parts) + ',0xFFFF};')
open(dst, 'w', encoding='utf-8').write('\n'.join(out) + '\n')
print('JOBS: %d pares; TREE: %d classes, %d habilidades' % (len(jobs), len(tree), sum(len(i) for _, i in tree)))

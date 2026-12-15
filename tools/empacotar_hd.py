#!/usr/bin/env python3
"""Empacota todos os pacotes HD de tools/hd/<slug>/ em src/hd/*.h (incluídos por src/hd.c).

Uso: python tools/empacotar_hd.py
- Cada bicho HD fica em tools/hd/<slug>/manifest.json + PNGs otimizados (inclui Shih Tzu, Jinbe e os demais).
- Fones compartilhados ficam em tools/hd/_fones/ (frente, lado, costas), evitando duplicar bytes.
- Quadros que usam o mesmo PNG com micro-transformação (sx, sy, rot, dy, dy_base) compartilham o mesmo array!
- O build.ps1 não roda Python: src/hd/*.h vai commitado (marcado como gerado em .gitattributes).
"""
import json
import re
import sys
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
DIR_HD = RAIZ / 'tools' / 'hd'
DIR_SAIDA = RAIZ / 'src' / 'hd'

POSES = [
    'PARADO', 'ANDAR', 'SENTADO', 'DORMINDO', 'PEGO', 'CAINDO', 'POUSO', 'PULO',
    'ACENO', 'TRABALHANDO', 'ESCALANDO', 'CHUTANDO', 'OUVINDO', 'PEGANDO',
    'LEVANTANDO', 'SAQUE', 'ARREMESSO', 'RAIO', 'LUTA', 'CAPA',
    'CAMA', 'ALMOCO', 'CARTA', 'SOCO', 'ESPREGUICAR', 'COSTAS',  # só HD: HD_CAMA... em src/hd.h
]


def formatar_bytes(nome, dados):
    linhas = [f'static const unsigned char {nome}[] = {{']
    for i in range(0, len(dados), 16):
        pedaco = ', '.join(f'0x{b:02X}' for b in dados[i:i + 16])
        linhas.append(f'    {pedaco},')
    linhas.append('};')
    return '\n'.join(linhas)


def sym_de_slug(slug):
    return re.sub(r'[^A-Za-z0-9]+', '_', slug).upper().strip('_')


def empacotar_fones_compartilhados():
    dir_f = DIR_HD / '_fones'
    fones_ordem = ['frente', 'lado', 'costas']
    partes = [
        '/* Gerado por tools/empacotar_hd.py; não editar à mão. Fones HD compartilhados. */',
        '#ifndef HD_FONES_H',
        '#define HD_FONES_H',
        '',
    ]
    total = 0
    for i, fid in enumerate(fones_ordem):
        arq = dir_f / f'fone_{fid}.png'
        dados = arq.read_bytes()
        total += len(dados)
        partes.append(f'/* fone compartilhado {fid}: {arq.name} ({len(dados)} B) */')
        partes.append(formatar_bytes(f'HD_FONE_COMUM_{i:02d}', dados))
    partes.append('\nstatic const HdPng HD_FONES_COMUNS[] = {')
    for i, fid in enumerate(fones_ordem):
        partes.append(f'    {{ HD_FONE_COMUM_{i:02d}, (unsigned)sizeof(HD_FONE_COMUM_{i:02d}) }}, /* {fid} */')
    partes.append('};\n#define N_HD_FONES_COMUNS ((int)(sizeof(HD_FONES_COMUNS) / sizeof(HD_FONES_COMUNS[0])))\n\n#endif\n')
    (DIR_SAIDA / 'fones.h').write_text('\n'.join(partes), encoding='utf-8')
    return total


def empacotar_bicho(dir_bicho):
    slug = dir_bicho.name
    id_c = sym_de_slug(slug)
    man = json.loads((dir_bicho / 'manifest.json').read_text(encoding='utf-8'))
    src_w, src_h = int(man['src_w']), int(man['src_h'])
    escala_pct = int(man.get('escala_pct', 100))
    nome_bicho = man['nome']
    quadros = man['quadros']
    tem_chave_fones = 'fones' in man
    fones_locais = man.get('fones', [])

    partes = [
        f'/* Gerado por tools/empacotar_hd.py ({slug}); não editar à mão. */',
        f'#ifndef HD_BICHO_{id_c}_H',
        f'#define HD_BICHO_{id_c}_H',
        '',
    ]

    # Deduplica PNGs: vários quadros podem referenciar o mesmo arquivo com transformações (sx, sy, rot, dy)
    total_bytes = 0
    png_por_arq = {}
    lista_pngs = []
    for q in quadros:
        arq_nome = q['arquivo']
        if arq_nome not in png_por_arq:
            idx = len(lista_pngs)
            dados = (dir_bicho / arq_nome).read_bytes()
            total_bytes += len(dados)
            sym = f'HD_{id_c}_P_{idx:02d}'
            png_por_arq[arq_nome] = idx
            lista_pngs.append((sym, arq_nome, len(dados)))
            partes.append(f'/* {arq_nome} ({len(dados)} B) */')
            partes.append(formatar_bytes(sym, dados))

    partes.append(f'\nstatic const HdPng HD_{id_c}_PNGS[] = {{')
    for sym, arq_nome, _ in lista_pngs:
        partes.append(f'    {{ {sym}, (unsigned)sizeof({sym}) }}, /* {arq_nome} */')
    partes.append('};')

    if fones_locais:
        for i, f in enumerate(fones_locais):
            dados = (dir_bicho / f['arquivo']).read_bytes()
            total_bytes += len(dados)
            sym = f'HD_{id_c}_F_{i:02d}'
            partes.append(f'/* fone {f["id"]}: {f["arquivo"]} ({len(dados)} B) */')
            partes.append(formatar_bytes(sym, dados))
        partes.append(f'\nstatic const HdPng HD_{id_c}_FONES[] = {{')
        for i, f in enumerate(fones_locais):
            partes.append(f'    {{ HD_{id_c}_F_{i:02d}, (unsigned)sizeof(HD_{id_c}_F_{i:02d}) }}, /* {f["id"]} */')
        partes.append('};')
        fones_ref = f'HD_{id_c}_FONES, (int)(sizeof(HD_{id_c}_FONES) / sizeof(HD_{id_c}_FONES[0]))'
    elif tem_chave_fones:
        # manifest explicitamente declara "fones": [] (ex.: Jinbe, que já tem fones embutidos nos quadros)
        fones_ref = 'NULL, 0'
    else:
        fones_ref = 'HD_FONES_COMUNS, N_HD_FONES_COMUNS'

    mapa_q = {}
    partes.append(f'\nstatic const HdQuadro HD_{id_c}_QUADROS[] = {{')
    for i, q in enumerate(quadros):
        mapa_q[q['id']] = i
        pidx = png_por_arq[q['arquivo']]
        ft = int(q.get('fone_tipo', 0))
        fx, fy, fw, fh = [int(v) for v in q.get('fone_rect', [0, 0, 0, 0])]
        sx = int(q.get('sx', 100))
        sy = int(q.get('sy', 100))
        rot = int(q.get('rot', 0))
        dy = int(q.get('dy', 0))
        dy_base = int(q.get('dy_base', 0))
        partes.append(
            f'    {{ {pidx}, {ft}, {fx}, {fy}, {fw}, {fh}, {sx}, {sy}, {rot}, {dy}, {dy_base} }}, /* {q["id"]} */'
        )
    partes.append('};')

    def emitir_tabela_poses(sufixo, mapa_poses):
        entradas = []
        for p in POSES:
            lista = mapa_poses.get(p, [])
            if not lista:
                entradas.append('{ NULL, 0 }')
                continue
            sym = f'HD_{id_c}_{sufixo}_{p}'
            idxs = ', '.join(str(mapa_q[qid]) for qid in lista)
            partes.append(f'static const unsigned char {sym}[] = {{ {idxs} }};')
            entradas.append(f'{{ {sym}, {len(lista)} }}')
        return entradas

    partes.append('')
    ent_sem = emitir_tabela_poses('P', man['pose'])
    ent_fone = emitir_tabela_poses('F', man['fone'])

    nome_c = ''.join(f'\\x{ord(c):04x}' if ord(c) > 127 else c for c in nome_bicho)
    partes.append(f'''
#define HD_BICHO_{id_c} {{ \\
    L"{nome_c}", {src_w}, {src_h}, {escala_pct}, \\
    HD_{id_c}_PNGS, (int)(sizeof(HD_{id_c}_PNGS) / sizeof(HD_{id_c}_PNGS[0])), \\
    HD_{id_c}_QUADROS, (int)(sizeof(HD_{id_c}_QUADROS) / sizeof(HD_{id_c}_QUADROS[0])), \\
    {fones_ref}, \\
    {{ {', '.join(ent_sem)} }}, \\
    {{ {', '.join(ent_fone)} }} \\
}}

#endif
''')

    arq_h = DIR_SAIDA / f'{slug.replace("-", "_")}.h'
    arq_h.write_text('\n'.join(partes), encoding='utf-8')
    print(f'  {arq_h.relative_to(RAIZ)}: {len(lista_pngs)} PNGs ({len(quadros)} quadros), {total_bytes / 1024:.1f} KB')
    return arq_h.name, f'HD_BICHO_{id_c}', total_bytes


def main():
    DIR_SAIDA.mkdir(parents=True, exist_ok=True)
    total = empacotar_fones_compartilhados()
    bichos_dirs = sorted(p for p in DIR_HD.iterdir() if p.is_dir() and not p.name.startswith('_') and (p / 'manifest.json').exists())
    if not bichos_dirs:
        raise RuntimeError('Nenhum manifest.json encontrado em tools/hd/*/')

    includes = ['#include "fones.h"']
    macros = []
    for d in bichos_dirs:
        hname, macro, b = empacotar_bicho(d)
        includes.append(f'#include "{hname}"')
        macros.append(f'    {macro},')
        total += b

    indice = '\n'.join([
        '/* Gerado por tools/empacotar_hd.py; não editar à mão. Incluído apenas por src/hd.c. */',
        '#ifndef HD_INDICE_H',
        '#define HD_INDICE_H',
        '',
        *includes,
        '',
        'static const HdBicho HD_BICHOS[] = {',
        *macros,
        '};',
        '#define N_HD_BICHOS ((int)(sizeof(HD_BICHOS) / sizeof(HD_BICHOS[0])))',
        '',
        '#endif',
        '',
    ])
    (DIR_SAIDA / 'indice.h').write_text(indice, encoding='utf-8')
    print(f'src/hd/indice.h: {len(bichos_dirs)} bicho(s) HD, {total / 1024:.1f} KB em PNGs')


if __name__ == '__main__':
    sys.exit(main())

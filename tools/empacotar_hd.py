#!/usr/bin/env python3
"""Empacota os PNGs HD de tools/hd/<bicho>/ em src/<bicho>_hd.h (incluídos por src/hd.c).

Uso: python tools/empacotar_hd.py
O build.ps1 não roda Python: os src/*_hd.h vão commitados, como src/bichos.h.
"""
import json
import sys
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
BICHOS = [('shih-tzu', 'HD_ST'), ('jinbe', 'HD_JB')]  # pasta em tools/hd e prefixo dos símbolos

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


def empacotar(pasta, pre):
    dir_hd = RAIZ / 'tools' / 'hd' / pasta
    slug = pasta.replace('-', '_')
    saida = RAIZ / 'src' / f'{slug}_hd.h'
    man = json.loads((dir_hd / 'manifest.json').read_text(encoding='utf-8'))
    src_w, src_h = int(man['src_w']), int(man['src_h'])
    nome_bicho = man['nome']
    quadros = man['quadros']
    fones = man['fones']

    partes = [
        '/* Gerado por tools/empacotar_hd.py; não editar à mão. Incluído apenas por src/hd.c. */',
        f'#ifndef {slug.upper()}_HD_H',
        f'#define {slug.upper()}_HD_H',
        '',
    ]

    total_bytes = 0
    mapa_q = {}
    for i, q in enumerate(quadros):
        arq = dir_hd / q['arquivo']
        dados = arq.read_bytes()
        total_bytes += len(dados)
        sym = f'{pre}_Q_{i:02d}'
        mapa_q[q['id']] = i
        partes.append(f'/* {q["id"]}: {q["arquivo"]} ({len(dados)} B) */')
        partes.append(formatar_bytes(sym, dados))

    for i, f in enumerate(fones):
        arq = dir_hd / f['arquivo']
        dados = arq.read_bytes()
        total_bytes += len(dados)
        sym = f'{pre}_F_{i:02d}'
        partes.append(f'/* fone {f["id"]}: {f["arquivo"]} ({len(dados)} B) */')
        partes.append(formatar_bytes(sym, dados))

    partes.append(f'\nstatic const HdQuadro {pre}_QUADROS[] = {{')
    for i, q in enumerate(quadros):
        ft = int(q.get('fone_tipo', 0))
        fx, fy, fw, fh = [int(v) for v in q.get('fone_rect', [0, 0, 0, 0])]
        partes.append(f'    {{ {pre}_Q_{i:02d}, (unsigned)sizeof({pre}_Q_{i:02d}), {ft}, {fx}, {fy}, {fw}, {fh} }}, /* {q["id"]} */')
    partes.append('};')

    if fones:
        partes.append(f'\nstatic const HdPng {pre}_FONES[] = {{')
    for i, f in enumerate(fones):
        partes.append(f'    {{ {pre}_F_{i:02d}, (unsigned)sizeof({pre}_F_{i:02d}) }}, /* {f["id"]} */')
    if fones:
        partes.append('};')

    def emitir_tabela_poses(sufixo, mapa_poses):
        entradas = []
        for p in POSES:
            lista = mapa_poses.get(p, [])
            if not lista:
                entradas.append('{ NULL, 0 }')
                continue
            sym = f'{pre}_{sufixo}_{p}'
            idxs = ', '.join(str(mapa_q[qid]) for qid in lista)
            partes.append(f'static const unsigned char {sym}[] = {{ {idxs} }};')
            entradas.append(f'{{ {sym}, {len(lista)} }}')
        return entradas

    partes.append('')
    ent_sem = emitir_tabela_poses('P', man['pose'])
    ent_fone = emitir_tabela_poses('F', man['fone'])

    tab_fones = f'{pre}_FONES, (int)(sizeof({pre}_FONES) / sizeof({pre}_FONES[0]))' if fones else 'NULL, 0'
    nome_c = ''.join(f'\\x{ord(c):04x}' if ord(c) > 127 else c for c in nome_bicho)
    partes.append(f'''
#define HD_BICHO_{slug.upper()} {{ \\
    L"{nome_c}", {src_w}, {src_h}, \\
    {pre}_QUADROS, (int)(sizeof({pre}_QUADROS) / sizeof({pre}_QUADROS[0])), \\
    {tab_fones}, \\
    {{ {', '.join(ent_sem)} }}, \\
    {{ {', '.join(ent_fone)} }} \\
}}

#endif
''')

    saida.write_text('\n'.join(partes), encoding='utf-8')
    print(f'{saida.relative_to(RAIZ)}: {len(quadros)} quadros + {len(fones)} fones, {total_bytes / 1024:.1f} KB em PNGs')


def main():
    for pasta, pre in BICHOS:
        empacotar(pasta, pre)


if __name__ == '__main__':
    sys.exit(main())

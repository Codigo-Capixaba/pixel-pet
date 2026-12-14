#!/usr/bin/env python3
"""Empacota os PNGs HD de tools/hd/shih-tzu/ em src/shih_tzu_hd.h (incluído por src/hd.c).

Uso: python tools/empacotar_hd.py
O build.ps1 não roda Python: src/shih_tzu_hd.h vai commitado, como src/bichos.h.
"""
import json
import sys
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
DIR_HD = RAIZ / 'tools' / 'hd' / 'shih-tzu'
SAIDA = RAIZ / 'src' / 'shih_tzu_hd.h'

POSES = [
    'PARADO', 'ANDAR', 'SENTADO', 'DORMINDO', 'PEGO', 'CAINDO', 'POUSO', 'PULO',
    'ACENO', 'TRABALHANDO', 'ESCALANDO', 'CHUTANDO', 'OUVINDO', 'PEGANDO',
    'LEVANTANDO', 'SAQUE', 'ARREMESSO', 'RAIO', 'LUTA', 'CAPA',
]


def formatar_bytes(nome, dados):
    linhas = [f'static const unsigned char {nome}[] = {{']
    for i in range(0, len(dados), 16):
        pedaco = ', '.join(f'0x{b:02X}' for b in dados[i:i + 16])
        linhas.append(f'    {pedaco},')
    linhas.append('};')
    return '\n'.join(linhas)


def main():
    man = json.loads((DIR_HD / 'manifest.json').read_text(encoding='utf-8'))
    src_w, src_h = int(man['src_w']), int(man['src_h'])
    nome_bicho = man['nome']
    quadros = man['quadros']
    fones = man['fones']

    partes = [
        '/* Gerado por tools/empacotar_hd.py; não editar à mão. Incluído apenas por src/hd.c. */',
        '#ifndef SHIH_TZU_HD_H',
        '#define SHIH_TZU_HD_H',
        '',
    ]

    total_bytes = 0
    mapa_q = {}
    for i, q in enumerate(quadros):
        arq = DIR_HD / q['arquivo']
        dados = arq.read_bytes()
        total_bytes += len(dados)
        sym = f'HD_ST_Q_{i:02d}'
        mapa_q[q['id']] = i
        partes.append(f'/* {q["id"]}: {q["arquivo"]} ({len(dados)} B) */')
        partes.append(formatar_bytes(sym, dados))

    for i, f in enumerate(fones):
        arq = DIR_HD / f['arquivo']
        dados = arq.read_bytes()
        total_bytes += len(dados)
        sym = f'HD_ST_F_{i:02d}'
        partes.append(f'/* fone {f["id"]}: {f["arquivo"]} ({len(dados)} B) */')
        partes.append(formatar_bytes(sym, dados))

    partes.append('\nstatic const HdQuadro HD_ST_QUADROS[] = {')
    for i, q in enumerate(quadros):
        ft = int(q.get('fone_tipo', 0))
        fx, fy, fw, fh = [int(v) for v in q.get('fone_rect', [0, 0, 0, 0])]
        partes.append(f'    {{ HD_ST_Q_{i:02d}, (unsigned)sizeof(HD_ST_Q_{i:02d}), {ft}, {fx}, {fy}, {fw}, {fh} }}, /* {q["id"]} */')
    partes.append('};')

    partes.append('\nstatic const HdPng HD_ST_FONES[] = {')
    for i, f in enumerate(fones):
        partes.append(f'    {{ HD_ST_F_{i:02d}, (unsigned)sizeof(HD_ST_F_{i:02d}) }}, /* {f["id"]} */')
    partes.append('};')

    def emitir_tabela_poses(sufixo, mapa_poses):
        entradas = []
        for p in POSES:
            lista = mapa_poses.get(p, [])
            if not lista:
                entradas.append('{ NULL, 0 }')
                continue
            sym = f'HD_ST_{sufixo}_{p}'
            idxs = ', '.join(str(mapa_q[qid]) for qid in lista)
            partes.append(f'static const unsigned char {sym}[] = {{ {idxs} }};')
            entradas.append(f'{{ {sym}, {len(lista)} }}')
        return entradas

    partes.append('')
    ent_sem = emitir_tabela_poses('P', man['pose'])
    ent_fone = emitir_tabela_poses('F', man['fone'])

    nome_c = ''.join(f'\\x{ord(c):04x}' if ord(c) > 127 else c for c in nome_bicho)
    partes.append(f'''
#define HD_BICHO_SHIH_TZU {{ \\
    L"{nome_c}", {src_w}, {src_h}, \\
    HD_ST_QUADROS, (int)(sizeof(HD_ST_QUADROS) / sizeof(HD_ST_QUADROS[0])), \\
    HD_ST_FONES, (int)(sizeof(HD_ST_FONES) / sizeof(HD_ST_FONES[0])), \\
    {{ {', '.join(ent_sem)} }}, \\
    {{ {', '.join(ent_fone)} }} \\
}}

#endif
''')

    SAIDA.write_text('\n'.join(partes), encoding='utf-8')
    print(f'{SAIDA.relative_to(RAIZ)}: {len(quadros)} quadros + {len(fones)} fones, {total_bytes / 1024:.1f} KB em PNGs')


if __name__ == '__main__':
    sys.exit(main())

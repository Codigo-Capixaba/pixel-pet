#!/usr/bin/env python3
"""Monta src/biblia.bin, os versículos que o pet sorteia (src/biblia.c), a partir da Bíblia Livre.

Uso: python tools/gerar_biblia.py <porbr2018_vpl.txt>   (Windows: comprime com o cabinet.dll)
Fonte: https://ebible.org/Scriptures/porbr2018_vpl.zip
Bíblia Livre, (c) Diego Santos, Mario Sérgio e Marco Teles, CC BY 3.0 BR. Mudanças: saem os colchetes das
palavras acrescentadas, os títulos dos salmos e os versículos que não funcionam sozinhos num balão.

Uma linha por versículo, "<grupo><texto> — <Livro> <cap>:<vers>": 1 = conhecidos, 2 = livros de sabedoria,
evangelhos e cartas, 3 = o resto da Bíblia.
"""
import collections
import ctypes
import re
import sys
from pathlib import Path

SAIDA = Path(__file__).resolve().parent.parent / 'src' / 'biblia.bin'
LIVROS = dict(zip(
    'GEN EXO LEV NUM DEU JOS JDG RUT 1SA 2SA 1KI 2KI 1CH 2CH EZR NEH EST JOB PSA PRO ECC SOL ISA JER LAM EZE DAN HOS '
    'JOE AMO OBA JON MIC NAH HAB ZEP HAG ZEC MAL MAT MAR LUK JOH ACT ROM 1CO 2CO GAL EPH PHI COL 1TH 2TH 1TI 2TI TIT '
    'PHM HEB JAM 1PE 2PE 1JO 2JO 3JO JUD REV'.split(),
    'Gênesis,Êxodo,Levítico,Números,Deuteronômio,Josué,Juízes,Rute,1 Samuel,2 Samuel,1 Reis,2 Reis,1 Crônicas,'
    '2 Crônicas,Esdras,Neemias,Ester,Jó,Salmos,Provérbios,Eclesiastes,Cânticos,Isaías,Jeremias,Lamentações,Ezequiel,'
    'Daniel,Oseias,Joel,Amós,Obadias,Jonas,Miqueias,Naum,Habacuque,Sofonias,Ageu,Zacarias,Malaquias,Mateus,Marcos,'
    'Lucas,João,Atos,Romanos,1 Coríntios,2 Coríntios,Gálatas,Efésios,Filipenses,Colossenses,1 Tessalonicenses,'
    '2 Tessalonicenses,1 Timóteo,2 Timóteo,Tito,Filemom,Hebreus,Tiago,1 Pedro,2 Pedro,1 João,2 João,3 João,Judas,'
    'Apocalipse'.split(',')))

CONHECIDOS = '''
GEN 1:1 1:27 1:31 28:15 50:20
EXO 14:14 15:2 20:12 33:14
NUM 6:24 6:25 6:26
DEU 6:5 7:9 31:6 31:8 33:27
JOS 1:8 1:9 24:15
RUT 1:16
1SA 2:2 7:12 16:7
2SA 22:31
1CH 16:11 16:34 29:11
2CH 7:14 20:15
NEH 8:10
JOB 5:9 19:25 42:2
PSA 1:1 1:3 3:3 3:5 4:8 5:3 8:1 8:4 9:1 9:9 9:10 16:1 16:8 16:11 18:2 18:30 19:1 19:14 20:7 23:1 23:2 23:3 23:4 23:5 23:6
PSA 24:1 25:4 25:5 27:1 27:4 27:14 28:7 29:11 30:5 30:11 31:24 32:8 33:12 33:20 33:22 34:1 34:4 34:7 34:8 34:18 34:19
PSA 37:3 37:4 37:5 37:7 37:23 37:25 40:1 40:2 42:1 42:11 46:1 46:10 50:15 51:10 51:12 55:22 56:3 57:1 61:2 62:1 62:2 63:1 66:20
PSA 68:19 71:5 73:26 84:10 84:11 86:5 86:11 89:1 90:12 90:14 91:1 91:2 91:4 91:11 92:1 94:19 95:1 95:6 96:1 97:10 100:1 100:2
PSA 100:4 100:5 103:1 103:2 103:8 103:12 103:13 105:4 107:1 111:10 112:7 113:3 115:1 116:1 118:1 118:6 118:8 118:14 118:24
PSA 119:9 119:11 119:18 119:50 119:90 119:105 119:114 119:165 121:1 121:2 121:3 121:5 121:7 121:8 125:1 126:3 126:5 126:6 127:1
PSA 128:1 130:5 133:1 136:1 138:3 138:8 139:1 139:14 139:23 143:8 143:10 145:8 145:9 145:14 145:18 146:5 147:3 147:5 150:6
PRO 1:7 3:3 3:5 3:6 3:7 3:9 3:13 3:27 4:7 4:18 4:23 8:17 9:10 10:12 10:22 11:2 11:14 11:25 12:18 12:25 13:12 13:20 14:26 14:29
PRO 15:1 15:13 15:22 15:33 16:3 16:9 16:18 16:24 16:32 17:17 17:22 18:10 18:21 18:24 19:17 19:20 19:21 20:7 21:5 22:1 22:6 22:9
PRO 24:14 25:11 27:1 27:17 27:19 28:13 29:25 30:5 31:10 31:25 31:30
ECC 3:1 3:11 4:9 4:10 4:12 7:8 7:9 9:10 11:1 11:4 12:13
SOL 8:7
ISA 9:6 12:2 25:1 26:3 26:4 30:15 30:21 32:17 40:8 40:28 40:29 40:31 41:10 41:13 43:1 43:2 43:18 43:19 49:15 53:5 54:10 54:17
ISA 55:6 55:8 55:9 55:11 58:11 60:1 61:1 64:8 65:24
JER 1:5 17:7 17:8 29:11 29:12 29:13 31:3 32:17 32:27 33:3
LAM 3:22 3:23 3:24 3:25 3:26
EZE 36:26
DAN 2:20
HOS 6:3
JOE 2:13
MIC 6:8 7:7 7:18
NAH 1:7
HAB 3:18 3:19
ZEP 3:17
ZEC 4:6
MAL 4:2
MAT 4:4 5:3 5:4 5:5 5:6 5:7 5:8 5:9 5:14 5:16 5:44 6:6 6:9 6:19 6:21 6:24 6:25 6:26 6:33 6:34 7:1 7:7 7:8 7:12 7:24 9:37 10:31
MAT 11:28 11:29 11:30 16:26 17:20 18:20 19:14 19:26 21:22 22:37 22:39 24:35 25:40 28:20
MAR 9:23 10:27 10:45 11:24 12:30 12:31 16:15
LUK 1:37 2:11 2:14 6:27 6:31 6:36 6:37 6:38 6:45 10:27 11:9 12:15 12:32 12:34 15:7 16:10 18:27 19:10
JOH 1:1 1:5 1:12 1:14 3:16 3:17 3:30 4:14 4:24 6:35 6:37 7:38 8:12 8:32 8:36 10:10 10:11 10:27 11:25 13:34 13:35 14:1 14:6
JOH 14:13 14:15 14:27 15:5 15:7 15:9 15:12 15:13 15:16 16:24 16:33 17:17 20:29
ACT 1:8 2:21 4:12 16:31 17:28 20:35
ROM 1:16 5:1 5:3 5:5 5:8 6:23 8:1 8:18 8:26 8:28 8:31 8:37 8:38 8:39 10:9 10:13 10:17 11:33 11:36 12:1 12:2 12:9 12:10
ROM 12:12 12:15 12:16 12:18 12:21 13:8 13:10 14:8 15:4 15:7 15:13
1CO 1:18 2:9 3:16 6:19 10:13 10:31 13:1 13:4 13:5 13:7 13:8 13:13 14:33 15:10 15:57 15:58 16:13 16:14
2CO 1:3 1:4 3:17 4:8 4:16 4:17 4:18 5:7 5:17 9:6 9:7 9:8 12:9 12:10 13:11
GAL 2:20 3:28 5:1 5:13 5:14 5:22 6:2 6:7 6:9 6:10
EPH 1:3 2:8 2:10 3:20 4:2 4:26 4:29 4:32 5:1 5:2 5:8 5:15 5:20 6:1 6:10 6:11
PHI 1:6 1:21 2:3 2:4 2:5 2:14 3:13 3:14 4:4 4:5 4:6 4:7 4:8 4:11 4:13 4:19
COL 1:16 1:17 2:6 3:2 3:12 3:13 3:14 3:15 3:16 3:17 3:20 3:23 4:2 4:6
1TH 5:11 5:15 5:16 5:17 5:18 5:21 5:24
2TH 3:3 3:13 3:16
1TI 4:8 4:12 6:6 6:7 6:10 6:12
2TI 1:7 2:13 2:15 3:16 4:7
TIT 2:11
HEB 4:12 4:16 6:19 10:23 10:24 11:1 11:3 11:6 12:1 12:2 12:11 12:14 13:1 13:2 13:5 13:6 13:8 13:16
JAM 1:2 1:3 1:5 1:12 1:17 1:19 1:22 2:17 3:17 3:18 4:7 4:8 4:10 5:13 5:16
1PE 1:3 2:9 2:24 3:8 3:9 4:8 4:10 5:6 5:7 5:10
2PE 1:3 3:8 3:9 3:18
1JO 1:5 1:7 1:9 2:17 3:1 3:18 4:4 4:7 4:8 4:10 4:11 4:12 4:16 4:18 4:19 5:3 5:4 5:14
3JO 1:2
REV 1:8 3:20 21:4 21:5 22:13 22:21
'''
GRUPO_2 = set('PSA PRO ECC MAT MAR LUK JOH ROM 1CO 2CO GAL EPH PHI COL 1TH 2TH 1TI 2TI TIT HEB JAM 1PE 2PE 1JO'.split())
SEM_TEMA = {'PSA', 'PRO'}

# pesado ou fora de hora pra um balão no meio do expediente (pelo começo da palavra); não vale pros conhecidos
EVITAR = re.compile(
    r'\b(mat(ar|ou|aram|em|e|arão|ará|ei|ado|ados)|mort|morr|sangu|espad|prostit|adult|fornic|imoral|estupr|viol|maldi|'
    r'amaldi|inimig|advers|irad?|iras|irou|furor|fúria|pervers|malfeit|ímpio|queim|fogo|incirc|circunc|prepúc|ventre|útero|'
    r'nudez|nuas?|seios?|peitos|virg|menstr|sêmen|deit(ou|ar|ares|aram)|ester(co|il)|escrav|servas?|concubin|açoit|apedrej|'
    r'crucific|inferno|xeol|mundo dos mortos|destru|aniquil|extermin|desola|assol|ving|cadáver|ossos|diab|satan|demôn|'
    r'lepr|prag|pest|fome|holocaust|sacrif|ofert|sacerdo|altar|bode|carneir|bezerr|novilh|gordur|impur|imund|abomin|'
    r'condena|castig|punid|punir|puni|tortur|afog|despeda|devor|bêbad|embriag|vinho|guerr|batalha|lutar|ferid|feriu|feri|'
    r'golpe|sepul|túmulo|enterr|chor|lament|desgraça|ai de|hipócrit|víbora|cães|porcos?|tolos?|louc|idiot|estúpid|'
    r'tribut|censo|gerou|siclos|côvados|mulher(es)?|marido|divórc|repúdi|eunuco|judeus|gentios|fariseu|samarit|coxas|beij|perec|persegu|opress|oprim|vergonh|envergonh|odi|odei|abatid|'
    r'gemid|gemo|amargur|angústi|afliç|aflit|desprez|abandon|rejeit|envelhec|verme|larva|anticristo|traiu|traid|preso|presos|'
    r'roub|ladr|ment(e|iu|ir|ira|iras|iroso)\b(?<!mente)|engan|malign|maldade|pecador|rebel|cativ|calamid|ruína|consum|templo|'
    r'tabernácul|tenda|querubi|cortina|éfode|peitoral|arca|coluna|exército|cavalo|carruag|egito|egípcios|faraó|babilôni|assíri)', re.I)
# fora dos Salmos e Provérbios, só o que fala de alguma coisa que sirva pro dia
TEMA = re.compile(
    r'\b(confi|esper|misericór|compaix|bondade|benign|paz\b|alegr|júbil|jubil|regozij|justiça|sab(edoria|ios?)|entendimento|'
    r'prudên|força|fortal|tem(or|er|ais|as)\b|aben[çc]o|bênç|louv|salva|ajud|socorr|am(or|a|ar|ai|arás|ou)\b|graç|perdo|fé\b|'
    r'fiel|fidel|verdade|luz\b|caminho|coração|descans|refúgio|rocha|escudo|consol|cur(a|ar|ará|ou)\b|promess|aliança|glóri|'
    r'humil|coragem|esforç|eterno|eterna|para sempre|criou|maravilh|bom\b|bem-aventurad)', re.I)
NARRA = re.compile(r'^(E|Então|Assim|Depois|Aconteceu|Ora|Naquel[ea]s?|Tendo|Quando|Respondeu|Disse|Jesus|Pois quando|'
                   r'Porém ele|Mas ele|Portanto|Porque|Pois|Porém|Mas|Também|Por isso|Para que|Porventura|Por acaso)\b')
COMUNS = set('Deus SENHOR Senhor DEUS Jesus Cristo Pai Filho Espírito Santo Altíssimo Todo-Poderoso Israel Jacó '
             'Evangelho Reino Eu Ele Tu Vós Nós'.split())
TITULO = re.compile(r'^(Salmo|Cântico|Hino|Oração|Lamentação|Memorial|Para o regente|De Salomão|De Davi)\b')


def limpar(cod, cap, vers, t):
    t = t.replace('\xa0', ' ').replace('¶', '')
    t = re.sub(r'^\[\([^)]*\) ?\] ?:? ?', '', t)  # letras hebraicas do Salmo 119
    t = re.sub(r' \[(-[^\]]*?) ?\]', r'\1', t)    # "louvai [-o ] vós"
    t = re.sub(r'\[ ?([^\]]*?) ?\]', r'\1', t)
    if cod == 'PSA' and vers == 1 and TITULO.match(t):  # o título vem colado no primeiro versículo
        m = re.search(r': |\. (?=SENHOR)', t)
        if not m:
            return ''
        t = t[m.end():]
    t = re.sub(r'Comparar com .*$|\(Selá\)\.?', '', t).replace('perseguem, perseguem', 'perseguem')
    t = re.sub(r'\s+', ' ', t)
    return re.sub(r' ([,.;:!?])', r'\1', t).strip()


def sem_aspas_soltas(t):  # a fala continua no versículo vizinho: a aspa sem par sai
    for abre, fecha in ('“”', '‘’', '()'):
        if t.count(abre) != t.count(fecha):
            t = t.replace(abre, '').replace(fecha, '')
    return t


def inteiro(t):  # funciona sozinho: começa e termina uma frase, sem aspas nem parênteses pela metade
    return (bool(re.match(r'^[“‘"(]?[A-ZÀ-Ý]', t)) and bool(re.search(r'[.!?][”’")]?$|[”’)]\.$', t))
            and all(t.count(a) == t.count(b) for a, b in ('“”', '()')) and t.count('"') % 2 == 0
            and not re.search(r'[\[\]{}�]', t))


def nomes(t):  # nomes próprios no meio da frase
    return sum(1 for a, b in re.findall(r'([^.!?:“"] )([A-ZÀ-Ý][\wÀ-ÿ-]+)', t) if b not in COMUNS)


def comprimir(dados):
    cab, n, h = ctypes.WinDLL('cabinet'), ctypes.c_size_t(), ctypes.c_void_p()
    saida = ctypes.create_string_buffer(len(dados) + 4096)
    if not cab.CreateCompressor(5, None, ctypes.byref(h)):  # COMPRESS_ALGORITHM_LZMS
        raise ctypes.WinError()
    if not cab.Compress(h, dados, ctypes.c_size_t(len(dados)), saida, ctypes.c_size_t(len(saida)), ctypes.byref(n)):
        raise ctypes.WinError()
    return saida.raw[:n.value]


def main(arq, lista=None):
    conhecidos = set()
    for l in CONHECIDOS.split('\n'):
        cod, *refs = l.split() or ['']
        conhecidos |= {(cod, *map(int, r.split(':'))) for r in refs}
    linhas, conta, achados, total = [], collections.Counter(), set(), 0
    for l in Path(arq).read_text(encoding='utf-8-sig').splitlines():
        cod, ref, t = l.split(' ', 2)
        cap, vers = map(int, ref.split(':'))
        total += 1
        t, chave = limpar(cod, cap, vers, t), (cod, cap, vers)
        rotulo = f'{LIVROS[cod]} {cap}:{vers}'
        if not t or len(t) + 1 + len(rotulo) > 320:
            continue
        if chave in conhecidos:
            achados.add(chave)
            grupo = 1
            t = t[0].upper() + t[1:]
            t = re.sub(r'[,;:]$', '.', sem_aspas_soltas(t))
            t = t if re.search(r'[.!?][”’)]?$|[”’)]\.$', t) else t + '.'
        elif not inteiro(t) or not 30 <= len(t) <= 260 or EVITAR.search(t) or nomes(t) > (cod in GRUPO_2):
            continue
        elif NARRA.match(t) or (cod not in SEM_TEMA and not TEMA.search(t)):
            continue
        else:
            grupo = 2 if cod in GRUPO_2 else 3
        conta[grupo] += 1
        linhas.append(f'{grupo}{t} — {rotulo}')
    if conhecidos - achados:
        raise SystemExit(f'conhecidos que não entraram: {sorted(conhecidos - achados)}')
    dados = ('\n'.join(linhas) + '\n').encode('utf-8')
    if lista:
        Path(lista).write_bytes(dados)
    bloco = comprimir(dados)
    SAIDA.write_bytes(bloco)
    print(f'{total} versículos, {len(linhas)} no sorteio {dict(sorted(conta.items()))}; '
          f'{len(dados) / 1024:.0f} KB -> {len(bloco) / 1024:.0f} KB')


if __name__ == '__main__':
    main(*sys.argv[1:3])

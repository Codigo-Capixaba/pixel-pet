/* Gerado por tools/empacotar_hd.py; não editar à mão. Incluído apenas por src/hd.c. */
#ifndef HD_INDICE_H
#define HD_INDICE_H

#include "fones.h"
#include "capivara.h"
#include "chico.h"
#include "fantasminha.h"
#include "gato.h"
#include "gato_laranja.h"
#include "gemini.h"
#include "gotinha.h"
#include "jinbe.h"
#include "pinguim.h"
#include "robozinho.h"
#include "shih_tzu.h"

static const HdBicho HD_BICHOS[] = {
    HD_BICHO_CAPIVARA,
    HD_BICHO_CHICO,
    HD_BICHO_FANTASMINHA,
    HD_BICHO_GATO,
    HD_BICHO_GATO_LARANJA,
    HD_BICHO_GEMINI,
    HD_BICHO_GOTINHA,
    HD_BICHO_JINBE,
    HD_BICHO_PINGUIM,
    HD_BICHO_ROBOZINHO,
    HD_BICHO_SHIH_TZU,
};
#define N_HD_BICHOS ((int)(sizeof(HD_BICHOS) / sizeof(HD_BICHOS[0])))

#endif

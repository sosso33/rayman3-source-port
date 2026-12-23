/*
 * ms_v11.c — micros (vague 11) : fonction de filtre donnée au module son par fn_vInitMicrosFunction.
 * EN: ms_v11.c — microphones (wave 11): filter function given to the sound module by fn_vInitMicrosFunction.
 */
#include "ai_engine.h"
#include "../platform/r3_port.h"

ubiS32 RetMicroSonoreFILTRE(ubiS32 lMicro);

/* 0x183750 — filtre du micro lMicro : aucun dans cette version (rend toujours 0)
 * EN: filter of microphone lMicro: none in this version (always returns 0) */
ubiS32 RetMicroSonoreFILTRE(ubiS32 lMicro)
{
    (void)lMicro;
    return 0;
}

/*
 * morph.c — moteur côté personnages (lot jeu) : vidage final des tâches de morphing.
 * Types des tâches : src/mor/mor.h.
 * EN: morph.c — engine on the character side (game batch): final emptying of the morphing tasks.
 * Task types: src/mor/mor.h.
 */
#include "../mor/mor.h"
#include "../platform/r3_port.h"

ubiU8 fn_bDoTransition(void);   /* fn_bIsInFix : src/pla/pla.h | EN: fn_bIsInFix: src/pla/pla.h */
void MOR_fn_vDeletePhysicalObject(MOR_tdstPhysicalObject_ *hObject);
void fn_vLastDeinitMorphTaskList(void);

/* Libère l'objet interpolé de la tâche et la vide | EN: Frees the interpolated object of the task and empties it */
static void fn_vClearMorphTask(MOR_stMorphStruct *p_stTask)
{
    if (p_stTask->hMorphedObject != NULL)
        MOR_fn_vDeletePhysicalObject(p_stTask->hMorphedObject);
    memset(p_stTask, 0, sizeof(MOR_stMorphStruct));
}

/* 0x1f4bf0 — vide toutes les tâches de morphing ; pendant une transition, celles des persos du fixe restent
 * EN: empties all morphing tasks; during a transition, those of the characters of the fix remain */
void fn_vLastDeinitMorphTaskList(void)
{
    MOR_stMorphStruct *p_stTask = MOR_g_a_stMorphTasks;
    HIE_tdstSuperObject *hCharacter;
    ubiS16 i;

    for (i = 0; i < MOR_C_lMaxMorphTasks; i++, p_stTask++) {
        if (fn_bDoTransition() && p_stTask->bUsed != 0) {
            hCharacter = p_stTask->hCharacter;
            if ((ubiU8)fn_bIsInFix(hCharacter->ulTypeOfLinkedObject == 2 ? hCharacter->hLinkedObject : NULL))
                continue;
        }
        fn_vClearMorphTask(p_stTask);
    }
}

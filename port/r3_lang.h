/*
 * port/r3_lang.h — textes destinés au joueur, en français et en anglais côte à côte dans le code.
 *
 * R3_TR("texte français", "English text") rend l'un ou l'autre : français si la langue du système est le français,
 * anglais sinon ; R3_LANG=fr ou R3_LANG=en impose le choix. Réservé à ce que lit un joueur (--help, commentaires de
 * Rayman3Port.ini, erreurs). Les journaux techniques et les traces sont en anglais seulement, sans R3_TR.
 *
 * EN: port/r3_lang.h — player-facing texts, in French and English side by side in the code.
 *
 * R3_TR("texte français", "English text") returns one or the other: French if the system language is French, English
 * otherwise; R3_LANG=fr or R3_LANG=en forces the choice. Only for what a player reads (--help, comments of
 * Rayman3Port.ini, errors). Technical logs and traces are in English only, without R3_TR.
 */
#ifndef R3_LANG_H
#define R3_LANG_H

int R3_bFrench(void);
#define R3_TR(szFrench, szEnglish) (R3_bFrench() ? (szFrench) : (szEnglish))

#endif

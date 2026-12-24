/* ForeverSettings.h : reglages d'une extension, lisibles et modifiables par une fenetre du jeu. Version 1.
 *
 * L'extension publie au chargement :  api->PublishInterface("forever.settings.<ext>", 1, &table);
 * Le lecteur demande au moment de l'appel : api->GetInterface("forever.settings.<ext>", 1)  -> NULL si absente.
 *
 * - C pur, client 32 bits, __cdecl, fil principal seulement.
 * - Textes en francais, UTF-8, valables jusqu'a la fermeture du jeu.
 * - Le .cfg de l'extension reste la seule source. F9 et la fenetre lisent et ecrivent la meme valeur.
 * - Avant de lire un champ ajoute plus tard, comparer structSize a la fin de ce champ.
 * - L'onglet Rendu (wxl-forever-ui) : OK appelle Save ; Annuler renvoie par Set les valeurs lues a
 *   l'ouverture (sauf les DERIVED), puis Save ; il relit tout quand Revision change.
 * - Fige le 24/12/2026 (fil forever-ui et fil de la lumiere) : ne changer qu'ensemble.
 */
#ifndef FOREVER_SETTINGS_H
#define FOREVER_SETTINGS_H
#include <stdint.h>

#define FOREVER_SETTINGS_VERSION 1
#define FOREVER_SETTINGS_PREFIX  "forever.settings."

enum { FOREVER_TYPE_BOOL = 0, FOREVER_TYPE_FLOAT = 1, FOREVER_TYPE_INT = 2, FOREVER_TYPE_LIST = 3 };
enum { FOREVER_NOW = 0, FOREVER_RELOG = 1, FOREVER_RESTART = 2 };
enum { FOREVER_RENDER = 0, FOREVER_PERFORMANCE = 1 };
enum { FOREVER_MAIN = 0, FOREVER_ADVANCED = 1 };   /* ADVANCED : reglage fin, dans F9 seulement, jamais dans l'onglet Rendu */
/* DERIVED : ce reglage en change d'autres (niveau de qualite). Apres Set, relire tout, CVars du jeu comprises.
 * Annuler ne le restaure pas : il remet les autres valeurs, CVars comprises, et celui-ci se recalcule. */
enum { FOREVER_FLAG_DERIVED = 1 };

typedef struct ForeverSetting {
    uint32_t           structSize;
    const char*        key;          /* cle du .cfg, stable */
    const char*        label;
    const char*        tooltip;      /* une phrase, ou NULL */
    int32_t            type;         /* FOREVER_TYPE_* */
    float              min, max;     /* case : 0 et 1 ; liste : 0 et choiceCount - 1 */
    float              step;         /* pas du curseur ; ne jamais arrondir une valeur lue */
    float              def;
    const char* const* choices;      /* liste : choiceCount textes, la valeur est le rang depuis 0 ; sinon NULL */
    int32_t            choiceCount;
    int32_t            restart;      /* FOREVER_NOW, _RELOG, _RESTART */
    int32_t            category;     /* FOREVER_RENDER, _PERFORMANCE */
    const char*        group;        /* titre du groupe */
    int32_t            level;        /* FOREVER_MAIN, _ADVANCED */
    const char*        needs;        /* cle, dans la meme extension, a griser avec : sans effet si elle vaut 0 ; ou NULL */
    uint32_t           flags;        /* FOREVER_FLAG_* */
} ForeverSetting;

typedef struct ForeverSettingsApi {
    uint32_t               structSize;
    const char*            title;
    int32_t               (__cdecl* Count)(void);
    const ForeverSetting* (__cdecl* Describe)(int32_t i);                 /* NULL hors bornes */
    float                 (__cdecl* Get)(const char* key);                /* choix du joueur ; 0 si cle inconnue */
    int32_t               (__cdecl* Set)(const char* key, float value);   /* borne, applique ; 0 si refuse. Le .cfg suit une seconde apres */
    void                  (__cdecl* Save)(void);                          /* ecrit le .cfg tout de suite */
    const char*           (__cdecl* Status)(const char* key);             /* NULL si tout va bien, sinon la raison ; a relire, peut changer */
    uint32_t              (__cdecl* Revision)(void);                      /* change a chaque modification, d'ou qu'elle vienne */
    /* Entre nos extensions seulement, la fenetre ne s'en sert pas : valeur passagere (raid, baisse automatique).
     * Jamais ecrite dans le .cfg ; Get rend toujours le choix du joueur. Un Set sur la cle garde la valeur passagere. */
    int32_t               (__cdecl* Override)(const char* key, float value);
    void                  (__cdecl* ClearOverrides)(void);
} ForeverSettingsApi;
#endif

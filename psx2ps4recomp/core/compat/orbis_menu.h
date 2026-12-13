/* Menu entries of one game; ps4recomp.py generates the table from ps4.toml. */
#ifndef ORBIS_MENU_H
#define ORBIS_MENU_H
#ifdef __cplusplus
extern "C" {
#endif

enum { ORBIS_MENU_CHEAT = 1,     /* switched while the game runs */
       ORBIS_MENU_MOD = 2 };     /* takes effect at the next start */

typedef struct {
    int kind;
    const char *label, *package, *feature, *plugin;
} OrbisMenuItem;

extern const OrbisMenuItem orbis_menu_items[];
extern const int orbis_menu_item_count;

#ifdef __cplusplus
}
#endif
#endif

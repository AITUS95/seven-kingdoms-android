/*
 * Seven Kingdoms Android port: translations.
 *
 * bionic has no libintl, so the port reads GNU gettext .mo catalogues itself. The language follows
 * the device (or the per-app language on Android 13+); anything without a translation stays English.
 * Translated files live in <data>/LANG/<xx>/: messages.mo, plus any game file (same relative path as
 * the original, e.g. RESOURCE/I_MENU.RES) that has text drawn into its pictures.
 */
#ifndef SK_I18N_H
#define SK_I18N_H

#ifdef __cplusplus
extern "C" {
#endif

// Load the catalogue of the device language. data_dir is the game data directory.
void sk_i18n_init(const char *data_dir);

// gettext / ngettext replacements (used by include/gettext-gnu.h). They return the msgid pointer
// itself when there is no translation, as the pgettext helpers expect.
const char *sk_gettext(const char *msgid);
const char *sk_ngettext(const char *msgid, const char *msgid_plural, unsigned long n);

// Path of the translated copy of a game file, or the same pointer when there is none. The returned
// buffer is overwritten by the next call (game thread only).
const char *sk_i18n_file(const char *path);

// For the port's own labels: picks the string of the device language. Usable before sk_i18n_init().
const char *sk_tr(const char *en, const char *it);

#ifdef __cplusplus
}
#endif

#endif

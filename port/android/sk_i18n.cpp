/*
 * Seven Kingdoms Android port: translations (see sk_i18n.h).
 *
 * The .mo file is UTF-8; the game fonts are ISO-8859-1, so strings are converted once at load time.
 * Plural rule: n != 1, which is right for every language shipped so far.
 */
#ifdef __ANDROID__

#include "sk_i18n.h"

#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

struct Entry
{
	std::string one;
	std::string many;
};

std::unordered_map<std::string, Entry> g_cat;
std::string g_dir;      // "LANG/it/" relative to the data directory, empty for English
bool g_ready = false;

const char *detect_language(void)
{
	static const char *lang = NULL;
	if (lang)
		return lang;
	lang = "en";
	const char *forced = getenv("SK_LANG");
	if (forced && *forced)
	{
		if (!strncmp(forced, "it", 2))
			lang = "it";
		return lang;
	}
	SDL_Locale *list = SDL_GetPreferredLocales();
	if (list)
	{
		if (list[0].language && !strcmp(list[0].language, "it"))
			lang = "it";
		SDL_free(list);
	}
	return lang;
}

std::string to_latin1(const char *s, size_t len)
{
	std::string out;
	out.reserve(len);
	for (size_t i = 0; i < len; i++)
	{
		unsigned char c = (unsigned char)s[i];
		if (c < 0x80)
			out += (char)c;
		else if ((c == 0xC2 || c == 0xC3) && i + 1 < len)
		{
			unsigned char d = (unsigned char)s[++i];
			out += (char)((c == 0xC3 ? 0x40 : 0) | d);
		}
		else
			out += '?';
	}
	return out;
}

Uint32 rd32(const std::vector<char> &b, size_t o)
{
	Uint32 v;
	memcpy(&v, &b[o], 4);
	return SDL_SwapLE32(v);
}

bool load_mo(const std::string &path)
{
	FILE *f = fopen(path.c_str(), "rb");
	if (!f)
		return false;
	std::vector<char> b;
	char buf[16384];
	size_t n;
	while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
		b.insert(b.end(), buf, buf + n);
	fclose(f);
	if (b.size() < 28 || rd32(b, 0) != 0x950412deu)
		return false;
	size_t count = rd32(b, 8), ids = rd32(b, 12), strs = rd32(b, 16);
	if (count > b.size() / 16 || ids + count * 8 > b.size() || strs + count * 8 > b.size())
		return false;
	for (size_t i = 0; i < count; i++)
	{
		size_t il = rd32(b, ids + i * 8), io = rd32(b, ids + i * 8 + 4);
		size_t sl = rd32(b, strs + i * 8), so = rd32(b, strs + i * 8 + 4);
		if (io > b.size() || il >= b.size() - io || so > b.size() || sl >= b.size() - so)
			return false;
		if (!il || !sl)
			continue;
		Entry e;
		size_t first = strnlen(&b[so], sl);
		e.one = to_latin1(&b[so], first);
		e.many = first < sl ? to_latin1(&b[so + first + 1], sl - first - 1) : e.one;
		g_cat[to_latin1(&b[io], strnlen(&b[io], il))] = e;      // plural entries are keyed by their singular
	}
	return true;
}

} // namespace

void sk_i18n_init(const char *data_dir)
{
	const char *lang = detect_language();
	if (!strcmp(lang, "en"))
		return;
	std::string dir = std::string("LANG/") + lang + "/";
	std::string mo = std::string(data_dir) + "/" + dir + "messages.mo";
	if (!load_mo(mo))
	{
		g_cat.clear();
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "i18n: cannot load %s, staying in English", mo.c_str());
		return;
	}
	g_dir = dir;
	g_ready = true;
	SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "i18n: '%s', %u messages", lang, (unsigned)g_cat.size());
}

const char *sk_gettext(const char *msgid)
{
	if (!g_ready || !msgid || !*msgid)
		return msgid;
	std::unordered_map<std::string, Entry>::const_iterator it = g_cat.find(msgid);
	return it == g_cat.end() ? msgid : it->second.one.c_str();
}

const char *sk_ngettext(const char *msgid, const char *msgid_plural, unsigned long n)
{
	if (g_ready)
	{
		std::unordered_map<std::string, Entry>::const_iterator it = g_cat.find(msgid);
		if (it != g_cat.end())
			return n == 1 ? it->second.one.c_str() : it->second.many.c_str();
	}
	return n == 1 ? msgid : msgid_plural;
}

const char *sk_i18n_file(const char *path)
{
	static std::string out;
	if (!g_ready || !path || !*path || *path == '/')
		return path;
	out = g_dir + (strncmp(path, "./", 2) ? path : path + 2);
	struct stat st;
	return stat(out.c_str(), &st) == 0 && S_ISREG(st.st_mode) ? out.c_str() : path;
}

const char *sk_tr(const char *en, const char *it)
{
	return strcmp(detect_language(), "it") ? en : it;
}

#endif // __ANDROID__

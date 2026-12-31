/***************************************************************************
 * Active Listening - follow the lyrics of an album as it plays.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This software is distributed on an "AS IS" basis, WITHOUT WARRANTY OF ANY
 * KIND, either express or implied.
 *
 ****************************************************************************/
#include "plugin.h"
#include "lib/configfile.h"
#include "lib/helper.h"
#include "../open_plugin.h"

#define FONT_FMT     ROCKBOX_DIR "/fonts/%d-ActiveListening.fnt"
#define WIDE_FONT    ROCKBOX_DIR "/fonts/16-GNU-Unifont.fnt"
#define CFG_FILE     "active_listening.cfg"
#define PLUGIN_NAME  "active_listening.rock"
#define PLUGIN_PATH  PLUGIN_APPS_DIR "/" PLUGIN_NAME
#define MOMENTS_FILE "/listening-moments.txt"

#if PLUGIN_BUFFER_SIZE >= 0x100000
#define MAX_RAW      (256*1024)  /* a whole album with word timing fits */
#define MAX_TEXT     (128*1024)
#else                            /* iPod Video: 512 KB for everything */
#define MAX_RAW      (128*1024)
#define MAX_TEXT     (64*1024)
#endif
#define MAX_CREDITS  56
#define MAX_PARTS    40
#define MAX_LINES    1600
#define MAX_ROWS     3200
#define MAX_ROW_LEN  200

#define MARGIN       (LCD_WIDTH >= 300 ? 16 : 10)
#define HEADER_H     (LCD_HEIGHT >= 200 ? 30 : 22)
#define HEADER_Y     (LCD_HEIGHT >= 200 ? 8 : 4)
#define FOOTER_H     12
#define VIEW_Y       HEADER_H
#define VIEW_H       (LCD_HEIGHT - HEADER_H - FOOTER_H)
#define TEXT_W       (LCD_WIDTH - 2*MARGIN)
#define ART_SIZE     (LCD_WIDTH * 2 / 5)

#define CARD_TICKS   (4*HZ)
#define BROWSE_TICKS (6*HZ)
#define TOAST_TICKS  (2*HZ)
#define VOLUME_TICKS (4*HZ)
#define NOTE_MS      3500    /* how long each credit shows */
#define LISTEN_CARD_MS 10000 /* the title card of a song without lyrics */
#define BREAK_IN_MS  600     /* the credits fill the screen this long into */
#define BREAK_OUT_MS 2000    /* a break, and make way before the singing */
#define FADE_MS      300
#define LINE_LEAD_MS 300     /* show a line just before it is sung */
#define MIN_GAP_MS   4000    /* shorter instrumental gaps are not shown */

/* ---- input ---------------------------------------------------------- */

enum {
    AL_WHEEL_FWD = LAST_ACTION_PLACEHOLDER + 1,
    AL_WHEEL_BACK,
    AL_SELECT,
    AL_SETTINGS,
    AL_TAP,
    AL_TAP_STOP,
    AL_TAP_UNDO,
    AL_TAP_QUIT,
};

/* The Eros Q has Menu, Play, Back and volume buttons around its wheel. Others
 * have one in the middle of the wheel instead (AL_MIDDLE), and some of them no
 * buttons for the volume (AL_VOLUME: an item in our menu, then the wheel) */
#if CONFIG_KEYPAD == IPOD_4G_PAD
#define AL_MIDDLE       BUTTON_SELECT
#define AL_VOLUME
#define AL_BACK_BUTTON  BUTTON_MENU
#define AL_PLAY_BUTTON  BUTTON_PLAY
#elif CONFIG_KEYPAD == SANSA_FUZE_PAD || CONFIG_KEYPAD == SANSA_E200_PAD
#define AL_MIDDLE       BUTTON_SELECT
#define AL_VOLUME
#define AL_BACK_BUTTON  BUTTON_DOWN
#define AL_PLAY_BUTTON  BUTTON_UP
#elif CONFIG_KEYPAD == FIIO_M3K_PAD
#define AL_MIDDLE       BUTTON_SELECT
#define AL_BACK_BUTTON  BUTTON_BACK
#define AL_PLAY_BUTTON  BUTTON_PLAY
#endif

#ifdef AL_MIDDLE
#define HOLD_FOR_LIST "Hold Select"
#define TAP_BUTTON    "Select"
#else
#define HOLD_FOR_LIST "Hold Menu"
#define TAP_BUTTON    "Play"
#endif
#ifdef AL_VOLUME
#define VOLUME_ITEM   "Volume",
#else
#define VOLUME_ITEM
#endif

/* In the WPS the wheel opens the playlist or sets the volume; in here it
 * browses the lyrics. */
static const struct button_mapping al_buttons[] = {
#ifdef AL_MIDDLE
    { AL_SELECT,              AL_MIDDLE|BUTTON_REL,         AL_MIDDLE },
    { ACTION_WPS_CONTEXT,     AL_MIDDLE|BUTTON_REPEAT,      AL_MIDDLE },
    { ACTION_WPS_BROWSE,      AL_BACK_BUTTON|BUTTON_REL,    AL_BACK_BUTTON },
    { AL_SETTINGS,            AL_BACK_BUTTON|BUTTON_REPEAT, AL_BACK_BUTTON },
    { ACTION_WPS_PLAY,        AL_PLAY_BUTTON|BUTTON_REL,    AL_PLAY_BUTTON },
    { ACTION_WPS_QUICKSCREEN, AL_PLAY_BUTTON|BUTTON_REPEAT, AL_PLAY_BUTTON },
#endif
#if defined(BUTTON_SCROLL_FWD) && defined(BUTTON_SCROLL_BACK)
    { AL_WHEEL_FWD,  BUTTON_SCROLL_FWD,                BUTTON_NONE },
    { AL_WHEEL_FWD,  BUTTON_SCROLL_FWD|BUTTON_REPEAT,  BUTTON_NONE },
    { AL_WHEEL_BACK, BUTTON_SCROLL_BACK,               BUTTON_NONE },
    { AL_WHEEL_BACK, BUTTON_SCROLL_BACK|BUTTON_REPEAT, BUTTON_NONE },
#endif
    LAST_ITEM_IN_LIST__NEXTLIST(CONTEXT_WPS)
};

/* While tapping along, buttons count when they go down, not when released */
#ifdef BUTTON_NEXT
#define AL_NEXT_BUTTON  BUTTON_NEXT
#define AL_PREV_BUTTON  BUTTON_PREV
#else
#define AL_NEXT_BUTTON  BUTTON_RIGHT
#define AL_PREV_BUTTON  BUTTON_LEFT
#endif
#ifndef AL_MIDDLE
#define AL_BACK_BUTTON  BUTTON_BACK
#define AL_PLAY_BUTTON  BUTTON_PLAY
#endif

static const struct button_mapping tap_buttons[] = {
    { AL_TAP,      AL_PLAY_BUTTON, BUTTON_NONE },
#ifdef AL_MIDDLE
    { AL_TAP,      AL_MIDDLE,      BUTTON_NONE },
#endif
    { AL_TAP_STOP, AL_NEXT_BUTTON, BUTTON_NONE },
    { AL_TAP_UNDO, AL_PREV_BUTTON, BUTTON_NONE },
    { AL_TAP_QUIT, AL_BACK_BUTTON, BUTTON_NONE },
    LAST_ITEM_IN_LIST__NEXTLIST(CONTEXT_WPS)
};

static bool tapping;            /* the listener is timing the lyrics */

static const struct button_mapping *al_context(int context)
{
    (void)context;
    return tapping ? tap_buttons : al_buttons;
}

/* ---- settings ------------------------------------------------------- */

static int  cfg_size = 0;                   /* 0: the theme's own font */
static bool cfg_tint = false;               /* false: the theme's colours */
static bool cfg_light = true;
enum { BREAKS_ALL, BREAKS_CREDITS, BREAKS_NONE };
static int  cfg_show = BREAKS_ALL;            /* during instrumental breaks */
static bool cfg_asked = false;              /* offered to add a menu entry */

static const int lyric_px[] = { 0, 18, 23, 29 };

static struct configdata config[] = {
    { TYPE_INT,  0, 3, { .int_p = &cfg_size },   "lyrics font",    NULL },
    { TYPE_BOOL, 0, 1, { .bool_p = &cfg_tint },  "album background", NULL },
    { TYPE_BOOL, 0, 1, { .bool_p = &cfg_light }, "keep screen on", NULL },
    { TYPE_BOOL, 0, 1, { .bool_p = &cfg_asked }, "menu entry offered", NULL },
    { TYPE_INT,  0, 2, { .int_p = &cfg_show },   "show in breaks", NULL },
};

/* ---- lyrics --------------------------------------------------------- */

struct line {
    long time;          /* ms, or -1 when the lyrics are not timed */
    int  text;          /* offset into text_buf */
    int  y, h;          /* position in the scrolling column */
    short row, nrows;
};

struct row {
    int   start;        /* offset into text_buf */
    short len;
};

enum lyric_kind { LYR_NONE, LYR_INSTRUMENTAL, LYR_PLAIN, LYR_SYNCED };

static char raw_buf[MAX_RAW + 1];           /* file as read, never modified */
static int  raw_len;
static char text_buf[MAX_TEXT];
static int  text_used;
static struct line lines[MAX_LINES];
static int  nlines;
static struct row rows[MAX_ROWS];
static int  nrows;
static int  column_h;
static enum lyric_kind kind;
static int  offset_ms;                      /* > 0: show lyrics earlier */
static char lyric_path[MAX_PATH];

/* ---- fonts, colours, art -------------------------------------------- */

static int font_theme, font_small, font_lyric, font_active;
static int loaded_small = -1, loaded_lyric = -1;
static int loaded_wide = -1;                /* -2: not available */

struct rgb { int r, g, b; };
static const struct rgb white = { 255, 255, 255 }, black = { 0, 0, 0 };
static const struct rgb default_tint = { 58, 66, 96 };
static struct rgb tint;                     /* from the album cover */
static struct rgb col_bg, col_text, col_accent;     /* in use */
static fb_data art_pixels[ART_SIZE * ART_SIZE];
static struct bitmap art;
static bool have_art;
static char art_key[MAX_PATH * 2];
static unsigned char *work_buf;
static size_t work_size;

/* ---- playback state ------------------------------------------------- */

static struct {
    char path[MAX_PATH];
    char title[128], artist[128], album[128];
    int  number, total;
    long length, elapsed;
    bool paused;
} track;

static bool show_credits;       /* the credits page is open */
static int  credits_scroll, credits_height;
static bool show_queue;         /* the list of songs is open */
static int  queue_at;           /* selected song, counted from 0 */
static bool queue_loading;      /* some titles still have to be read */
static bool finished;           /* playback ran out while we were watching */
static long finished_since;     /* tick */
static long card_since;         /* tick the song started at */
static long card_until;         /* tick; 0 = no title card */
static bool browsing;
static int  browse_line;
static long browse_until;
static long seek_to = -1;       /* >= 0 while fast forwarding or rewinding */
static long seek_step;
#ifdef AL_VOLUME
static long volume_until;       /* tick; the wheel sets the volume until then */
#endif
static int  tap_line;           /* the next line to be tapped */
static long tap_stop[MAX_LINES];    /* when the singing stops after a line, or -1 */
static int  scroll_fp = -1;     /* scroll position, 1/16 pixel; -1 = snap */
static long listened_ticks;
static int  moments;
static char toast[64];
static long toast_until;

static void show_toast(const char *msg)
{
    rb->strlcpy(toast, msg, sizeof(toast));
    toast_until = *rb->current_tick + TOAST_TICKS;
}

/* ======================================================================
 * Lyrics: loading and parsing
 * ====================================================================== */

static bool is_digit(char c) { return c >= '0' && c <= '9'; }

/* "mm:ss", "mm:ss.xx" or "mm:ss:xx", closed by `close`.
 * Returns the character after `close`, or NULL. */
static const char *parse_time(const char *p, char close, long *ms)
{
    long min = 0, sec = 0, frac = 0, scale = 100;

    if (!is_digit(*p))
        return NULL;
    while (is_digit(*p))
    {
        if (min > 5999)
            return NULL;
        min = min * 10 + (*p++ - '0');
    }
    if (*p++ != ':' || !is_digit(*p))
        return NULL;
    while (is_digit(*p))
    {
        if (sec > 5999)
            return NULL;
        sec = sec * 10 + (*p++ - '0');
    }
    if (*p == '.' || *p == ':')
    {
        p++;
        while (is_digit(*p))
        {
            frac += (*p++ - '0') * scale;
            scale /= 10;
        }
    }
    if (*p != close)
        return NULL;
    *ms = (min * 60 + sec) * 1000 + frac;
    return p + 1;
}

static bool valid_utf8(const unsigned char *s, int len)
{
    int i = 0;
    while (i < len)
    {
        int extra = s[i] < 0x80 ? 0 : (s[i] & 0xE0) == 0xC0 ? 1 :
                    (s[i] & 0xF0) == 0xE0 ? 2 : (s[i] & 0xF8) == 0xF0 ? 3 : -1;
        if (extra < 0 || i + extra >= len + (extra == 0))
            return false;
        i++;
        while (extra--)
            if ((s[i++] & 0xC0) != 0x80)
                return false;
    }
    return true;
}

/* Store one line of text without outer blanks and <mm:ss.xx> word times */
static int store_text(const char *s, const char *end, bool utf8)
{
    int start = text_used;
    char *out = text_buf + text_used;
    char *limit = text_buf + sizeof(text_buf) - 1;
    char *base = out;
    long time;

    while (s < end && (*s == ' ' || *s == '\t'))
        s++;
    if (!utf8)  /* legacy file: use the player's codepage, else Western */
    {
        int cp = rb->global_settings->default_codepage;
        int len = MIN(end - s, (limit - out) / 3);
        if (len > 0)
            out = (char *)rb->iso_decode((const unsigned char *)s,
                                         (unsigned char *)out,
                                         cp == UTF_8 ? WIN_1252 : cp, len);
        s = end;
    }
    while (s < end && out < limit)
    {
        const char *after = *s == '<' ? parse_time(s + 1, '>', &time) : NULL;
        if (after && after <= end)
        {
            s = after;
            continue;
        }
        *out++ = *s == '\t' ? ' ' : *s;
        s++;
    }
    while (out > base && out[-1] == ' ')
        out--;
    *out++ = '\0';
    text_used = out - text_buf;
    return start;
}

static bool add_line(long time, int text)
{
    if (nlines >= MAX_LINES)
        return false;
    lines[nlines].time = time;
    lines[nlines].text = text;
    nlines++;
    return true;
}

static bool is_blank(int i) { return text_buf[lines[i].text] == '\0'; }

/* "[key:value]" header; returns true if the line was one */
static bool parse_header(const char *p, const char *end)
{
    const char *v;

    if (*p != '[')
        return false;
    for (v = p + 1; v < end && ((*v >= 'a' && *v <= 'z') ||
                                (*v >= 'A' && *v <= 'Z') || *v == '#'); v++);
    if (v == p + 1 || v >= end || *v != ':')
        return false;
    v++;
    while (v < end && *v == ' ')
        v++;
    if (!rb->strncasecmp(p, "[offset:", 8))
        offset_ms = rb->atoi(*v == '+' ? v + 1 : v);
    else if (!rb->strncasecmp(p, "[au:", 4) &&
             !rb->strncasecmp(v, "instrumental", 12))
        kind = LYR_INSTRUMENTAL;
    return true;
}

static void parse_lyrics(void)
{
    const char *p = raw_buf, *eof = raw_buf + raw_len;
    bool utf8, synced = false;
    int i, j, n;

    nlines = text_used = 0;
    if (raw_len >= 3 && !rb->memcmp(p, "\xEF\xBB\xBF", 3))
        p += 3;
    utf8 = valid_utf8((const unsigned char *)p, eof - p);

    while (p < eof)
    {
        const char *end = p, *next, *after;
        long times[16];
        int ntimes = 0, text;

        while (end < eof && *end != '\n' && *end != '\r')
            end++;
        next = end;
        if (next < eof && *next == '\r')
            next++;
        if (next < eof && *next == '\n')
            next++;

        while (p < end && *p == '[' && ntimes < (int)ARRAYLEN(times) &&
               (after = parse_time(p + 1, ']', &times[ntimes])) && after <= end)
        {
            ntimes++;
            p = after;
        }
        if (ntimes > 0 || !parse_header(p, end))
        {
            text = store_text(p, end, utf8);
            if (ntimes == 0)
                add_line(-1, text);
            else
                synced = true;
            for (i = 0; i < ntimes; i++)
                add_line(times[i], text);
        }
        p = next;
    }

    if (synced)
    {
        /* drop untimed leftovers, then sort (files are nearly sorted) */
        for (i = n = 0; i < nlines; i++)
            if (lines[i].time >= 0)
                lines[n++] = lines[i];
        nlines = n;
        for (i = 1; i < nlines; i++)
        {
            struct line tmp = lines[i];
            for (j = i; j > 0 && lines[j-1].time > tmp.time; j--)
                lines[j] = lines[j-1];
            lines[j] = tmp;
        }
        /* keep blank lines only where they mark a real instrumental gap */
        for (i = n = 0; i < nlines; i++)
        {
            if (is_blank(i))
            {
                long until = i + 1 < nlines ? lines[i+1].time : track.length;
                if (until - lines[i].time < MIN_GAP_MS ||
                    (n > 0 && is_blank(n - 1)))
                    continue;
            }
            lines[n++] = lines[i];
        }
        nlines = n;
        /* count the listener in when the song has an intro */
        if (nlines > 0 && nlines < MAX_LINES && !is_blank(0) &&
            lines[0].time >= MIN_GAP_MS)
        {
            rb->memmove(&lines[1], &lines[0], nlines * sizeof(lines[0]));
            nlines++;
            lines[0].time = 0;
            lines[0].text = store_text("", "", true);
        }
    }
    else
    {
        /* trim leading, trailing and repeated blank lines */
        for (i = n = 0; i < nlines; i++)
            if (!is_blank(i) || (n > 0 && !is_blank(n - 1)))
                lines[n++] = lines[i];
        while (n > 0 && is_blank(n - 1))
            n--;
        nlines = n;
    }

    for (i = 0; i < nlines && is_blank(i); i++);
    if (i < nlines)
        kind = synced ? LYR_SYNCED : LYR_PLAIN;
}

/* Our own font covers Latin, Greek and Cyrillic. For anything else use
 * Unifont from the Rockbox font package, or else the theme's font. */
static int font_for(const char *text, int len, int font)
{
    int i;
    for (i = 0; i < len; i++)
    {
        /* lead bytes: D4..DF = U+0500..07FF, E0..FF = U+0800 and up;
         * E1 and E2 hold Vietnamese, extended Greek and punctuation */
        unsigned char c = text[i];
        if (c >= 0xD4 && c != 0xE1 && c != 0xE2)
        {
            if (loaded_wide == -1)
                loaded_wide = rb->file_exists(WIDE_FONT) ?
                              rb->font_load(WIDE_FONT) : -2;
            return loaded_wide >= 0 ? loaded_wide : font_theme;
        }
    }
    return font;
}

static int text_width(const char *s, int len, int font)
{
    char tmp[MAX_ROW_LEN + 1];
    int w = 0;
    len = MIN(len, MAX_ROW_LEN);
    rb->memcpy(tmp, s, len);
    tmp[len] = '\0';
    rb->font_getstringsize((unsigned char *)tmp, &w, NULL, font);
    return w;
}

static int char_len(const char *s)
{
    int n = 1;
    while (((unsigned char)s[n] & 0xC0) == 0x80)
        n++;
    return n;
}

/* How many bytes of s fit in `width`, breaking at a space if possible */
static int fit_text(const char *s, int width, int font)
{
    int len = 0, last_space = 0;
    while (s[len])
    {
        int n = char_len(s + len);
        if (len + n > MAX_ROW_LEN || text_width(s, len + n, font) > width)
            return last_space ? last_space : MAX(len, n);
        len += n;
        if (s[len] == ' ' || s[len] == '\0')
            last_space = len;
    }
    return len;
}

static void layout_lyrics(void)
{
    int fh, gap, i, y = 0;

    font_active = font_for(text_buf, text_used, font_lyric);
    fh = rb->font_get(font_active)->height;
    gap = fh / 2;
    nrows = 0;

    for (i = 0; i < nlines; i++)
    {
        struct line *l = &lines[i];
        const char *s = text_buf + l->text;

        l->row = nrows;
        while (*s && nrows < MAX_ROWS)
        {
            int n = fit_text(s, TEXT_W, font_active);
            rows[nrows].start = s - text_buf;
            rows[nrows].len = n;
            nrows++;
            s += n;
            while (*s == ' ')
                s++;
        }
        l->nrows = nrows - l->row;
        l->y = y;
        /* a break is only three dots: no need for a whole empty line */
        l->h = l->nrows > 0 ? l->nrows * fh : kind == LYR_SYNCED ? MAX(fh / 2, 8) : fh;
        if (kind == LYR_PLAIN)  /* verses, not separate lines */
            y += is_blank(i) ? fh / 2 : l->h + 2;
        else
            y += l->h + gap;
    }
    column_h = y;
    scroll_fp = -1;
}

static bool read_lyrics(const char *ext)
{
    char *dot;
    int fd;

    rb->strlcpy(lyric_path, track.path, sizeof(lyric_path));
    dot = rb->strrchr(lyric_path, '.');
    if (!dot || dot + rb->strlen(ext) >= lyric_path + sizeof(lyric_path))
        return false;
    rb->strcpy(dot, ext);

    fd = rb->open(lyric_path, O_RDONLY);
    if (fd < 0)
        return false;
    raw_len = rb->read(fd, raw_buf, MAX_RAW);
    rb->close(fd);
    if (raw_len <= 0)
        return false;
    raw_buf[raw_len] = '\0';
    parse_lyrics();
    return kind != LYR_NONE;
}

static void load_lyrics(void)
{
    kind = LYR_NONE;
    offset_ms = 0;
    nlines = nrows = column_h = 0;
    if (!read_lyrics(".lrc") && !read_lyrics(".txt"))
        lyric_path[0] = '\0';
    layout_lyrics();
}

/* Write the timing offset back into the .lrc file */
static void save_offset(void)
{
    char tmp[MAX_PATH + 4];
    const char *p = raw_buf, *eof = raw_buf + raw_len;
    bool ok = true;
    int fd;

    if (raw_len >= MAX_RAW)     /* we may not hold the whole file */
    {
        show_toast("Lyrics file too big to update");
        return;
    }
    rb->snprintf(tmp, sizeof(tmp), "%s.tmp", lyric_path);
    fd = rb->open(tmp, O_WRONLY|O_CREAT|O_TRUNC, 0666);
    if (fd < 0)
    {
        show_toast("Could not save timing");
        return;
    }
    if (raw_len >= 3 && !rb->memcmp(p, "\xEF\xBB\xBF", 3))
    {
        ok = rb->write(fd, p, 3) == 3;
        p += 3;
    }
    if (offset_ms != 0)
        ok = rb->fdprintf(fd, "[offset:%d]\n", offset_ms) > 0 && ok;
    while (p < eof && ok)
    {
        const char *next = p;
        while (next < eof && *next != '\n')
            next++;
        if (next < eof)
            next++;
        if (rb->strncasecmp(p, "[offset:", 8))
            ok = rb->write(fd, p, next - p) == next - p;
        p = next;
    }
    if (rb->close(fd) < 0)
        ok = false;
    if (ok)
    {
        rb->remove(lyric_path);
        ok = rb->rename(tmp, lyric_path) >= 0;
    }
    else
        rb->remove(tmp);
    show_toast(ok ? "Timing saved" : "Could not save timing");
}

/* ======================================================================
 * Credits: "album.credits" next to the songs, written by rblyrics
 * ====================================================================== */

static struct {
    char buf[8 * 1024];
    int  used;
    struct { short role, names; } line[MAX_CREDITS];
    int  nlines;
    char title[128], artist[128], album[128], year[8], label[64];
    int  part, parts;           /* song within a whole-album file */
    long start, next;           /* ms where this part starts and ends */
    struct { long start; char title[72]; } song[MAX_PARTS];
} credits;

/* MusicBrainz writes U+2010 for a hyphen, which many fonts do not have */
static void plain_hyphens(char *s)
{
    char *out = s;
    while (*s)
    {
        if (!rb->memcmp(s, "\xE2\x80\x90", MIN(3, rb->strlen(s))) && s[1] && s[2])
        {
            *out++ = '-';
            s += 3;
        }
        else
            *out++ = *s++;
    }
    *out = '\0';
}

static int keep_credit_text(const char *text)
{
    int at = credits.used;
    size_t room = sizeof(credits.buf) - at;
    rb->strlcpy(credits.buf + at, text, room);
    plain_hyphens(credits.buf + at);
    credits.used += rb->strlen(credits.buf + at) + 1;
    credits.used = MIN(credits.used, (int)sizeof(credits.buf) - 1);
    return at;
}

/* Read the section "[start ms|file name]" that covers `elapsed` */
static void load_credits(long elapsed)
{
    static char line[1024];
    char path[MAX_PATH], stem[MAX_PATH], *p;
    bool wanted = false, listed = false;
    int fd;

    rb->memset(&credits, 0, sizeof(credits));
    credits.next = -1;
    rb->strlcpy(path, track.path, sizeof(path));
    p = rb->strrchr(path, '/');
    if (!p)
        return;
    rb->strlcpy(stem, p + 1, sizeof(stem));
    rb->strlcpy(p + 1, "album.credits", sizeof(path) - (p + 1 - path));
    p = rb->strrchr(stem, '.');
    if (p)
        *p = '\0';

    fd = rb->open(path, O_RDONLY);
    if (fd < 0)
        return;
    while (rb->read_line(fd, line, sizeof(line)) > 0)
    {
        if (line[0] == '[')
        {
            char *name = rb->strchr(line, '|'), *end = rb->strrchr(line, ']');
            long start;
            wanted = listed = false;
            if (!name || !end || end < name)
                continue;
            *end = '\0';
            if (rb->strcmp(name + 1, stem))
                continue;
            start = rb->atoi(line + 1);
            if (credits.parts >= MAX_PARTS)
                break;
            credits.song[credits.parts].start = start;
            credits.parts++;
            listed = true;
            if (start <= elapsed || credits.parts == 1)
            {
                wanted = true;
                credits.part = credits.parts;
                credits.start = credits.parts == 1 ? 0 : start;
                credits.used = credits.nlines = 0;
                credits.title[0] = credits.year[0] = credits.label[0] = '\0';
            }
            else if (credits.next < 0)
                credits.next = start;
        }
        else if (listed && !rb->strncmp(line, "@title\t", 7))
        {
            plain_hyphens(line + 7);
            rb->strlcpy(credits.song[credits.parts-1].title, line + 7,
                        sizeof(credits.song[0].title));
            if (wanted)
                rb->strlcpy(credits.title, line + 7, sizeof(credits.title));
        }
        else if (wanted && (p = rb->strchr(line, '\t')))
        {
            *p++ = '\0';
            if (!rb->strcmp(line, "@artist"))
                rb->strlcpy(credits.artist, p, sizeof(credits.artist));
            else if (!rb->strcmp(line, "@album"))
                rb->strlcpy(credits.album, p, sizeof(credits.album));
            else if (!rb->strcmp(line, "@year"))
                rb->strlcpy(credits.year, p, sizeof(credits.year));
            else if (!rb->strcmp(line, "@label"))
                rb->strlcpy(credits.label, p, sizeof(credits.label));
            else if (line[0] != '@' && credits.nlines < MAX_CREDITS &&
                     credits.used < (int)sizeof(credits.buf) - 256)
            {
                credits.line[credits.nlines].role = keep_credit_text(line);
                credits.line[credits.nlines].names = keep_credit_text(p);
                credits.nlines++;
            }
        }
    }
    rb->close(fd);

    if (credits.parts > 1 && credits.title[0])
    {
        /* one file holds the whole album: show the song, not the file */
        rb->strlcpy(track.title, credits.title, sizeof(track.title));
        if (credits.artist[0])
            rb->strlcpy(track.artist, credits.artist, sizeof(track.artist));
        if (credits.album[0])
            rb->strlcpy(track.album, credits.album, sizeof(track.album));
        track.number = credits.part;
        track.total = credits.parts;
    }
}

static const char *credit_role(int i)
{
    return credits.buf + credits.line[i].role;
}

static const char *credit_names(int i)
{
    return credits.buf + credits.line[i].names;
}

/* Besides credits there are sentences to read, which rblyrics adds as
 * "story<TAB>text" and so on. NULL if line i is a plain credit. */
static const char *story_label(int i)
{
    static const char * const kinds[][2] = {
        { "story",  "from Wikipedia" },
        { "link",   "in your library" },
        { "before", "about the album" },
        { "after",  LCD_WIDTH >= 220 ? "what happened next (Wikipedia)" :
                                       "next (Wikipedia)" },
    };
    unsigned k;
    for (k = 0; k < ARRAYLEN(kinds); k++)
        if (!rb->strcmp(credit_role(i), kinds[k][0]))
            return kinds[k][1];
    return NULL;
}

static bool is_story(int i)
{
    return story_label(i) != NULL;
}

/* The n-th line about what became of the album; -1 if there are not that many */
static int nth_after(int n)
{
    int i;
    for (i = 0; i < credits.nlines; i++)
        if (!rb->strcmp(credit_role(i), "after") && n-- == 0)
            return i;
    return -1;
}

static int count_credits(bool stories)
{
    int i, count = 0;
    if (cfg_show == BREAKS_NONE || (stories && cfg_show == BREAKS_CREDITS))
        return 0;
    for (i = 0; i < credits.nlines; i++)
        count += credit_role(i)[0] && is_story(i) == stories;
    return count;
}

/* The n-th story, or credit that has a role; -1 if there are not that many */
static int nth_of(int n, bool stories)
{
    int i;
    if (n >= count_credits(stories))
        return -1;
    for (i = 0; i < credits.nlines; i++)
        if (credit_role(i)[0] && is_story(i) == stories && n-- == 0)
            return i;
    return -1;
}

/* The n-th credit, going round; -1 if there are none */
static int nth_credit(int n)
{
    int count = count_credits(false);
    return count ? nth_of(n % count, false) : -1;
}

/* The same as "role: names"; false if there are none */
static bool credit_note(int n, char *buf, size_t size)
{
    int i = nth_credit(n);
    if (i >= 0)
        rb->snprintf(buf, size, "%s: %s", credit_role(i), credit_names(i));
    return i >= 0;
}

/* ======================================================================
 * Album art and colours
 * ====================================================================== */

/* Find the cover's dominant hue, favouring colourful pixels, and make it dark
 * enough for white text. */
static void tint_from_art(void)
{
    struct { long r, g, b, weight; } hues[12], *best = hues;
    int i, n = art.width * art.height, peak;

    rb->memset(hues, 0, sizeof(hues));
    for (i = 0; i < n; i += 3)
    {
        unsigned px = FB_UNPACK_SCALAR_LCD(art_pixels[i]);
        int r = RGB_UNPACK_RED(px), g = RGB_UNPACK_GREEN(px);
        int b = RGB_UNPACK_BLUE(px);
        int hi = MAX(r, MAX(g, b)), range = hi - MIN(r, MIN(g, b));
        int hue = 0, weight = 1 + range / 4;    /* hue: 0..1535 */

        if (range > 0)
        {
            if (hi == r)
                hue = 256 * (g - b) / range + (g < b ? 1536 : 0);
            else if (hi == g)
                hue = 256 * (b - r) / range + 512;
            else
                hue = 256 * (r - g) / range + 1024;
        }
        hue = MIN(hue / 128, 11);
        hues[hue].r += r * weight;
        hues[hue].g += g * weight;
        hues[hue].b += b * weight;
        hues[hue].weight += weight;
    }
    for (i = 1; i < 12; i++)
        if (hues[i].weight > best->weight)
            best = &hues[i];
    if (best->weight == 0)
        return;
    tint.r = best->r / best->weight;
    tint.g = best->g / best->weight;
    tint.b = best->b / best->weight;
    peak = MAX(MAX(tint.r, tint.g), MAX(tint.b, 1));
    tint.r = tint.r * 110 / peak;
    tint.g = tint.g * 110 / peak;
    tint.b = tint.b * 110 / peak;
}

static void load_art(struct mp3entry *id3)
{
    const int format = FORMAT_NATIVE|FORMAT_RESIZE|FORMAT_KEEP_ASPECT|
                       FORMAT_DITHER;
    char path[MAX_PATH], key[sizeof(art_key)], *slash;
    int ret = 0;

    /* the same folder and album share a cover: decode it only once */
    rb->strlcpy(key, id3->path, MAX_PATH);
    slash = rb->strrchr(key, '/');
    if (slash)
        *slash = '\0';
    rb->strlcat(key, "|", sizeof(key));
    rb->strlcat(key, track.album, sizeof(key));
    if (!rb->strcmp(key, art_key))
        return;
    rb->strcpy(art_key, key);

    have_art = false;
    tint = default_tint;
    rb->memset(&art, 0, sizeof(art));
    art.width = art.height = ART_SIZE;
    art.data = work_buf;

    if (rb->search_albumart_files(id3, "", path, sizeof(path)))
    {
        const char *ext = rb->strrchr(path, '.');
        if (ext && !rb->strcasecmp(ext, ".bmp"))
            ret = rb->read_bmp_file(path, &art, work_size, format, NULL);
        else
            ret = rb->read_jpeg_file(path, &art, work_size, format, NULL);
    }
    else if (id3->has_embedded_albumart && id3->albumart.type == AA_TYPE_JPG)
    {
        int fd = rb->open(id3->path, O_RDONLY);
        if (fd >= 0)
        {
            if (rb->lseek(fd, id3->albumart.pos, SEEK_SET) >= 0)
                ret = rb->read_jpeg_fd(fd, &art, work_size, format, NULL);
            rb->close(fd);
        }
    }
    if (ret > 0 && art.width > 0 && art.height > 0 &&
        art.width <= ART_SIZE && art.height <= ART_SIZE)
    {
        rb->memcpy(art_pixels, work_buf,
                   art.width * art.height * sizeof(fb_data));
        art.data = (unsigned char *)art_pixels;
        have_art = true;
        tint_from_art();
    }
}

static struct rgb unpack(int native)
{
    unsigned px = FB_UNPACK_SCALAR_LCD(FB_SCALARPACK(native));
    struct rgb c = { RGB_UNPACK_RED(px), RGB_UNPACK_GREEN(px),
                     RGB_UNPACK_BLUE(px) };
    return c;
}

static int contrast(struct rgb a, struct rgb b)
{
    int d = (a.r - b.r) * 30 + (a.g - b.g) * 59 + (a.b - b.b) * 11;
    return (d < 0 ? -d : d) / 100;
}

/* Take the colours from the current theme, or from the album cover */
static void choose_colours(void)
{
    if (cfg_tint)
    {
        col_bg = tint;
        col_text = col_accent = white;
        return;
    }
    col_bg = unpack(rb->global_settings->bg_color);
    col_text = unpack(rb->global_settings->fg_color);
    /* themes with a wallpaper may leave these two too close to read */
    if (contrast(col_bg, col_text) < 90)
        col_text = contrast(col_bg, white) > contrast(col_bg, black) ?
                   white : black;
    /* the selected list item is usually where a theme shows its accent */
    col_accent = unpack(rb->global_settings->lst_color);
    if (contrast(col_bg, col_accent) < 50)
        col_accent = unpack(rb->global_settings->lss_color);
    if (contrast(col_bg, col_accent) < 50)
        col_accent = col_text;
}

/* Background colour of a screen row: plain for the theme, and falling off
 * towards black for album colours */
static struct rgb backdrop_at(int y)
{
    int k = cfg_tint ? 256 - y * 200 / LCD_HEIGHT : 256;
    struct rgb c = { col_bg.r * k / 256, col_bg.g * k / 256,
                     col_bg.b * k / 256 };
    return c;
}

/* `c` laid over the background with the given strength, 0..256 */
static unsigned blend(struct rgb c, int strength, int y)
{
    struct rgb bg = backdrop_at(MAX(0, MIN(y, LCD_HEIGHT - 1)));
    return LCD_RGBPACK(bg.r + (c.r - bg.r) * strength / 256,
                       bg.g + (c.g - bg.g) * strength / 256,
                       bg.b + (c.b - bg.b) * strength / 256);
}

static unsigned ink(int strength, int y)
{
    return blend(col_text, strength, y);
}

/* ======================================================================
 * Drawing
 * ====================================================================== */

/* The gradient, dithered so that it does not band. The pattern repeats every
 * four pixels, so a row is quick to make and needs no full-screen buffer. */
static void draw_gradient(void)
{
    static const unsigned char bayer[4][4] = {
        { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 }
    };
    static fb_data row[LCD_WIDTH];
    const struct rgb *t = &col_bg;
    int x, y;

    for (y = 0; y < LCD_HEIGHT; y++)
    {
        /* 24.8 fixed point; a display step is 8 for red and blue, 4 for green */
        int k = 256 - y * 200 / LCD_HEIGHT;
        for (x = 0; x < 4; x++)
        {
            int d = bayer[y & 3][x];
            int r = (t->r * k + d * 128) >> 8;
            int g = (t->g * k + d * 64) >> 8;
            int b = (t->b * k + d * 128) >> 8;
            row[x] = FB_RGBPACK(MIN(r, 255), MIN(g, 255), MIN(b, 255));
        }
        for (; x < LCD_WIDTH; x++)
            row[x] = row[x - 4];
        rb->lcd_bitmap(row, 0, y, LCD_WIDTH, 1);
    }
}

static void draw_background(void)
{
    choose_colours();
    rb->lcd_set_viewport(NULL);
    rb->lcd_set_drawmode(DRMODE_SOLID);
    if (cfg_tint)
        draw_gradient();
    else
    {
        rb->lcd_set_foreground(ink(0, 0));
        rb->lcd_fillrect(0, 0, LCD_WIDTH, LCD_HEIGHT);
    }
    rb->lcd_set_drawmode(DRMODE_FG);    /* blend text over the gradient */
}

/* One line of text, cut with "..." if it is wider than `width` */
static void draw_clipped(int x, int y, int width, const char *s, int font,
                         unsigned colour)
{
    char tmp[MAX_ROW_LEN + 4];
    int len = rb->strlen(s);

    font = font_for(s, len, font);
    if (len > MAX_ROW_LEN || text_width(s, len, font) > width)
    {
        int dots = text_width("...", 3, font), n = 0;
        while (s[n])
        {
            int c = char_len(s + n);
            if (n + c > MAX_ROW_LEN || text_width(s, n + c, font) > width - dots)
                break;
            n += c;
        }
        rb->memcpy(tmp, s, n);
        rb->strcpy(tmp + n, "...");
        s = tmp;
    }
    rb->lcd_setfont(font);
    rb->lcd_set_foreground(colour);
    rb->lcd_putsxy(x, y, (const unsigned char *)s);
}

/* Wrapped text, at most max_rows rows; returns the y below it */
static int draw_wrapped(int x, int y, int width, int max_rows, const char *s,
                        int font, unsigned colour)
{
    int fh;

    font = font_for(s, rb->strlen(s), font);
    fh = rb->font_get(font)->height;
    while (*s && max_rows > 0)
    {
        char tmp[MAX_ROW_LEN + 1];
        int n = fit_text(s, width, font);
        if (max_rows == 1)
        {
            draw_clipped(x, y, width, s, font, colour);
            return y + fh;
        }
        rb->memcpy(tmp, s, n);
        tmp[n] = '\0';
        draw_clipped(x, y, width, tmp, font, colour);
        y += fh;
        max_rows--;
        s += n;
        while (*s == ' ')
            s++;
    }
    return y;
}

static void time_text(char *buf, size_t size, long ms)
{
    rb->snprintf(buf, size, "%ld:%02ld", ms / 60000, ms / 1000 % 60);
}

/* ---- the queue: what is playing before and after this song ------------
 * A file that holds a whole album is listed as the songs inside it. */

static int queue_parts(void) { return MAX(credits.parts, 1); }

static int queue_length(void)
{
    return rb->playlist_amount() + queue_parts() - 1;
}

/* The song that is playing */
static int queue_current(void)
{
    return rb->playlist_get_display_index() - 1 + MAX(credits.part - 1, 0);
}

/* Place in the playlist of the n-th song; *part is its place in the file that
 * is playing, or -1 if it is another file. */
static int queue_find(int n, int *part)
{
    int file = rb->playlist_get_display_index() - 1;

    *part = -1;
    if (n >= file + queue_parts())
        n -= queue_parts() - 1;
    else if (n >= file)
    {
        *part = n - file;
        n = file;
    }
    return (n + rb->playlist_get_first_index(NULL)) % MAX(rb->playlist_amount(), 1);
}

/* Title from the file's tags. Reading those takes a moment, so only one is
 * read per frame, and the file name stands in until then. */
static const char *queue_title(int n)
{
    static struct { int index; uint32_t file; char title[96]; } cache[16];
    static struct playlist_track_info info;
    static struct mp3entry id3;
    char *name, *dot;
    int part, index = queue_find(n, &part), slot = index % ARRAYLEN(cache), fd;
    uint32_t file = 5381;

    if (part >= 0 && credits.parts > 1)
        return credits.song[part].title;
    if (rb->playlist_get_track_info(NULL, index, &info) < 0)
        return "";
    for (name = info.filename; *name; name++)
        file = file * 33 + (unsigned char)*name;
    if (cache[slot].index == index + 1 && cache[slot].file == file)
        return cache[slot].title;

    name = rb->strrchr(info.filename, '/');
    name = name ? name + 1 : info.filename;
    if (!queue_loading)
    {
        queue_loading = true;
        cache[slot].index = index + 1;
        cache[slot].file = file;
        fd = rb->open(info.filename, O_RDONLY);
        if (fd >= 0)
        {
            if (rb->get_metadata(&id3, fd, info.filename) &&
                id3.title && id3.title[0])
                name = id3.title;
            rb->close(fd);
        }
        if (name != id3.title && (dot = rb->strrchr(name, '.')))
            *dot = '\0';
        rb->strlcpy(cache[slot].title, name, sizeof(cache[slot].title));
        plain_hyphens(cache[slot].title);
        return cache[slot].title;
    }
    dot = rb->strrchr(name, '.');
    if (dot)
        *dot = '\0';
    return name;
}

static void draw_queue(void)
{
    int fh = rb->font_get(font_lyric)->height + 5, rows = VIEW_H / fh;
    int sh = rb->font_get(font_small)->height;
    int n = queue_length(), first, i, now = queue_current();

    queue_loading = false;
    queue_at = MAX(0, MIN(queue_at, n - 1));
    first = MAX(0, MIN(queue_at - rows / 2, n - rows));
    for (i = first; i < n && i < first + rows; i++)
    {
        int y = VIEW_Y + (i - first) * fh;
        char number[12];
        if (i == now)
        {
            rb->lcd_set_foreground(blend(col_accent, 230, y));
            rb->lcd_fillrect(MARGIN - 9, y + 4, 3, fh - 10);
        }
        rb->snprintf(number, sizeof(number), "%d", i + 1);
        draw_clipped(MARGIN, y + (fh - 5 - sh) / 2, 28, number, font_small,
                     ink(110, y));
        draw_clipped(MARGIN + 30, y, TEXT_W - 30, queue_title(i), font_lyric,
                     i == queue_at ? blend(col_accent, 256, y) :
                     ink(i == now ? 250 : 170, y));
    }
}

static void draw_footer(long pos)
{
    int y = LCD_HEIGHT - 7, w = 0;

    if (track.length > 0)
        w = (long long)pos * TEXT_W / track.length;
    rb->lcd_set_foreground(ink(56, y));
    rb->lcd_fillrect(MARGIN, y, TEXT_W, 3);
    rb->lcd_set_foreground(blend(col_accent, 230, y));
    rb->lcd_fillrect(MARGIN, y, MIN(w, TEXT_W), 3);
}

static void draw_header(long pos)
{
    char right[32];
    int y = HEADER_Y, w;

    if (show_queue)
        rb->snprintf(right, sizeof(right), "Queue %d/%d", queue_at + 1,
                     queue_length());
    else if (tapping)
        rb->strcpy(right, "Tap Along");
    else if (show_credits)
        rb->strcpy(right, "Credits");
    else if (browsing && kind == LYR_SYNCED)
    {
        rb->strcpy(right, "Play: ");
        time_text(right + 6, sizeof(right) - 6,
                    MAX(0, lines[browse_line].time - offset_ms));
    }
    else if (seek_to >= 0)
        time_text(right, sizeof(right), pos);
    else if (track.paused)
        rb->strcpy(right, "Paused");
    else
        rb->snprintf(right, sizeof(right), "%d/%d", track.number, track.total);

    w = text_width(right, rb->strlen(right), font_small);
    draw_clipped(LCD_WIDTH - MARGIN - w, y, w, right, font_small,
                 show_queue || show_credits || browsing || seek_to >= 0 || track.paused ||
                 tapping ?
                 blend(col_accent, 230, y) : ink(150, y));
    draw_clipped(MARGIN, y, TEXT_W - w - 10, track.title, font_small,
                 ink(170, y));
}

static void draw_toast(void)
{
    int w, h, x, y;

    if (!toast[0])
        return;
    h = rb->font_get(font_small)->height + 10;
    w = MIN(text_width(toast, rb->strlen(toast), font_small) + 20, TEXT_W);
    x = (LCD_WIDTH - w) / 2;
    y = LCD_HEIGHT - FOOTER_H - h - 4;
    rb->lcd_set_foreground(ink(240, y));
    rb->lcd_fillrect(x, y, w, h);
    draw_clipped(x + 10, y + 5, w - 20, toast, font_small, ink(0, y));
}

/* Three dots which light up one after the other until the singing resumes.
 * `top` is where the viewport starts on the screen. */
#define DOTS_W 44
static void draw_dots(int x, int y, int top, int strength, int progress)
{
    int i, size = 8;
    for (i = 0; i < 3; i++, x += size + 10)
    {
        int lit = MAX(0, MIN(256, progress * 3 - i * 256));
        rb->lcd_set_foreground(blend(lit ? col_accent : col_text,
                                     strength / 5 + strength * 4 / 5 * lit / 256,
                                     top + y));
        rb->lcd_fillrect(x + 2, y, size - 4, size);
        rb->lcd_fillrect(x + 1, y + 1, size - 2, size - 2);
        rb->lcd_fillrect(x, y + 2, size, size - 4);
    }
}

/* ---- instrumental breaks: who is playing, in place of the lyrics ------ */

static long gap_end(int i)
{
    return i + 1 < nlines ? lines[i+1].time : track.length;
}

/* How far into a break the song is, 0..256 */
static int gap_progress(int i, long pos)
{
    long at = pos + offset_ms - lines[i].time, len = gap_end(i) - lines[i].time;
    return len <= 0 ? 0 : MAX(0, MIN(at, len)) * 256LL / len;
}

/* When the credits take over in blank line i; false if it is too short */
static bool break_window(int i, long *from, long *until)
{
    /* the title card covers the start of an intro */
    *from = lines[i].time + (i == 0 ? CARD_TICKS * 1000 / HZ : BREAK_IN_MS);
    *until = gap_end(i) - BREAK_OUT_MS;
    return is_blank(i) && *until - *from >= NOTE_MS;
}

#define SHOW_LYRICS -1
#define SHOW_COVER  -2

/* What has been shown so far, so that a break carries on from the last one */
struct shown { int credits, stories; };

static int note_part;           /* how far the reader is, 0..255 */

/* Time to read it */
static long note_time(int i)
{
    return !is_story(i) ? NOTE_MS :
           MAX(5000, MIN(12000, 2500 + 50 * (long)rb->strlen(credit_names(i))));
}

/* Go through credits and stories in turn, from `from` until `until`, or until
 * all have been shown if `once`. Returns the one at the time `at`, or -1, and
 * when it starts and ends. */
static int walk_notes(long from, long until, long at, bool once,
                      struct shown *shown, long *start, long *end)
{
    int ncredits = count_credits(false), found = -1, i;
    long t = from;

    while (true)
    {
        int story = nth_of(shown->stories, true), credit = -1;
        if (story >= 0 && t + note_time(story) > until)
            story = -1;     /* no time to read it: keep it for the next break */
        if (ncredits > 0 && t + NOTE_MS <= until &&
            !(once && shown->credits >= ncredits))
            credit = nth_credit(shown->credits);
        if (story >= 0 && (credit < 0 || shown->stories < shown->credits))
        {
            i = story;
            shown->stories++;
        }
        else if (credit >= 0)
        {
            i = credit;
            shown->credits++;
        }
        else
            break;
        if (at >= t)
        {
            found = i;
            *start = t;
            *end = t + note_time(i);
        }
        t += note_time(i);
    }
    if (found >= 0 && *end == t && !once)
        *end = until;       /* the last one stays */
    return found >= 0 && at < *end ? found : -1;
}

/* The credit or story to show now, SHOW_COVER for a song without any, or
 * SHOW_LYRICS */
static int break_credit(int current, long pos, int *strength)
{
    struct shown shown = { 0, 0 };
    long from, until, at = pos + offset_ms, start = 0, end = 0;
    int i, note;

    if (browsing || kind != LYR_SYNCED || nlines == 0 || cfg_show == BREAKS_NONE ||
        !break_window(current, &from, &until) || at < from || at >= until)
        return SHOW_LYRICS;
    if (count_credits(false) + count_credits(true) == 0)
    {
        *strength = MIN(256, MIN(at - from, until - at) * 256 / FADE_MS);
        return have_art || track.album[0] || track.artist[0] ? SHOW_COVER :
                                                               SHOW_LYRICS;
    }
    for (i = 0; i < current; i++)
    {
        long a, b;
        if (break_window(i, &a, &b))
            walk_notes(a, b, -1, false, &shown, &start, &end);
    }
    note = walk_notes(from, until, at, false, &shown, &start, &end);
    if (note < 0)
        return SHOW_LYRICS;
    *strength = MIN(256, MIN(at - start, end - at) * 256 / FADE_MS);
    note_part = (at - start) * 256 / MAX(1, end - start);
    return note;
}

/* Without lyrics the whole song is a break: the title card, then all there is
 * to tell, then the card again for a while. SHOW_COVER stands for the card. */
static int listening_credit(long pos, int *strength)
{
    struct shown shown = { 0, 0 };
    long at = pos - (credits.parts > 1 ? credits.start : 0) - LISTEN_CARD_MS;
    long total = count_credits(false) * NOTE_MS, start = 0, end = 0;
    int i, note;

    for (i = 0; (note = nth_of(i, true)) >= 0; i++)
        total += note_time(note);
    if (total == 0 || at < 0)
        return SHOW_COVER;
    at %= total + 2 * LISTEN_CARD_MS;
    note = walk_notes(0, total, at, true, &shown, &start, &end);
    if (note < 0)
        return SHOW_COVER;
    *strength = MIN(256, MIN(at - start, end - at) * 256 / FADE_MS);
    note_part = (at - start) * 256 / MAX(1, end - start);
    return note;
}

static void draw_centred(int y, const char *s, int font, unsigned colour)
{
    int w = text_width(s, rb->strlen(s), font_for(s, rb->strlen(s), font));
    w = MIN(w, TEXT_W);
    draw_clipped((LCD_WIDTH - w) / 2, y, w, s, font, colour);
}

/* The cover, with the album and year below it if there is room */
static void draw_cover(int strength, int dots_y)
{
    char text[sizeof(track.album) + 16];
    int sh = rb->font_get(font_small)->height, h = art.height, y;
    bool label = track.album[0] && h + sh + 14 <= dots_y - VIEW_Y;

    if (label)
        h += sh + 6;
    y = VIEW_Y + (dots_y - VIEW_Y - h) / 2 - 2;
    rb->lcd_set_drawmode(DRMODE_SOLID);
    rb->lcd_bitmap(art_pixels, (LCD_WIDTH - art.width) / 2, y,
                   art.width, art.height);
    rb->lcd_set_drawmode(DRMODE_FG);
    if (label)
    {
        rb->snprintf(text, sizeof(text), "%s%s%s", track.album,
                     credits.year[0] ? ", " : "", credits.year);
        y += art.height + 6;
        draw_centred(y, text, font_small, ink(strength * 200 / 256, y));
    }
}

static void draw_break(int credit, int strength, int progress)
{
    const char *role = credit >= 0 && is_story(credit) ? story_label(credit) :
                       credit >= 0 ? credit_role(credit) :
                       track.album[0] ? "from the album" : "by";
    const char *s = credit >= 0 ? credit_names(credit) :
                    track.album[0] ? track.album : track.artist, *p;
    int font = font_for(s, rb->strlen(s), font_lyric);
    int fh = rb->font_get(font)->height;
    int sh = rb->font_get(font_small)->height;
    int dots_y = VIEW_Y + VIEW_H - 24, max_rows, n = 0, y;
    bool more = false;          /* on the next page */

    if (progress >= 0)
        draw_dots((LCD_WIDTH - DOTS_W) / 2, dots_y, 0, 256, progress);
    if (credit == SHOW_COVER && have_art)
    {
        draw_cover(strength, dots_y);
        return;
    }
    max_rows = MAX(1, (dots_y - VIEW_Y - sh - 10) / fh);
    for (p = s; *p && n < max_rows; n++)
        for (p += fit_text(p, TEXT_W, font); *p == ' '; p++);
    if (*p && sh < fh)      /* a long story: smaller letters */
    {
        font = font_for(s, rb->strlen(s), font_small);
        fh = rb->font_get(font)->height;
        max_rows = MAX(1, (dots_y - VIEW_Y - sh - 10) / fh);
        for (p = s, n = 0; *p && n < max_rows; n++)
            for (p += fit_text(p, TEXT_W, font); *p == ' '; p++);
    }
    if (*p)                 /* still too long: turn pages while it shows */
    {
        int rows = n, page;
        for (; *p; rows++)
            for (p += fit_text(p, TEXT_W, font); *p == ' '; p++);
        page = note_part * ((rows + max_rows - 1) / max_rows) / 256;
        for (n = page * max_rows; n > 0; n--)
            for (s += fit_text(s, TEXT_W, font); *s == ' '; s++);
        n = MIN(rows - page * max_rows, max_rows);
        more = rows > (page + 1) * max_rows;
    }

    y = VIEW_Y + (dots_y - VIEW_Y - sh - 6 - n * fh) / 2;
    draw_centred(y, role, font_small,
                 blend(col_accent, strength * 230 / 256, y));
    y += sh + 6;
    for (; n > 0; n--, y += fh)
    {
        char row[MAX_ROW_LEN + 1];
        int len = fit_text(s, TEXT_W, font);
        if (n == 1 && !more)    /* whatever is left, cut if it is too long */
        {
            draw_centred(y, s, font, ink(strength, y));
            break;
        }
        rb->memcpy(row, s, len);
        s += len;
        while (len > 0 && row[len-1] == ' ')
            len--;
        row[len] = '\0';
        draw_centred(y, row, font, ink(strength, y));
        while (*s == ' ')
            s++;
    }
}

static int line_strength(int i, int current)
{
    int d = i > current ? i - current : current - i;
    if (tapping)
        return i < current ? 80 : i == current ? 256 : 150;
    if (kind == LYR_PLAIN && !browsing)
        return 215;
    if (d == 0)
        return 256;
    /* what is coming matters more than what has been sung */
    return MAX(36, (i > current ? 150 : 110) - d * 18);
}

/* Rows fade out towards the top and bottom instead of being cut off */
static int edge_fade(int strength, int y, int h)
{
    int visible = MIN(y + h, VIEW_H - y);
    return strength * MAX(0, MIN(visible, h * 3 / 2)) / (h * 3 / 2);
}

/* One row of lyrics: backing vocals, written in (brackets), are dimmer */
static void draw_row(const struct row *row, int y, int strength, bool *aside)
{
    char tmp[MAX_ROW_LEN + 1];
    const char *s = text_buf + row->start;
    int i, from = 0, x = 0;
    bool whole = false, dim = false;

    for (i = 0; i < row->len; i++)      /* right to left text: leave it whole */
        if ((unsigned char)s[i] >= 0xD6 && (unsigned char)s[i] <= 0xDB)
            whole = true;

    for (i = 0; i <= row->len; i++)
    {
        bool next = dim;
        if (i < row->len && !whole)
        {
            if (s[i] == '(')
                *aside = true;
            next = *aside;
            if (s[i] == ')')
                *aside = false;
        }
        if (next != dim || i == row->len)
        {
            if (i > from)
            {
                rb->memcpy(tmp, s + from, i - from);
                tmp[i - from] = '\0';
                rb->lcd_set_foreground(ink(dim ? strength * 170 / 256 : strength,
                                           VIEW_Y + y));
                rb->lcd_putsxy(x, y, (unsigned char *)tmp);
                x += text_width(tmp, i - from, font_active);
            }
            from = i;
            dim = next;
        }
    }
}

static void draw_lyrics(int current, long pos)
{
    static struct viewport vp;
    int fh = rb->font_get(font_active)->height;
    int top = scroll_fp / 16, i, r;

    rb->viewport_set_defaults(&vp, SCREEN_MAIN);
    vp.x = MARGIN;
    vp.y = VIEW_Y;
    vp.width = LCD_WIDTH - MARGIN;
    vp.height = VIEW_H;
    vp.font = font_active;
    vp.drawmode = DRMODE_FG;
    vp.flags = 0;
    rb->lcd_set_viewport(&vp);

    for (i = 0; i < nlines; i++)
    {
        struct line *l = &lines[i];
        int y = l->y - top, strength;

        if (y + l->h <= 0)
            continue;
        if (y >= VIEW_H)
            break;
        strength = line_strength(i, current);
        if (l->nrows == 0)
        {
            if (kind == LYR_SYNCED)
                draw_dots(0, y + (l->h - 8) / 2, VIEW_Y,
                          edge_fade(strength, y, l->h),
                          i == current ? gap_progress(i, pos) : 0);
            continue;
        }
        {
            bool aside = false;
            for (r = 0; r < l->nrows; r++, y += fh)
                draw_row(&rows[l->row + r], y, edge_fade(strength, y, fh),
                         &aside);
        }
    }
    rb->lcd_set_viewport(NULL);
    rb->lcd_set_drawmode(DRMODE_FG);
}

/* Cover and details: on track changes, for songs without lyrics and at the
 * end of the album. */
static void draw_card(const char *small, const char *big, const char *line1,
                      const char *line2, const char *line3, const char *note)
{
    int x = MARGIN, y, width = TEXT_W, sh = rb->font_get(font_small)->height;
    int bottom;

    if (have_art)
    {
        int ax = MARGIN + (ART_SIZE - art.width) / 2;
        int ay = MAX(6, (LCD_HEIGHT - art.height) / 2 - 8);
        rb->lcd_set_drawmode(DRMODE_SOLID);
        rb->lcd_bitmap(art_pixels, ax, ay, art.width, art.height);
        rb->lcd_set_drawmode(DRMODE_FG);
        x += ART_SIZE + 14;
        width -= ART_SIZE + 14;
    }
    bottom = LCD_HEIGHT - FOOTER_H - (note ? sh + 8 : 0);
    y = LCD_HEIGHT >= 200 ? (LCD_HEIGHT - ART_SIZE) / 2 - 8 : 6;
    draw_clipped(x, y, width, small, font_small, blend(col_accent, 230, y));
    y += sh + 4;
    y = draw_wrapped(x, y, width, LCD_HEIGHT >= 200 ? 3 : 2, big, font_lyric, ink(256, y)) + 4;
    draw_clipped(x, y, width, line1, font_small, ink(200, y));
    y += sh + 2;
    draw_clipped(x, y, width, line2, font_small, ink(130, y));
    y += sh + 2;
    if (y + sh <= bottom)
        draw_clipped(x, y, width, line3, font_small, ink(130, y));
    if (note)
    {
        int w = MIN(text_width(note, rb->strlen(note), font_small), TEXT_W);
        y = LCD_HEIGHT - FOOTER_H - sh - 8;
        draw_clipped((LCD_WIDTH - w) / 2, y, w, note, font_small, ink(150, y));
    }
}

/* Which credit to show on a card; steps every few seconds */
static int card_note(void)
{
    return (*rb->current_tick - card_since) / (NOTE_MS * HZ / 1000);
}

static void draw_track_card(void)
{
    const char *status = kind == LYR_INSTRUMENTAL ? "Instrumental - just listen" :
                         kind == LYR_NONE ? "No lyrics for this song" : NULL;
    char small[40], text[MAX_ROW_LEN], from[80];
    int i, n = card_note();

    rb->snprintf(small, sizeof(small), LCD_WIDTH >= 220 ? "Track %d of %d" : "%d of %d",
                 track.number, track.total);
    rb->snprintf(from, sizeof(from), "%s%s%s", credits.year,
                 credits.year[0] && credits.label[0] ? " - " : "", credits.label);
    if (status)
    {
        /* the card stays: say so first, then go through the credits */
        if (n > 0 && credit_note(n - 1, text, sizeof(text)))
            status = text;
    }
    else
        for (i = 0; i < credits.nlines; i++)
            if (!rb->strcmp(credit_role(i), "written by"))
            {
                rb->snprintf(text, sizeof(text), "written by %s", credit_names(i));
                status = text;
            }
    draw_card(small, track.title, track.artist, track.album, from, status);
}

/* All credits, scrolled with the wheel */
static void draw_credits(void)
{
    static struct viewport vp;
    int i, y = 4 - credits_scroll, sh = rb->font_get(font_small)->height;

    rb->viewport_set_defaults(&vp, SCREEN_MAIN);
    vp.x = 0;
    vp.y = VIEW_Y;
    vp.width = LCD_WIDTH;
    vp.height = VIEW_H;
    vp.drawmode = DRMODE_FG;
    vp.flags = 0;
    rb->lcd_set_viewport(&vp);
    for (i = 0; i < credits.nlines; i++)
    {
        const char *role = credit_role(i);
        if (role[0])
        {
            draw_clipped(MARGIN, y, TEXT_W, is_story(i) ? story_label(i) : role,
                         font_small, blend(col_accent, 230, VIEW_Y + y));
            y = draw_wrapped(MARGIN, y + sh, TEXT_W, is_story(i) ? 16 : 6, credit_names(i),
                             font_lyric, ink(240, VIEW_Y + y)) + 8;
        }
        else    /* a heading */
            y = draw_wrapped(MARGIN, y + 4, TEXT_W, 2, credit_names(i),
                             font_small, ink(140, VIEW_Y + y)) + 6;
    }
    if (credits.label[0] || credits.year[0])
    {
        draw_clipped(MARGIN, y, TEXT_W, "released", font_small,
                     blend(col_accent, 230, VIEW_Y + y));
        y += sh;
        y = draw_wrapped(MARGIN, y, TEXT_W, 1, credits.year, font_lyric,
                         ink(240, VIEW_Y + y));
        y = draw_wrapped(MARGIN, y, TEXT_W, 2, credits.label, font_lyric,
                         ink(240, VIEW_Y + y)) + 8;
    }
    credits_height = y + credits_scroll;
    rb->lcd_set_viewport(NULL);
    rb->lcd_set_drawmode(DRMODE_FG);
}

static void open_credits(void)
{
    if (credits.nlines == 0 && !credits.year[0])
        show_toast("No credits for this song");
    else
        show_credits = true;
    credits_scroll = 0;
}

/* After the last song: the card, then what became of the album, and again */
static int finished_note(void)
{
    long at = (*rb->current_tick - finished_since) * 1000 / HZ, total = LISTEN_CARD_MS;
    int i, note;

    if (cfg_show != BREAKS_ALL)
        return -1;
    for (i = 0; (note = nth_after(i)) >= 0; i++)
        total += note_time(note);
    at = at % total - LISTEN_CARD_MS;
    for (i = 0; at >= 0 && (note = nth_after(i)) >= 0; i++)
    {
        if (at < note_time(note))
        {
            note_part = at * 256 / note_time(note);
            return note;
        }
        at -= note_time(note);
    }
    return -1;
}

static void draw_finished(void)
{
    char time[40], note[64];
    long min = listened_ticks / HZ / 60;

    time[0] = '\0';
    if (min > 0)
        rb->snprintf(time, sizeof(time), "%ld minute%s of listening",
                     min, min == 1 ? "" : "s");
    rb->snprintf(note, sizeof(note), "%d moment%s saved",
                 moments, moments == 1 ? "" : "s");
    if (finished_note() >= 0)
    {
        draw_break(finished_note(), 256, -1);
        return;
    }
    draw_card("That was", track.album[0] ? track.album : track.title,
              track.artist, time, "", moments ? note : NULL);
}

/* ======================================================================
 * Playback
 * ====================================================================== */

static void copy_tag(char *dst, size_t size, const char *tag, const char *alt)
{
    rb->strlcpy(dst, tag && tag[0] ? tag : alt, size);
    plain_hyphens(dst);
}

static void start_card(bool show)
{
    long ticks = CARD_TICKS;
    int i;

    card_since = *rb->current_tick;
    card_until = 0;
    credits_scroll = 0;
    if (!show)
        return;
    /* never cover the first sung line */
    for (i = 0; kind == LYR_SYNCED && i < nlines; i++)
    {
        long left = lines[i].time - offset_ms - track.elapsed;
        if (!is_blank(i) && left > 0)
        {
            ticks = MIN(ticks, (left - 700) * HZ / 1000);
            break;
        }
    }
    if (ticks > HZ / 2)
        card_until = *rb->current_tick + ticks;
}

static void end_tapping(void);

static void new_track(struct mp3entry *id3, bool show_card)
{
    const char *name = rb->strrchr(id3->path, '/');
    char *dot;

    if (tapping)        /* the song ran out */
        end_tapping();

    rb->strlcpy(track.path, id3->path, sizeof(track.path));
    copy_tag(track.title, sizeof(track.title), id3->title,
             name ? name + 1 : id3->path);
    if (!id3->title || !id3->title[0])
    {
        dot = rb->strrchr(track.title, '.');
        if (dot)
            *dot = '\0';
    }
    copy_tag(track.artist, sizeof(track.artist), id3->artist, "");
    copy_tag(track.album, sizeof(track.album), id3->album, "");
    track.number = rb->playlist_get_display_index();
    track.total = rb->playlist_amount();
    track.length = id3->length;
    track.elapsed = id3->elapsed;
    browsing = false;
    seek_to = -1;
    finished = false;

    load_lyrics();
    load_art(id3);
    load_credits(track.elapsed);
    if (!credits.year[0] && id3->year > 0)
        rb->snprintf(credits.year, sizeof(credits.year), "%d", id3->year);

    start_card(show_card);
}

static void seek(long ms)
{
    ms = MAX(0, MIN(ms, track.length - 500));
#if PLUGIN_API_VERSION > 273
    rb->audio_pre_ff_rewind();
    rb->audio_ff_rewind(ms);
#else
    /* 4.0 does not offer audio_pre_ff_rewind() to plugins. Without it, what is
     * already buffered plays first, so the jump would come seconds late.
     * Restarting the track at the new position is immediate. */
    rb->audio_play(ms, 0);
    if (track.paused)
        rb->audio_pause();
#endif
    rb->sleep(HZ/10);           /* let the seek take effect */
    track.elapsed = ms;
}

static int line_at(long ms)
{
    int i, found = 0;
    for (i = 0; i < nlines && lines[i].time <= ms + offset_ms + LINE_LEAD_MS; i++)
        found = i;
    return found;
}

static void browse(int step)
{
    int i;

    if (kind < LYR_PLAIN)
        return;
    card_until = 0;
    if (!browsing)
    {
        if (kind == LYR_SYNCED)
            browse_line = line_at(track.elapsed);
        else    /* start from whatever is in the middle of the screen */
            for (i = 0; i < nlines &&
                 lines[i].y < MAX(scroll_fp, 0) / 16 + VIEW_H / 2; i++)
                browse_line = i;
        browsing = true;
    }
    i = browse_line + step;
    if (kind == LYR_PLAIN && i > 0 && i < nlines && is_blank(i))
        i += step;
    browse_line = MAX(0, MIN(i, nlines - 1));
    browse_until = *rb->current_tick + BROWSE_TICKS;
}

/* Append the line being sung, with song and time, to a text file */
static void save_moment(void)
{
    char when[24], at[12];
    const char *text = "";
    struct tm *tm = rb->get_time();
    int fd;

    if (kind == LYR_SYNCED)
        text = text_buf +
               lines[browsing ? browse_line : line_at(track.elapsed)].text;
    else if (kind == LYR_PLAIN && browsing)
        text = text_buf + lines[browse_line].text;

    rb->snprintf(when, sizeof(when), "%04d-%02d-%02d %02d:%02d",
                 tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday,
                 tm->tm_hour, tm->tm_min);
    time_text(at, sizeof(at), track.elapsed);

    fd = rb->open(MOMENTS_FILE, O_WRONLY|O_CREAT|O_APPEND, 0666);
    if (fd < 0)
    {
        show_toast("Could not save this moment");
        return;
    }
    rb->fdprintf(fd, "%s | %s | %s | %s | %s", when, track.artist,
                 track.album, track.title, at);
    if (text[0])
        rb->fdprintf(fd, " | \"%s\"", text);
    rb->fdprintf(fd, "\n");
    rb->close(fd);
    moments++;
    show_toast("Moment saved");
}

/* ======================================================================
 * Tapping along: timing the lyrics of a song by pressing a button at the
 * start of each line. "rblyrics share" can give the result to LRCLIB.
 * ====================================================================== */

/* The first line with words from i on; nlines if there is none */
static int tap_next(int i)
{
    while (i < nlines && is_blank(i))
        i++;
    return i;
}

/* The last line with words before i, or -1 */
static int tap_last(int i)
{
    do
        i--;
    while (i >= 0 && is_blank(i));
    return i;
}

static bool write_tapped(void)
{
    char path[MAX_PATH], tmp[MAX_PATH + 4], old[MAX_PATH + 4], *dot;
    bool ok;
    int fd, i;

    rb->strlcpy(path, track.path, sizeof(path));
    dot = rb->strrchr(path, '.');
    if (!dot || dot + 4 >= path + sizeof(path))
        return false;
    rb->strcpy(dot, ".lrc");
    rb->snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    fd = rb->open(tmp, O_WRONLY|O_CREAT|O_TRUNC, 0666);
    if (fd < 0)
        return false;
    ok = rb->fdprintf(fd, "[re:tapped]\n") > 0;
    for (i = tap_next(0); i < nlines && ok; i = tap_next(i + 1))
    {
        long t = lines[i].time, end = tap_stop[i];
        ok = rb->fdprintf(fd, "[%02ld:%02ld.%02ld]%s\n", t / 60000,
                          t / 1000 % 60, t / 10 % 100,
                          text_buf + lines[i].text) > 0;
        if (ok && end >= 0)
            ok = rb->fdprintf(fd, "[%02ld:%02ld.%02ld]\n", end / 60000,
                              end / 1000 % 60, end / 10 % 100) > 0;
    }
    if (rb->close(fd) < 0)
        ok = false;
    if (!ok)
    {
        rb->remove(tmp);
        return false;
    }
    if (rb->file_exists(path))      /* keep the timing it had before */
    {
        rb->snprintf(old, sizeof(old), "%s.old", path);
        if (rb->file_exists(old))
            rb->remove(path);
        else
            rb->rename(path, old);
    }
    return rb->rename(tmp, path) >= 0;
}

/* Stop, and save if every line has a time. Leaves the lyrics to be reloaded. */
static void end_tapping(void)
{
    bool complete = tap_line >= nlines;

    tapping = false;
    show_toast(!complete ? "Timing not saved" :
               write_tapped() ? "Timing saved!" :
                                "Could not save timing");
}

/* Done by the listener. The button that did it must not pause the music when
 * it is released, which is what it does outside of here. */
static void finish_tapping(void)
{
    long until = *rb->current_tick + 2*HZ;

    end_tapping();
    load_lyrics();
    while (rb->button_status() != BUTTON_NONE &&
           TIME_BEFORE(*rb->current_tick, until))
        rb->sleep(HZ/50);
    rb->button_clear_queue();
}

static void start_tapping(void)
{
    int i;

    if (kind < LYR_PLAIN || credits.parts > 1)
    {
        rb->splashf(HZ*2, kind < LYR_PLAIN ? "This song has no lyrics" :
                                             "Not for whole-album files");
        return;
    }
    if (!rb->yesno_pop("Tap along from the start?"))
        return;
    for (i = 0; i < nlines; i++)
        lines[i].time = tap_stop[i] = -1;
    offset_ms = 0;
    kind = LYR_PLAIN;
    layout_lyrics();
    tapping = true;
    tap_line = tap_next(0);
    browsing = show_credits = show_queue = false;
    card_until = 0;
    if (track.paused)
        rb->audio_resume();
    track.paused = false;
    seek(0);
}

static int tap_action(int action)
{
    struct mp3entry *id3 = rb->audio_current_track();
    long now = id3 ? (long)id3->elapsed : track.elapsed;
    int last = tap_last(tap_line);

    switch (action)
    {
        case AL_TAP:
            if (tap_line >= nlines)     /* all done: save */
            {
                finish_tapping();
                break;
            }
            if (last >= 0)      /* never before the line above */
                now = MAX(now, MAX(lines[last].time, tap_stop[last]) + 10);
            lines[tap_line].time = now;
            tap_line = tap_next(tap_line + 1);
            break;
        case AL_TAP_STOP:
            if (last >= 0 && tap_stop[last] < 0)
            {
                tap_stop[last] = MAX(now, lines[last].time + 10);
                show_toast("The singing stops");
            }
            if (tap_line >= nlines)
            {
                finish_tapping();
            }
            break;
        case AL_TAP_UNDO:       /* back a little, to do the last line again */
            if (last < 0)
                break;
            tap_line = last;
            now = lines[last].time;
            lines[last].time = tap_stop[last] = -1;
            seek(now - 4000);
            break;
        case AL_TAP_QUIT:
            if (rb->yesno_pop("Stop without saving?"))
            {
                tapping = false;
                load_lyrics();
            }
            break;
        case ACTION_WPS_VOLUP:
        case ACTION_WPS_VOLDOWN:
#ifndef AL_VOLUME               /* there the wheel, easily touched by accident */
            rb->adjust_volume(action == ACTION_WPS_VOLUP ? 1 : -1);
#endif
            break;
        default:
            if (rb->default_event_handler(action) == SYS_USB_CONNECTED)
            {
                tapping = false;
                return SYS_USB_CONNECTED;
            }
            break;
    }
    return 0;
}

/* What the buttons do, below the lyrics */
static void draw_tap_help(void)
{
    const char *text = tap_line < nlines ?
                       (LCD_WIDTH >= 300 ? TAP_BUTTON ": line starts   Next: singing stops" :
                                           TAP_BUTTON ": line  Next: end") :
                       (LCD_WIDTH >= 300 ? TAP_BUTTON ": save   Next: singing stops" :
                                           TAP_BUTTON ": save  Next: end");
    int sh = rb->font_get(font_small)->height;
    int y = LCD_HEIGHT - FOOTER_H - sh - 4;

    rb->lcd_set_drawmode(DRMODE_SOLID);
    rb->lcd_set_foreground(ink(0, y));
    rb->lcd_fillrect(0, y - 2, LCD_WIDTH, sh + 4);
    rb->lcd_set_drawmode(DRMODE_FG);
    draw_centred(y, text, font_small, blend(col_accent, 230, y));
}

/* ======================================================================
 * Fonts, menu
 * ====================================================================== */

static int load_font(int px)
{
    char path[MAX_PATH];
    rb->snprintf(path, sizeof(path), FONT_FMT, px);
    return rb->file_exists(path) ? rb->font_load(path) : -1;
}

/* Themes come with fonts that only hold digits, for their clocks */
static bool has_letters(int id)
{
    const struct font *f = id >= 0 ? rb->font_get(id) : NULL;
    return f && f->firstchar <= 'A' && f->firstchar + f->size > 'z' &&
           text_width("i", 1, id) != text_width("W", 1, id);
}

/* Labels: a small size of the theme's font if there is one, else our own */
static int load_label_font(void)
{
    static const char sizes[] = { 16, 15, 14, 17, 13, 18, 12, 11, 10 };
    int limit = rb->font_get(font_theme)->height;
    char path[MAX_PATH];
    const char *name = (const char *)rb->global_settings->font_file;
    const char *family = rb->strrchr(name, '/');
    unsigned i;

    if (cfg_size != 0)
        return load_font(15);
    family = family ? family + 1 : name;
    while (is_digit(*family))
        family++;
    for (i = 0; *family == '-' && family[1] && i < sizeof(sizes); i++)
    {
        const char *ext = rb->strrchr(family, '.');
        if (sizes[i] > limit)
            continue;
        rb->snprintf(path, sizeof(path), ROCKBOX_DIR "/fonts/%d%s%s", sizes[i],
                     family, ext && !rb->strcmp(ext, ".fnt") ? "" : ".fnt");
        if (rb->file_exists(path))
        {
            int id = rb->font_load(path);
            if (has_letters(id))
                return id;
            if (id >= 0)
                rb->font_unload(id);
        }
    }
    return limit >= 14 ? load_font(15) : -1;
}

static void load_fonts(void)
{
    if (loaded_lyric >= 0)
        rb->font_unload(loaded_lyric);
    if (loaded_small >= 0)
        rb->font_unload(loaded_small);
    loaded_lyric = cfg_size > 0 ? load_font(lyric_px[cfg_size]) : -1;
    loaded_small = load_label_font();
    font_lyric = loaded_lyric >= 0 ? loaded_lyric : font_theme;
    font_small = loaded_small >= 0 ? loaded_small : font_theme;
}

/* ======================================================================
 * Our entry in the menu that holding Menu opens in Now Playing
 * ====================================================================== */

#ifdef HK_CTX_GET
#define MENU_ENTRY  LANG_ONPLAY_MENU_TITLE
#else   /* 4.0 always has the entry, and calls it "Open Plugin" */
#define MENU_ENTRY  LANG_OPEN_PLUGIN_SET_WPS_CONTEXT_PLUGIN
#endif

/* Write our entry to Rockbox's list of plugins to open from its menus, which
 * is what choosing it in the settings would do. Sets *on_wheel if an earlier
 * version of this plugin is on the Now Playing hotkey, and removes that. */
static bool write_entry(bool *on_wheel)
{
    static struct open_plugin_entry_t entry;
    const uint32_t csum = OPEN_PLUGIN_CHECKSUM + LANG_LAST_INDEX_IN_ARRAY;
    const char *tmp = OPEN_PLUGIN_DAT ".tmp", *name;
    uint32_t hash;
    int in, out;
    bool ok;

    open_plugin_get_hash("Context Menu", &hash);
    out = rb->open(tmp, O_WRONLY|O_CREAT|O_TRUNC, 0666);
    if (out < 0)
        return false;
    rb->memset(&entry, 0, sizeof(entry));
    entry.hash = hash;
    entry.lang_id = MENU_ENTRY;
    entry.checksum = csum;
    rb->strcpy(entry.name, "Active Listening");
    rb->strcpy(entry.path, PLUGIN_PATH);
    ok = rb->write(out, &entry, sizeof(entry)) == sizeof(entry);

    /* keep the other entries, except those from another Rockbox version */
    in = rb->open(OPEN_PLUGIN_DAT, O_RDONLY);
    if (in >= 0)
    {
        while (ok && rb->read(in, &entry, sizeof(entry)) == sizeof(entry))
        {
            if (entry.lang_id == MENU_ENTRY || entry.hash == hash ||
                (entry.checksum != csum &&
                 entry.checksum != csum - LANG_LAST_INDEX_IN_ARRAY))
                continue;
            entry.path[sizeof(entry.path) - 1] = '\0';
            name = rb->strrchr(entry.path, '/');
            if (entry.lang_id == LANG_HOTKEY_WPS && name &&
                !rb->strcmp(name + 1, PLUGIN_NAME))
            {
                *on_wheel = true;
                continue;
            }
            ok = rb->write(out, &entry, sizeof(entry)) == sizeof(entry);
        }
        rb->close(in);
    }
    if (rb->close(out) < 0)
        ok = false;
    if (!ok)
    {
        rb->remove(tmp);
        return false;
    }
    rb->remove(OPEN_PLUGIN_DAT);
    return rb->rename(tmp, OPEN_PLUGIN_DAT) >= 0;
}

static bool add_to_menu(void)
{
    bool on_wheel = false;

    if (!write_entry(&on_wheel))
        return false;
#ifdef HK_CTX_GET
    {
        /* item 0 is the hotkey, 1 to 4 are the customisable menu entries */
        int old = rb->global_settings->context_wps, new = 0, to = 2, i;
        new = HK_CTX_SET(0, on_wheel ? HOTKEY_VIEW_PLAYLIST : HK_CTX_GET(0, old));
        new |= HK_CTX_SET(1, HOTKEY_PLUGIN);
        for (i = 1; i < HK_CTX_ITEMS && to < HK_CTX_ITEMS; i++)
        {
            int item = HK_CTX_GET(i, old);
            if (item != HOTKEY_OFF && item != HOTKEY_PLUGIN)
            {
                new |= HK_CTX_SET(to, item);
                to++;
            }
        }
        rb->global_settings->context_wps = new;
    }
#else
    if (on_wheel)
        rb->global_settings->hotkey_wps = HOTKEY_VIEW_PLAYLIST;
#endif
    rb->settings_save();
    return true;
}

static void offer_menu_entry(void)
{
    if (rb->yesno_pop("Add to the list in Now Playing?"))
        rb->splashf(HZ*2, add_to_menu() ? HOLD_FOR_LIST " in Now Playing" :
                                          "Could not add it");
    cfg_asked = true;
    configfile_save(CFG_FILE, config, ARRAYLEN(config), 1);
}

static void apply_backlight(void)
{
#ifdef HAVE_BACKLIGHT
    if (cfg_light)
        backlight_ignore_timeout();
    else
        backlight_use_settings();
#endif
}

enum { AL_STAY, AL_QUIT, AL_USB };

static void show_volume(void)
{
    char msg[32];
    rb->snprintf(msg, sizeof(msg), "Volume %d %s",
                 rb->sound_val2phys(SOUND_VOLUME, rb->global_status->volume),
                 rb->sound_unit(SOUND_VOLUME));
    show_toast(msg);
}

static int menu(void)
{
    static const struct opt_items sizes[] = {
        { "Theme Font", -1 }, { "Small", -1 }, { "Medium", -1 }, { "Large", -1 },
    };
    static const struct opt_items shows[] = {
        { "Credits and Stories", -1 }, { "Credits Only", -1 }, { "Just the Lyrics", -1 },
    };
    int selected = 0, before, ret = AL_STAY;
    bool done = false, usb = false;

    MENUITEM_STRINGLIST(main_menu, "Active Listening", NULL,
                        "Back to the Music", VOLUME_ITEM "Credits", "Text Size", "Lyrics Timing",
                        "Tap Along", "In the Breaks", "Background", "Keep Screen On",
                        "Add to Now Playing", "Quit");

    while (!done && !usb)
    {
        int choice = rb->do_menu(&main_menu, &selected, NULL, false);
#ifdef AL_VOLUME
        if (choice == 1)
        {
            volume_until = *rb->current_tick + VOLUME_TICKS;
            show_volume();
            break;
        }
        if (choice > 1)
            choice--;
#endif
        switch (choice)
        {
            case 1:
                open_credits();
                done = true;
                break;
            case 2:
                before = cfg_size;
                usb = rb->set_option("Text Size", &cfg_size, RB_INT,
                                     sizes, 4, NULL);
                if (before != cfg_size)
                {
                    load_fonts();
                    layout_lyrics();
                }
                break;
            case 3:
                if (kind != LYR_SYNCED)
                {
                    rb->splashf(HZ*2, "This song has no timed lyrics");
                    break;
                }
                before = offset_ms;
                usb = rb->set_int((const unsigned char *)"Show Lyrics Earlier",
                                  "ms", UNIT_MS, &offset_ms, NULL,
                                  100, -10000, 10000, NULL);
                if (before != offset_ms)
                    save_offset();
                break;
            case 4:
                start_tapping();
                done = tapping;
                break;
            case 5:
                usb = rb->set_option("In the Breaks", &cfg_show, RB_INT,
                                     shows, 3, NULL);
                break;
            case 6:
                usb = rb->set_bool_options("Background", &cfg_tint,
                                           "Album Colours", -1,
                                           "Theme", -1, NULL);
                break;
            case 7:
                usb = rb->set_bool("Keep Screen On", &cfg_light);
                apply_backlight();
                break;
            case 8:
                offer_menu_entry();
                break;
            case 9:
                ret = AL_QUIT;
                done = true;
                break;
            case MENU_ATTACHED_USB:
                usb = true;
                break;
            default:
                done = true;
                break;
        }
    }
    configfile_save(CFG_FILE, config, ARRAYLEN(config), 1);
    return usb ? AL_USB : ret;
}

/* ======================================================================
 * Main loop
 * ====================================================================== */

/* Play the selected song of the queue */
static void queue_play(void)
{
    int part, index = queue_find(queue_at, &part);

    show_queue = false;
    if (part >= 0 && !finished)
    {
        if (credits.parts > 1)
            seek(credits.song[part].start);
        if (track.paused)
            rb->audio_resume();
    }
    else if (rb->playlist_amount() > 0)
        rb->playlist_start(index,
                           part >= 0 && credits.parts > 1 ?
                           credits.song[part].start : 0, 0);
}

/* Next or previous song within a whole-album file; false if there is none */
static bool step_part(int step)
{
    int to = credits.part - 1 + step;
    if (finished || credits.parts < 2 || to < 0 || to >= credits.parts)
        return false;
    seek(credits.song[to].start);
    return true;
}

static int handle_action(int action)
{
    if (tapping)
        return tap_action(action) == SYS_USB_CONNECTED ? AL_USB : AL_STAY;
#ifdef AL_MIDDLE
    if (action == AL_SELECT)    /* choose; with nothing to choose, the queue */
        action = show_queue || (browsing && kind == LYR_SYNCED) ?
                 ACTION_WPS_PLAY : ACTION_WPS_MENU;
#endif
#ifdef AL_VOLUME
    if (volume_until && TIME_BEFORE(*rb->current_tick, volume_until) &&
        (action == AL_WHEEL_FWD || action == AL_WHEEL_BACK))
    {
        volume_until = *rb->current_tick + VOLUME_TICKS;
        action = action == AL_WHEEL_FWD ? ACTION_WPS_VOLUP : ACTION_WPS_VOLDOWN;
    }
    else
        volume_until = 0;
#endif
    switch (action)
    {
        case AL_SETTINGS:
            show_queue = false;
            return menu();
        case AL_WHEEL_FWD:
        case AL_WHEEL_BACK:
            if (show_queue)
            {
                queue_at += action == AL_WHEEL_FWD ? 1 : -1;
                queue_at = MAX(0, MIN(queue_at, queue_length() - 1));
            }
            else if (show_credits)
            {
                credits_scroll += action == AL_WHEEL_FWD ? 30 : -30;
                credits_scroll = MIN(credits_scroll, credits_height - VIEW_H);
                credits_scroll = MAX(credits_scroll, 0);
            }
            else
                browse(action == AL_WHEEL_FWD ? 1 : -1);
            break;
        case ACTION_WPS_QUICKSCREEN:
            show_queue = false;
            if (show_credits)
                show_credits = false;
            else if (!finished)
                open_credits();
            break;
        case ACTION_WPS_PLAY:
            if (show_queue)
            {
                queue_play();
                break;
            }
            if (finished)
                break;
            if (browsing && kind == LYR_SYNCED)
            {
                seek(lines[browse_line].time - offset_ms);
                browsing = false;
            }
            else if (track.paused)
                rb->audio_resume();
            else
                rb->audio_pause();
            break;
        case ACTION_WPS_SKIPNEXT:
            if (!step_part(1))
                rb->audio_next();
            break;
        case ACTION_WPS_SKIPPREV:
            /* the first press goes back to the start of the song */
            if (track.elapsed >= (credits.parts > 1 ? credits.start : 0) + 3000)
                seek(credits.parts > 1 ? credits.start : 0);
            else if (!step_part(-1))
                rb->audio_prev();
            break;
        case ACTION_WPS_SEEKFWD:
        case ACTION_WPS_SEEKBACK:
            if (finished)
                break;
            if (seek_to < 0)
            {
                seek_to = track.elapsed;
                seek_step = 1000;
                browsing = false;
                card_until = 0;
            }
            seek_to += action == ACTION_WPS_SEEKFWD ? seek_step : -seek_step;
            seek_to = MAX(0, MIN(seek_to, track.length - 500));
            seek_step = MIN(seek_step + 100, 5000);
            break;
        case ACTION_WPS_STOPSEEK:
            if (seek_to >= 0)
                seek(seek_to);
            seek_to = -1;
            break;
        case ACTION_WPS_VOLUP:
            rb->adjust_volume(1);
            show_volume();
            break;
        case ACTION_WPS_VOLDOWN:
            rb->adjust_volume(-1);
            show_volume();
            break;
        case ACTION_WPS_CONTEXT:
            if (!finished)
                save_moment();
            break;
        case ACTION_WPS_MENU:
            if (show_queue)     /* second press: the settings */
            {
                show_queue = false;
                return menu();
            }
            show_queue = true;
            show_credits = browsing = false;
            queue_at = queue_current();
            break;
        case ACTION_WPS_BROWSE:
            if (show_queue)
                show_queue = false;
            else if (show_credits)
                show_credits = false;
            else if (browsing)  /* first press returns to the live line */
                browsing = false;
            else
                return AL_QUIT;
            break;
        case ACTION_WPS_STOP:
            rb->audio_stop();
            return AL_QUIT;
        default:
            if (rb->default_event_handler(action) == SYS_USB_CONNECTED)
                return AL_USB;
            break;
    }
    return AL_STAY;
}

/* Ease towards where the current line belongs. Returns true while moving. */
static bool update_scroll(int current, long pos, long ticks)
{
    int target, diff, move;

    if (nlines == 0)
        return false;
    if (kind == LYR_PLAIN && !browsing && !tapping)
    {
        /* no timing: drift through the text along with the song */
        int range = MAX(0, column_h - VIEW_H * 2 / 3);
        target = track.length > 0 ?
                 (int)((long long)pos * range * 16 / track.length) : 0;
    }
    else
        target = (lines[current].y + lines[current].h / 2
                  - VIEW_H * 2 / 5) * 16;

    if (scroll_fp == -1)        /* first frame of a song: no animation */
    {
        scroll_fp = target == -1 ? 0 : target;
        return true;
    }
    diff = target - scroll_fp;
    if (diff == 0)
        return false;
    move = diff * MIN(ticks, 25) / 25;
    if (move == 0)
        move = diff > 0 ? 1 : -1;
    if (diff > -16 && diff < 16)
        move = diff;
    scroll_fp += move;
    if (scroll_fp == -1)        /* reserved */
        scroll_fp = 0;
    return true;
}

static int run(void)
{
    long last_tick = *rb->current_tick, last_playing = last_tick;
    unsigned last_state = 0;
    bool first = true, redraw = true;

    while (true)
    {
        struct mp3entry *id3 = rb->audio_current_track();
        int status = rb->audio_status(), action, ret, current;
        int credit, strength = 256;
        long now = *rb->current_tick, ticks = now - last_tick, pos;
        bool playing = status & AUDIO_STATUS_PLAY, moving, card;
        unsigned state;

        last_tick = now;
        track.paused = status & AUDIO_STATUS_PAUSE;
        if (playing && !track.paused)
            listened_ticks += ticks;

        if (playing && id3 && id3->path[0])
        {
            if (rb->strcmp(id3->path, track.path) || finished)
            {
                new_track(id3, !first || id3->elapsed < 2000);
                first = false;
                redraw = true;
            }
            track.elapsed = id3->elapsed;
            track.length = id3->length;
            /* the playlist position can lag behind the track change */
            if (credits.parts > 1)
            {
                if (track.elapsed < credits.start ||
                    (credits.next >= 0 && track.elapsed >= credits.next))
                {
                    int before = credits.part;
                    load_credits(track.elapsed);
                    if (credits.part != before)
                        start_card(!browsing && seek_to < 0);
                    redraw = true;
                }
            }
            else if (track.number != rb->playlist_get_display_index())
            {
                track.number = rb->playlist_get_display_index();
                redraw = true;
            }
        }
        if (playing)
            last_playing = now;
        else if (!finished && TIME_AFTER(now, last_playing + HZ/2))
        {
            if (tapping)
                end_tapping();
            finished = true;
            finished_since = now;
            browsing = show_credits = false;
            redraw = true;
        }

        if (browsing && TIME_AFTER(now, browse_until))
            browsing = false;
        if (card_until && TIME_AFTER(now, card_until))
            card_until = 0;
        if (toast[0] && TIME_AFTER(now, toast_until))
            toast[0] = '\0';

        pos = seek_to >= 0 ? seek_to : track.elapsed;
        current = browsing ? browse_line : kind == LYR_SYNCED ? line_at(pos) :
                  tapping ? MIN(tap_line, tap_last(nlines)) : 0;
        card = (card_until || kind < LYR_PLAIN) && !show_credits &&
               !show_queue;
        credit = show_credits || show_queue || finished ? SHOW_LYRICS :
                 !card ? break_credit(current, pos, &strength) :
                 kind < LYR_PLAIN && !card_until ? listening_credit(pos, &strength) :
                 SHOW_COVER;
        moving = !finished && !card && !show_credits && !show_queue &&
                 update_scroll(current, pos, ticks);

        /* redraw only if something visible changed: saves battery */
        state = track.length > 0 ? pos * TEXT_W / track.length : 0;
        state = state * 31 + current;
        state = state * 31 + (browsing | track.paused << 1 | card << 2 |
                              finished << 3 | (toast[0] != 0) << 4);
        state = state * 31 + (seek_to >= 0 ? seek_to / 1000 + 1 : 0);
        if (credit >= 0 || (!card && kind == LYR_SYNCED && is_blank(current)))
            state = state * 31 + pos / (strength < 256 ? 30 : 100);
        state = state * 31 + credit + 1;
        if (finished)
            state = state * 31 + finished_note() * 8 + note_part / 32;
        state = state * 31 + (tapping ? tap_line + 1 : 0);
        state = state * 31 + (card ? card_note() : 0) + show_credits;
        state = state * 31 + (show_queue ? queue_current() * 512 + queue_at + 1 : 0);
        if (state != last_state || moving || redraw)
        {
            draw_background();
            if (show_queue)
            {
                draw_queue();
                draw_header(pos);
                draw_footer(pos);
            }
            else if (finished)
                draw_finished();
            else
            {
                if (show_credits)
                {
                    draw_credits();
                    draw_header(pos);
                }
                else if (card && credit < 0)
                    draw_track_card();
                else if (credit != SHOW_LYRICS)
                {
                    draw_break(credit, strength,
                               card ? -1 : gap_progress(current, pos));
                    draw_header(pos);
                }
                else
                {
                    draw_lyrics(current, pos);
                    draw_header(pos);
                    if (tapping)
                        draw_tap_help();
                }
                draw_footer(pos);
            }
            draw_toast();
            rb->lcd_update();
            last_state = state;
            redraw = show_queue && queue_loading;   /* read the next title */
        }

        action = rb->get_custom_action(CONTEXT_PLUGIN, moving ? HZ/33 : HZ/20,
                                       al_context);
        if (action == ACTION_NONE)
            continue;
        ret = handle_action(action);
        if (ret != AL_STAY)
            return ret;
        redraw = true;
    }
}

enum plugin_status plugin_start(const void *parameter)
{
    int ret;
    (void)parameter;

    if (!(rb->audio_status() & AUDIO_STATUS_PLAY))
    {
        rb->splashf(HZ*2, "Start an album first");
        return PLUGIN_OK;
    }

    work_buf = rb->plugin_get_buffer(&work_size);
    ALIGN_BUFFER(work_buf, work_size, 32);
    configfile_load(CFG_FILE, config, ARRAYLEN(config), 1);
    cfg_size = MAX(0, MIN(cfg_size, 3));
    cfg_show = MAX(0, MIN(cfg_show, 2));
    tint = default_tint;

    /* not FONT_UI: in 4.0 that is not the theme's font inside a plugin */
    font_theme = rb->screens[SCREEN_MAIN]->getuifont();
    if (!cfg_asked)
        offer_menu_entry();
    load_fonts();

    rb->viewportmanager_theme_enable(SCREEN_MAIN, false, NULL);
    apply_backlight();

    ret = run();

#ifdef HAVE_BACKLIGHT
    backlight_use_settings();
#endif
    rb->lcd_set_viewport(NULL);
    rb->lcd_set_drawmode(DRMODE_SOLID);
    rb->lcd_setfont(FONT_UI);
    rb->viewportmanager_theme_undo(SCREEN_MAIN, false);
    if (loaded_small >= 0)
        rb->font_unload(loaded_small);
    if (loaded_lyric >= 0)
        rb->font_unload(loaded_lyric);
    if (loaded_wide >= 0)
        rb->font_unload(loaded_wide);

    if (ret == AL_USB)
        return PLUGIN_USB_CONNECTED;
    return (rb->audio_status() & AUDIO_STATUS_PLAY) ? PLUGIN_GOTO_WPS
                                                    : PLUGIN_OK;
}

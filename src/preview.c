#define _POSIX_C_SOURCE 200809L
#include "preview.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int smaller(int a, int b)
{
    return a < b ? a : b;
}
static int larger(int a, int b)
{
    return a > b ? a : b;
}

static bool path_for(char path[PATH_MAX], bool create)
{
    const char *dir = getenv("XDG_CONFIG_HOME");
    const char *suffix = "";
    if (!dir || *dir != '/') {
        dir = getenv("HOME");
        if (!dir || *dir != '/')
            return false;
        suffix = "/.config";
    }
    int n = snprintf(path, PATH_MAX, "%s%s", dir, suffix);
    if (n <= 0 || n >= PATH_MAX - 40)
        return false;
    if (create && mkdir(path, 0700) && errno != EEXIST)
        return false;
    strcat(path, "/cute-preview.conf");
    return true;
}

int cp_read_width(void)
{
    char path[PATH_MAX], buf[48];
    if (!path_for(path, false))
        return CP_DEFAULT;
    // Never let a FIFO in the config directory block the desktop.
    int fd = open(path, O_RDONLY | O_CLOEXEC | O_NONBLOCK | O_NOFOLLOW);
    if (fd < 0)
        return CP_DEFAULT;
    struct stat st;
    ssize_t n = -1;
    if (!fstat(fd, &st) && S_ISREG(st.st_mode) && st.st_size < (off_t)sizeof buf)
        n = read(fd, buf, sizeof buf - 1);
    close(fd);
    if (n <= 0 || n != st.st_size)
        return CP_DEFAULT;
    buf[n] = 0;
    char *end;
    long w = strtol(buf, &end, 10);
    if (*end == '\n')
        ++end;
    if (end != buf + n || w < CP_MIN || w > CP_MAX || w % CP_STEP)
        return CP_DEFAULT;
    return (int)w;
}

bool cp_save_width(int w)
{
    char path[PATH_MAX], tmp[PATH_MAX];
    if (w < CP_MIN || w > CP_MAX || w % CP_STEP || !path_for(path, true))
        return false;
    strcpy(tmp, path);
    strcat(tmp, ".XXXXXX");
    int fd = mkstemp(tmp);
    if (fd < 0)
        return false;
    bool ok = dprintf(fd, "%d\n", w) == 4;
    if (close(fd) || !ok || rename(tmp, path)) {
        unlink(tmp);
        return false;
    }
    return true;
}

static int centered(int c, int length, int start, int limit)
{
    return larger(start, smaller(c - length / 2, start + limit - length));
}

bool cp_layout(struct cp_grid *g, int width, int total, int page, enum cp_edge edge, struct cp_rect work,
               int center, int side, bool captions, const struct cp_rect *sizes)
{
    *g = (struct cp_grid){0};
    if (total < 1)
        return false;
    bool bottom = edge == CP_BOTTOM;
    int maxw = bottom            ? work.w
               : edge == CP_LEFT ? work.x + work.w - side - CP_DOCK_GAP
                                 : side - CP_DOCK_GAP - work.x;
    int maxh = bottom ? side - CP_DOCK_GAP - work.y : work.h;
    maxh -= CP_HEADER;
    int label = captions ? CP_CAPTION : 0;
    int footer = 0, tw, th, capacity;
    for (;;) {
        tw = smaller(width, smaller(maxw - CP_PAD * 2, (maxh - CP_PAD * 2 - label - footer) * 8 / 5));
        if (tw < 96)
            return false;
        th = tw * 5 / 8 + label;
        int room = bottom ? maxw : maxh - footer;
        capacity = smaller(CP_PAGE, (room - CP_PAD * 2 + CP_GAP) / ((bottom ? tw : th) + CP_GAP));
        if (total <= capacity || footer)
            break;
        footer = CP_FOOTER;
    }
    if (capacity < 1)
        return false;
    int slots = smaller(total, capacity);
    g->total = total;
    g->capacity = capacity;
    g->first = larger(0, smaller(page, (total - 1) / capacity)) * capacity;
    g->count = smaller(slots, total - g->first);
    struct cp_rect *p = &g->popup;
    p->w = CP_PAD * 2 + tw + (bottom ? (slots - 1) * (tw + CP_GAP) : 0);
    p->h = CP_PAD * 2 + CP_HEADER + th + footer + (bottom ? 0 : (slots - 1) * (th + CP_GAP));
    // Fit unpaged groups to their windows. In a row, all titles share a
    // baseline. A paged group keeps its footprint so its arrows never move.
    int spans[CP_PAGE];
    for (int i = 0; i < g->count; ++i)
        spans[i] = bottom ? tw : th;
    if (sizes && !footer) {
        int cross = 0, length = (slots - 1) * CP_GAP;
        for (int i = 0; i < slots; ++i) {
            struct cp_rect image = {0, 0, tw, th - label};
            if (sizes[i].w > 0 && sizes[i].h > 0)
                image = cp_fit(image, sizes[i].w, sizes[i].h);
            int w = larger(96, image.w), h = larger(60, image.h) + label;
            spans[i] = bottom ? w : h;
            cross = larger(cross, bottom ? h : w);
            length += spans[i];
        }
        p->w = CP_PAD * 2 + (bottom ? length : cross);
        p->h = CP_PAD * 2 + CP_HEADER + (bottom ? cross : length);
    }
    p->x = bottom            ? centered(center, p->w, work.x, work.w)
           : edge == CP_LEFT ? side + CP_DOCK_GAP
                             : side - CP_DOCK_GAP - p->w;
    p->y = bottom ? side - CP_DOCK_GAP - p->h : centered(center, p->h, work.y, work.h);
    // Keep the pager stationary and center the shorter final row or column.
    int pos = (slots - g->count) * ((bottom ? tw : th) + CP_GAP) / 2;
    for (int i = 0; i < g->count; i++) {
        g->tile[i] = (struct cp_rect){CP_PAD + (bottom ? pos : 0), CP_PAD + CP_HEADER + (bottom ? 0 : pos),
                                      bottom ? spans[i] : p->w - 2 * CP_PAD,
                                      bottom ? p->h - CP_HEADER - 2 * CP_PAD - footer : spans[i]};
        pos += spans[i] + CP_GAP;
        g->image[i] = g->tile[i];
        g->image[i].h -= label;
    }
    return true;
}

struct cp_hit cp_hit_test(const struct cp_grid *g, double x, double y)
{
    for (int i = 0; i < g->count; ++i) {
        struct cp_rect r = g->tile[i];
        double dx = x - r.x, dy = y - r.y;
        if (dx < 0 || dx >= r.w || dy < 0 || dy >= r.h)
            continue;
        double u = x - g->image[i].x - CP_CLOSE_OFFSET;
        double v = y - g->image[i].y - CP_CLOSE_OFFSET;
        return (struct cp_hit){u * u + v * v <= 13 * 13 ? CP_CLOSE : CP_ACTIVATE, i};
    }
    if (g->total > g->capacity && y >= g->popup.h - 36 && y < g->popup.h - 4) {
        double dx = x - g->popup.w / 2.0;
        if (dx >= -70 && dx <= -34 && g->first)
            return (struct cp_hit){CP_PREV, -1};
        if (dx >= 34 && dx <= 70 && g->first + g->count < g->total)
            return (struct cp_hit){CP_NEXT, -1};
    }
    return (struct cp_hit){CP_NONE, -1};
}

struct cp_rect cp_fit(struct cp_rect box, int width, int height)
{
    if (width <= 0 || height <= 0)
        return (struct cp_rect){0};
    double scale = fmin((double)box.w / width, (double)box.h / height);
    int w = larger(1, (int)lround(width * scale)), h = larger(1, (int)lround(height * scale));
    return (struct cp_rect){box.x + (box.w - w) / 2, box.y + (box.h - h) / 2, w, h};
}

struct cp_hit cp_release(const struct cp_grid *g, struct cp_hit *pressed, double x, double y)
{
    struct cp_hit hit = cp_hit_test(g, x, y);
    struct cp_hit down = *pressed;
    *pressed = (struct cp_hit){CP_NONE, -1};
    if (hit.action == down.action && hit.index == down.index)
        return hit;
    return (struct cp_hit){CP_NONE, -1};
}

struct cp_rect cp_capture_size(struct cp_rect tile, double scale, int width, int height)
{
    // Bound GPU readback and retained pixels on HiDPI screens.
    double ratio = fmin(1.5, fmax(1.0, scale));
    tile.w = (int)(tile.w * ratio);
    tile.h = (int)((tile.h) * ratio);
    return cp_fit(tile, width, height);
}

static uint32_t channel(uint32_t c, uint32_t a)
{
    return a ? smaller(255, (c * 255 + a / 2) / a) : 0;
}

void cp_pixels(uint32_t *out, const uint8_t *rgba, int count)
{
    for (int x = 0; x < count; x++, rgba += 4) {
        uint32_t a = rgba[3];
        out[x] = a << 24 | channel(rgba[0], a) << 16 | channel(rgba[1], a) << 8 | channel(rgba[2], a);
    }
}

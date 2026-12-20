#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#include "preview.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(void)
{
    char config[] = "build/config.XXXXXX", path[96];
    assert(mkdtemp(config));
    char *full = realpath(config, NULL);
    assert(full && !setenv("XDG_CONFIG_HOME", full, 1));
    free(full);
    assert(cp_read_width() == CP_DEFAULT);
    assert(!cp_save_width(999));
    for (int w = CP_MIN; w <= CP_MAX; w += CP_STEP) {
        assert(cp_save_width(w) && cp_read_width() == w);
        for (int edge = 0; edge <= 2; edge++) {
            for (int total = 1; total <= 36; total++) {
                int side = edge == CP_BOTTOM ? 682 : edge == CP_LEFT ? 72 : 1208;
                struct cp_rect work = {0, 32, 1280, 720};
                struct cp_grid g;
                int seen = 0;
                for (int page = 0; seen < total; page++) {
                    assert(cp_layout(&g, w, total, page, edge, work, page % 2 ? -20 : 1500, side));
                    assert(g.first == seen && g.count > 0 && g.count <= CP_PAGE);
                    assert(g.popup.x >= 0 && g.popup.x + g.popup.w <= 1280);
                    assert(g.popup.y >= 32 && g.popup.y + g.popup.h <= 752);
                    for (int i = 0; i < g.count; ++i) {
                        struct cp_rect r = g.tile[i];
                        assert(r.w == w && r.x + r.w <= g.popup.w && r.y + r.h <= g.popup.h);
                        struct cp_hit hit = cp_hit_test(&g, r.x + 17, r.y + 17);
                        assert(hit.action == CP_CLOSE && hit.index == i);
                        assert(cp_release(&g, &hit, r.x + 70, r.y + 50).action == CP_NONE);
                        assert(hit.action == CP_NONE);
                        struct cp_rect cap = cp_capture_size(r, 4.0, 1600, 1000);
                        assert(cap.w == w * 3 / 2);
                        hit = cp_hit_test(&g, r.x + r.w / 2, r.y + r.h / 2);
                        assert(hit.action == CP_ACTIVATE && hit.index == i);
                    }
                    seen += g.count;
                    if (seen < total)
                        assert(cp_hit_test(&g, g.popup.w / 2 + 52, g.popup.h - 20).action == CP_NEXT);
                    if (page > 0)
                        assert(cp_hit_test(&g, g.popup.w / 2 - 52, g.popup.h - 20).action == CP_PREV);
                }
                assert(seen == total);
            }
        }
    }
    snprintf(path, sizeof path, "%s/cute-preview.conf", config);
    FILE *f = fopen(path, "w");
    assert(f && fprintf(f, "192oops") > 0 && !fclose(f));
    assert(cp_read_width() == CP_DEFAULT);
    assert(!unlink(path) && !rmdir(config));
    uint8_t rgba[] = {128, 0, 0, 128, 255, 255, 255, 0, 23, 45, 67, 255};
    uint32_t out[3];
    cp_pixels(out, rgba, 3);
    assert(out[0] == 0x80ff0000 && out[1] == 0 && out[2] == 0xff172d43);
    struct cp_rect r = cp_fit((struct cp_rect){0, 0, 240, 150}, 300, 600);
    assert(r.w == 75 && r.h == 150 && r.x == 82);
    puts("C layout, paging, pointer, pixel conversion and settings tests passed.");
}

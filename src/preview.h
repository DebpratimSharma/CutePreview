#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    CP_MIN = 160,
    CP_MAX = 384,
    CP_DEFAULT = 240,
    CP_STEP = 16,
    CP_PAD = 12,
    CP_GAP = 12,
    CP_HEADER = 28,
    CP_CAPTION = 24,
    CP_FOOTER = 32,
    CP_RADIUS = 20,
    CP_CLOSE_OFFSET = 16,
    CP_DOCK_GAP = 8,
    CP_PAGE = 6,
    CP_DELAY_MS = 280,
    CP_LEAVE_MS = 320
};
enum cp_edge { CP_LEFT, CP_BOTTOM, CP_RIGHT };
enum cp_action { CP_NONE, CP_ACTIVATE, CP_CLOSE, CP_PREV, CP_NEXT };
struct cp_rect {
    int x, y, w, h;
};
struct cp_grid {
    struct cp_rect popup, tile[CP_PAGE], image[CP_PAGE];
    int count, first, total, capacity;
};
struct cp_hit {
    enum cp_action action;
    int index;
};

int cp_read_width(void);
bool cp_save_width(int width);
bool cp_layout(struct cp_grid *g, int width, int total, int page, enum cp_edge edge, struct cp_rect work,
               int center, int side, bool captions, const struct cp_rect *sizes);
struct cp_hit cp_hit_test(const struct cp_grid *g, double x, double y);
struct cp_hit cp_release(const struct cp_grid *g, struct cp_hit *pressed, double x, double y);
struct cp_rect cp_capture_size(struct cp_rect tile, double scale, int width, int height);
struct cp_rect cp_fit(struct cp_rect box, int width, int height);
void cp_pixels(uint32_t *out, const uint8_t *rgba, int count);
int cp_settings_ui(int argc, char **argv, const char *screenshot);

#ifdef __cplusplus
}
#endif

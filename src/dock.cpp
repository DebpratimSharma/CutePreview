#include "dock_preview.h"
#include "preview.h"

#include "compositor/compositor.h"
#include "core/main_loop.h"
#include "scene/node.h"
#include "shell/common/task_windows.h"
#include "shell/dock/dock.h"
#include "shell/dock/dock_tooltip.h"
#include "shell/dock/dock_window.h"
#include "shell/shell_host.h"
#include "shell/shell_data.h"
#include "shell/shell_style.h"
#include "shell/shell_window.h"
#include "ui/bitmap.h"
#include "ui/bubble_shape.h"
#include "ui/embedded_window.h"
#include "ui/event.h"
#include "ui/image.h"
#include "ui/icon_image.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "wm/window.h"
#include "wm/window_manager.h"
#include <algorithm>
#include <cmath>
#include <chrono>

namespace cutefish::shell
{
using namespace std::chrono_literals;
namespace
{
ui::RectF rect(cp_rect r)
{
    return {double(r.x), double(r.y), double(r.w), double(r.h)};
}

ui::Image pixels(const ui::Bitmap &bitmap)
{
    if (bitmap.isNull())
        return {};
    const auto rgba = bitmap.converted(ui::Bitmap::Format::Rgba8888Premultiplied);
    ui::Image image(rgba.width(), rgba.height());
    for (int y = 0; y < rgba.height(); ++y)
        cp_pixels(image.bits() + size_t(y) * rgba.width(), rgba.constScanLine(y), rgba.width());
    return image;
}
} // namespace

// One non-grabbing embedded popup. Its images and frame callback have the
// same lifetime as the visible page. No desktop captures or disk cache.
class DockPreview::Strip final : public ui::View
{
    DockPreview *owner;
    cp_grid grid;
    struct Item {
        uint64_t id;
        bool active;
        ui::Image image;
    };
    std::vector<Item> items;
    cp_hit hot{CP_NONE, -1}, down{CP_NONE, -1};
    base::Subscription frame;
    int nextImage = 0;

    void caption(const std::string &title, ui::RectF r, bool heading = false)
    {
        auto label = addChild<ui::Label>(title);
        label->setGeometry(r);
        label->setElide(ui::Label::Elide::Middle);
        label->setFontSize(heading ? 13 : 12);
        label->setWeight(heading ? 600 : 500);
        label->setTextAlignment(heading ? ui::Label::TextAlignment::Left
                                        : ui::Label::TextAlignment::Center);
        label->setVerticallyCentered(true);
    }

    void fitImage(int i)
    {
        auto &image = items[i].image;
        if (!image.isNull())
            grid.image[i] = cp_fit(grid.image[i], image.width(), image.height());
    }

    void capture(render::Renderer &renderer)
    {
        // At most one GPU readback per composition, at thumbnail resolution.
        while (nextImage < grid.count) {
            const int i = nextImage++;
            auto &item = items[i];
            if (!item.image.isNull())
                continue;
            auto w = owner->shell->windowManager()->windowById(item.id);
            if (!w || w->isShellWindow() || !w->node() || w->node()->isExcludedFromCapture() ||
                !w->node()->isVisible() || w->bounds().isEmpty())
                continue;
            auto ctx = renderer.outputContext();
            const auto bounds = w->bounds();
            const auto fit = cp_capture_size(grid.image[i], ctx.scale, bounds.width(), bounds.height());
            ctx.logicalViewport = bounds;
            ctx.nativeTargetSize = {fit.w, fit.h};
            ctx.nativeContentRect = base::Rect(base::Point(), ctx.nativeTargetSize);
            ctx.scale = double(fit.w) / bounds.width();
            ctx.transform = 0;
            // Capture the window contents without sampling or advancing the opening fade.
            item.image = pixels(renderer.captureImage(ctx, ctx.nativeTargetSize,
                                                      [&] { w->node()->renderForCapture(renderer); }));
            fitImage(i);
            requestPaint();
            break;
        }
        if (nextImage >= grid.count)
            frame.reset();
    }

    void hoverChanged() override
    {
        if (isHovered())
            owner->dismissTimer.stop();
        else {
            hot = {CP_NONE, -1};
            requestPaint();
            owner->leave();
        }
    }
    void hoverMove(const ui::PointerEvent &e) override
    {
        auto hit = cp_hit_test(&grid, e.position.x, e.position.y);
        if (hot.index != hit.index || hot.action != hit.action) {
            hot = hit;
            requestPaint();
        }
    }
    void pointerPress(const ui::PointerEvent &e) override
    {
        if (e.button == ui::MouseButton::Left)
            down = cp_hit_test(&grid, e.position.x, e.position.y);
    }
    void pointerRelease(const ui::PointerEvent &e) override
    {
        if (e.button != ui::MouseButton::Left)
            return;
        auto hit = cp_release(&grid, &down, e.position.x, e.position.y);
        if (hit.action == CP_NONE)
            return;
        if (hit.action == CP_PREV || hit.action == CP_NEXT) {
            owner->deferPage(owner->page + (hit.action == CP_PREV ? -1 : 1));
            return;
        }
        owner->select(items[hit.index].id, hit.action == CP_CLOSE);
    }

    void paint(ui::Painter &p) override
    {
        const auto &t = ui::Theme::current();
        auto transparent = ui::Color::fromArgb(0);
        p.drawSmoothRectangle(localRect(), CP_RADIUS, t.background.withAlpha(.46), 1,
                              t.text.withAlpha(.14));
        for (int i = 0; i < grid.count; ++i) {
            const auto &item = items[i];
            auto &r = grid.image[i];
            bool hover = i == hot.index;
            if (!item.image.isNull()) {
                auto target = rect(r);
                p.drawShadow(target, 10, 3, ui::Color::fromArgb(0x25000000), {0, 1});
                p.save();
                p.clipRoundedRect(target, 10, ui::Corners::Continuous);
                p.drawImage(item.image, target);
                p.restore();
                p.drawSmoothRectangle(target, 10, transparent, 1, t.text.withAlpha(.12));
            } else {
                // A title and a native window glyph stay actionable even for
                // a hidden client with no renderable surface or saved image.
                double x = r.x + r.w * .5, y = r.y + r.h * .5;
                p.drawSmoothRectangle(rect(r), 10, t.text.withAlpha(.045));
                p.drawSmoothRectangle({x - 19, y - 14, 38, 28}, 6, transparent, 2, t.text.withAlpha(.32));
                p.drawSmoothRectangle({x - 18, y - 7, 36, 2}, 1, t.text.withAlpha(.32));
            }
            if (hover || item.active) {
                // Surround the image without covering its contents or the title.
                ui::RectF ring{r.x - 3., r.y - 3., r.w + 6., r.h + 6.};
                p.drawSmoothRectangle(ring, 13, transparent, hover ? 2 : 1,
                                      t.highlight.withAlpha(hover ? .92 : .42));
            }
            if (hover) {
                double x = r.x + CP_CLOSE_OFFSET, y = r.y + CP_CLOSE_OFFSET;
                ui::RectF plate{x - 9, y - 9, 18, 18};
                p.drawShadow(plate, 9, 3, ui::Color::fromArgb(0x55000000), {0, 1});
                p.drawRoundedRect(plate, {9}, ui::Color::rgb(hot.action == CP_CLOSE ? 0xe33340 : 0xff535d));
                for (double sign : {-1., 1.})
                    p.drawLine({x - 3.5, y - 3.5 * sign}, {x + 3.5, y + 3.5 * sign},
                               ui::Color::rgb(0xffffff), 1.8 * p.scale());
            }
        }
        if (grid.total > grid.capacity) {
            for (int dir : {-1, 1}) {
                double x = grid.popup.w * .5 + dir * 52, y = grid.popup.h - 20;
                bool on = dir < 0 ? grid.first > 0 : grid.first + grid.count < grid.total;
                if (hot.action == (dir < 0 ? CP_PREV : CP_NEXT))
                    p.drawSmoothRectangle({x - 16, y - 13, 32, 26}, 8, t.highlight.withAlpha(.2));
                for (double sign : {-1., 1.})
                    p.drawLine({x - dir * 2, y + sign * 5}, {x + dir * 3, y},
                               t.text.withAlpha(on ? .9 : .2), 1.6 * p.scale());
            }
        }
    }

  public:
    Strip(DockPreview *o, cp_grid g, const std::vector<DockModel::WindowInfo> &list, const DockItem &app,
          bool captions)
        : owner(o), grid(g)
    {
        setTracksHover(true);

        auto icon = addChild<ui::IconImage>(app.iconName, 36);
        icon->setFallbackName("application-x-desktop");
        icon->setGeometry({CP_PAD, CP_PAD, 18, 18});
        caption(app.visibleName.empty() ? app.id : app.visibleName,
                {CP_PAD + 24, CP_PAD - 1, double(grid.popup.w - 2 * CP_PAD - 24), 20}, true);

        items.reserve(grid.count);
        for (int i = 0; i < grid.count; ++i) {
            const auto &info = list[grid.first + i];
            auto &item = items.emplace_back(info.id, info.active, ui::Image{});
            if (auto saved = owner->shell->taskWindows().minimizedSnapshot(info.id))
                item.image = pixels(*saved);
            fitImage(i);
            auto r = rect(grid.tile[i]);
            if (captions)
                caption(info.title,
                        {r.x + 4, r.bottom() - double(CP_CAPTION) + 3, r.width - 8, CP_CAPTION});
        }
        if (grid.total > grid.capacity)
            caption(std::to_string(grid.first / grid.capacity + 1) + " / " +
                        std::to_string((grid.total - 1) / grid.capacity + 1),
                    {grid.popup.w * .5 - 34, double(grid.popup.h - 34), 68, 28});
        frame = owner->shell->compositor()->outputRendered.connect([this](auto &r) { capture(r); });
    }
    bool acceptsPointer() const override { return true; }
};

DockPreview::DockPreview(DockWindow *d, Shell *s, DockTooltip *t)
    : dock(d), shell(s), tip(t), showTimer(core::mainLoop()), dismissTimer(core::mainLoop()),
      action(core::mainLoop())
{
    action.setSingleShot(true);
    showTimer.setSingleShot(true);
    showTimer.onTimeout = [this] { present(); };
    dismissTimer.setSingleShot(true);
    dismissTimer.onTimeout = [this] { hide(); };
}
DockPreview::~DockPreview()
{
    hide();
}

bool DockPreview::arm(const std::string &app, int c, int s)
{
    if (app != key)
        hide();
    if (app.empty() || dock->isDraggingIcon())
        return false;
    center = c;
    side = s;
    dismissTimer.stop();
    if (popup)
        return true;
    if (!showTimer.isActive()) {
        auto &model = dock->dock().applications();
        int row = model.indexOf(app);
        if (row < 0 || model.at(row).windows.empty())
            return false;
        key = app;
        showTimer.start(std::chrono::milliseconds(CP_DELAY_MS));
    }
    return false;
}

bool DockPreview::leave()
{
    if (!popup) {
        showTimer.stop();
        return false;
    }
    if (!popup->contentView()->isHovered())
        dismissTimer.start(std::chrono::milliseconds(CP_LEAVE_MS));
    return true;
}

void DockPreview::hide()
{
    removed.reset();
    added.reset();
    outputs.reset();
    key.clear();
    page = 0;
    if (popup) {
        auto old = std::move(popup);
        old->hide();
        old.reset();
        shell->releaseFreedMemorySoon();
    }
    dismissTimer.stop();
    showTimer.stop();
}

// Dispatch after pointer release, outside the view being destroyed. Recheck
// the stable ID if the client exited in the meantime.
void DockPreview::select(uint64_t target, bool close)
{
    action.onTimeout = [this, target, close] {
        hide();
        if (!shell->taskWindows().window(target))
            return;
        if (close)
            shell->taskWindows().close(target);
        else
            dock->dock().applications().activateWindow(target);
    };
    action.start(0ms);
}

void DockPreview::deferPage(int next)
{
    page = next;
    showTimer.start(0ms);
}

void DockPreview::present()
{
    auto &model = dock->dock().applications();
    int row = model.indexOf(key);
    if (row < 0)
        return hide();
    const auto &app = model.at(row);
    auto list = model.windows(key);
    bool captions = std::any_of(list.begin(), list.end(), [&](const auto &w) {
        return !w.title.empty() && w.title != app.visibleName;
    });
    auto output = shell->output({});
    if (list.empty() || !output || dock->openMenu() || dock->isDraggingIcon())
        return hide();
    auto area = shell->workArea(*output);
    auto parent = dock->window()->geometry();
    cp_rect sizes[CP_PAGE]{};
    if (list.size() <= CP_PAGE) {
        for (size_t i = 0; i < list.size(); ++i) {
            auto id = list[i].id;
            if (auto saved = shell->taskWindows().minimizedSnapshot(id))
                sizes[i] = {0, 0, saved->width(), saved->height()};
            else if (auto task = shell->taskWindows().window(id))
                sizes[i] = {0, 0, task->geometry.width(), task->geometry.height()};
        }
    }
    cp_grid grid;
    if (!cp_layout(&grid, cp_read_width(), int(list.size()), page,
                   cp_edge(dock->dock().settings().direction()),
                   {area.x() - parent.x(), area.y() - parent.y(), area.width(), area.height()}, center,
                   side, captions, sizes))
        return hide();
    page = grid.first / grid.capacity;
    const auto box = rect(grid.popup);
    ui::PopupPlacement placement;
    placement.anchorRect = {box.x, box.y, 1, 1};
    placement.anchor = ui::PopupAnchor::TopLeft;
    placement.gravity = ui::PopupAnchor::BottomRight;
    placement.flipX = placement.flipY = placement.slide = false;
    tip->hide();
    if (!popup) {
        popup = ui::Window::createPopup(dock->window()->window(), placement, false);
        auto refresh = [this](uint64_t) { deferPage(page); };
        removed = shell->taskWindows().windowRemoved.connect(refresh);
        added = shell->taskWindows().windowAdded.connect(refresh);
        outputs = shell->outputsChanged.connect([this] { hide(); });
    }
    popup->setContentView(std::make_unique<Strip>(this, grid, list, app, captions));
    popup->resize({box.width, box.height});
    popup->setPopupPlacement(placement);
    popup->show();
    auto host = shell->host()->windowFor(static_cast<ui::EmbeddedWindow *>(popup.get()));
    if (!host)
        return hide();
    ui::BubbleShape shape;
    shape.width = box.width;
    shape.height = box.height;
    shape.radius = CP_RADIUS;
    shape.arrowEdge = ui::BubbleShape::Edge::None;
    shape.continuousCorners = true;
    bool dark = ui::Theme::current().darkMode;
    auto glass = componentGlass(ShellComponent::DockTooltip,
                                dark ? popupGlass(.17, .17, .19, .62) : popupGlass(1, 1, 1, .62), dark);
    host->setBackgroundBlur(base::Rect(0, 0, grid.popup.w, grid.popup.h), 18, glass, shape.path());
}
} // namespace cutefish::shell

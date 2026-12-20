#pragma once
#include "base/timer.h"
#include "base/signal.h"
#include <memory>
#include <string>

namespace cutefish::ui
{
class Window;
}
namespace cutefish::shell
{
class DockWindow;
class Shell;
class DockTooltip;

class DockPreview
{
  public:
    DockPreview(DockWindow *, Shell *, DockTooltip *);
    ~DockPreview();
    bool arm(const std::string &app, int center, int side);
    bool leave();
    void hide();
    ui::Window *window() const { return popup.get(); }

  private:
    class Strip;
    void present();
    void deferPage(int next);
    void select(uint64_t target, bool close);
    DockWindow *dock;
    Shell *shell;
    DockTooltip *tip;
    std::string key;
    int center = 0, side = 0, page = 0;
    base::Timer showTimer, dismissTimer, action;
    base::Subscription removed, added, outputs;
    std::unique_ptr<ui::Window> popup;
};
} // namespace cutefish::shell

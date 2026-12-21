#include "preview.h"
#include "ui/application.h"
#include "ui/button.h"
#include "ui/image.h"
#include "ui/icon_image.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/slider.h"
#include "ui/theme.h"
#include "ui/window.h"
#include "ui/window_header.h"
#include <cmath>

using namespace cutefish::ui;
namespace
{
class Preferences final : public View
{
    int width = cp_read_width();
    Label *value, *hint, *caption;
    Slider *slider;
    IconImage *icon;
    RectF card;

    void update(int w)
    {
        width = w;
        slider->setValue(w);
        value->setText(std::to_string(w) + " px");
        double height = w * 5 / 8 + 2 * CP_PAD + CP_HEADER;
        card = {228 - w * .5 - double(CP_PAD), 189 - height * .5, double(w + 2 * CP_PAD), height};
        double left = card.x + double(CP_PAD), top = card.y + double(CP_PAD);
        icon->setGeometry({left, top, 18, 18});
        caption->setGeometry({left + 24, top - 1, w - 24., 20});
        requestPaint();
    }
    void save()
    {
        hint->setText(cp_save_width(width) ? "Hover over a dock icon to see the new size."
                                           : "Couldn’t save the size. Check your config folder.");
    }
    Label *label(std::string text, RectF r, Label::TextAlignment align = Label::TextAlignment::Left)
    {
        auto l = addChild<Label>(text);
        l->setGeometry(r);
        l->setTextAlignment(align);
        l->setVerticallyCentered(true);
        return l;
    }

  public:
    Preferences()
    {
        auto header = addChild<WindowHeader>(44);
        header->setGeometry({0, 0, 456, 44});
        header->setMaximizeEnabled(false);
        header->setButtonsCentered(true);
        label("Dock Previews", {96, 0, 264, 44}, Label::TextAlignment::Center)->setWeight(650);
        icon = addChild<IconImage>("cutefish-filemanager", 36);
        icon->setFallbackName("folder");
        caption = label("Files", {});
        caption->setFontSize(13);
        caption->setWeight(600);
        label("Preview width", {36, 344, 190, 26})->setWeight(600);
        value = label("", {290, 344, 130, 26}, Label::TextAlignment::Right);
        slider = addChild<Slider>();
        slider->setRange(CP_MIN, CP_MAX);
        slider->setStepSize(CP_STEP);
        slider->setSnapMode(Slider::SnapMode::SnapAlways);
        slider->setGeometry({32, 372, 392, 34});
        slider->onMoved = [this](double w) {
            update(int(std::round(w)));
            if (!slider->isPressed())
                save();
        };
        slider->onPressedChanged = [this] {
            if (!slider->isPressed())
                save();
        };
        auto reset = addChild<Button>("Reset");
        reset->setGeometry({354, 430, 82, 30});
        reset->onClicked = [this] {
            update(CP_DEFAULT);
            save();
        };
        hint = label("Hover over a dock icon to see the new size.", {22, 421, 315, 48});
        hint->setWrap(true);
        hint->setFontSize(12);
        update(width);
    }
    void paint(Painter &p) override
    {
        const auto &t = Theme::current();
        auto ink = t.text;
        p.drawSmoothRectangle({20, 334, 416, 82}, 15, t.secondBackground, 1, ink.withAlpha(.06));
        double w = width, h = w * 5 / 8, x = card.x + double(CP_PAD),
               y = card.y + double(CP_PAD + CP_HEADER);
        p.drawShadow(card, CP_RADIUS, 9, Color::fromArgb(0x21000000), {0, 4});
        p.drawSmoothRectangle(card, CP_RADIUS, t.secondBackground, 1, ink.withAlpha(.08));
        RectF body{x, y, w, h};
        p.save();
        p.clipRoundedRect(body, 10, Corners::Continuous);
        p.drawSmoothRectangle(body, 10, t.darkMode ? Color::rgb(0x252629) : Color::rgb(0xffffff));
        p.drawSmoothRectangle({x, y, .26 * w, h}, 0, t.highlight.withAlpha(.09));
        const unsigned colors[] = {0xff645e, 0xffbd41, 0x37c965};
        for (int i = 0; i < 3; i++)
            p.drawRoundedRect({x + w * (.04 + .034 * i), y + .04 * w, .022 * w, .022 * w}, {.011 * w},
                              Color::rgb(colors[i]));
        for (int i = 0; i < 6; i++) {
            double row = y + w * (.14 + .072 * i);
            if (i == 0)
                p.drawSmoothRectangle({x + .02 * w, row - .018 * w, .22 * w, .059 * w}, .015 * w,
                                      t.highlight.withAlpha(.18));
            p.drawSmoothRectangle({x + .044 * w, row, .024 * w, .024 * w}, .006 * w,
                                  t.highlight.withAlpha(.8));
            p.drawSmoothRectangle({x + .09 * w, row + .005 * w, (i % 2 ? .115 : .086) * w, .014 * w},
                                  .007 * w, ink.withAlpha(.23));
        }
        p.drawSmoothRectangle({x + .31 * w, y + .047 * w, .17 * w, .018 * w}, .009 * w, ink.withAlpha(.25));
        p.drawSmoothRectangle({x + .77 * w, y + .029 * w, .18 * w, .054 * w}, .022 * w, ink.withAlpha(.08));
        const char *icons[] = {"desktop", "documents", "download", "music", "pictures", "videos"};
        for (int i = 0; i < 6; i++) {
            double fx = x + (.33 + .226 * (i % 3)) * w, fy = y + (.134 + .232 * (i / 3)) * w;
            p.drawSvg(std::string("/usr/share/icons/Cutefish/places/scalable/folder-") + icons[i] + ".svg",
                      {fx, fy, .144 * w, .144 * w});
            p.drawSmoothRectangle({fx + .02 * w, fy + .16 * w, .104 * w, .013 * w}, .006 * w,
                                  ink.withAlpha(.21));
        }
        p.restore();
        p.drawSmoothRectangle(body, 10, Color::fromArgb(0), 1, ink.withAlpha(.09));
    }
};
} // namespace

int cp_settings_ui(int argc, char **argv, const char *screenshot)
{
    Application app(argc, argv,
                    screenshot ? Application::Platform::Headless : Application::Platform::Wayland);
    app.setApplicationId("cute-preview");
    Window win;
    win.setTitle("Dock Previews");
    win.setUserResizable(false);
    win.resize({456, 478});
    win.setContentView(std::make_unique<Preferences>());
    win.show();
    if (screenshot)
        return win.grab().savePng(screenshot) ? 0 : 1;
    return app.run();
}

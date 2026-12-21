// Exercise the actual Cutefish dock, input dispatch, window model and popup
// in the compositor project's isolated shell fixture.
#include "shell_components_test.cpp"
#include "preview.h"
#include "ui/image.h"

TEST_F(ShellComponentsTest, CutePreviewGroupedActivateAndClose)
{
    auto *dock = openDock("[Dock]\nPinned=files, terminal\nIconSize=42\nMagnifiedIconSize=64\n");
    shell::TaskWindow client;
    client.appId = "terminal";
    client.title = "Project";
    auto a = windows->add(client);
    client.title = "Downloads";
    client.minimized = true;
    auto b = windows->add(client);
    ui::Bitmap sample(base::Size(240, 150), ui::Bitmap::Format::Rgba8888Premultiplied);
    sample.fill(0xff396acc);
    windows->m_snapshots[b] = sample;
    auto &preview = dock->tooltip()->preview;
    ASSERT_TRUE(test::runUntil([&] {
        frame();
        return dock->dock().applications().windows("terminal").size() == 2 &&
               !dock->applicationPresentation()->isRunning();
    }));
    auto hover = [&] {
        auto p = centreOf(dock, dock->applicationIcon("terminal"));
        move(1, p.x(), p.y());
        return test::runUntil(
            [&] {
                frame();
                return preview.window() != nullptr;
            },
            std::chrono::seconds(2));
    };
    auto box = [&] {
        frame();
        return shell->host()->windowFor(static_cast<ui::EmbeddedWindow *>(preview.window()))->geometry();
    };
    auto list = dock->dock().applications().windows("terminal");
    ASSERT_TRUE(hover());
    auto r = box();
    ASSERT_EQ(r.width(), 2 * CP_DEFAULT + 2 * CP_PAD + CP_GAP);
    move(2, r.x() + 50, r.y() + 70);
    test::runFor(std::chrono::milliseconds(CP_LEAVE_MS + 80));
    ASSERT_NE(nullptr, preview.window());
    frame();
    ASSERT_TRUE(preview.window()->grab().savePng("build/hover.png"));
    click(3, r.x() + 50, r.y() + 70, BTN_LEFT);
    ASSERT_TRUE(test::runUntil([&] { return !preview.window(); }));
    ASSERT_EQ(1u, windows->requests.size());
    EXPECT_EQ("activate " + std::to_string(list[0].id), windows->requests.back());
    ASSERT_TRUE(hover());
    r = box();
    click(5, r.x() + CP_PAD + CP_DEFAULT + CP_GAP + CP_CLOSE_OFFSET,
          r.y() + CP_HEADER + CP_PAD + CP_CLOSE_OFFSET, BTN_LEFT);
    ASSERT_TRUE(test::runUntil([&] { return !preview.window(); }));
    ASSERT_EQ(2u, windows->requests.size());
    EXPECT_EQ("close " + std::to_string(list[1].id), windows->requests.back());
    ASSERT_TRUE(hover());
    windows->remove(a);
    test::runFor(std::chrono::milliseconds(50));
    ASSERT_NE(nullptr, preview.window());
    EXPECT_EQ(CP_DEFAULT + 2 * CP_PAD, box().width());
    windows->remove(b);
    ASSERT_TRUE(test::runUntil([&] {
        frame();
        return !preview.window();
    }));
    auto p = centreOf(dock, dock->applicationIcon("files"));
    move(8, p.x(), p.y());
    test::runFor(std::chrono::milliseconds(CP_DELAY_MS + 50));
    EXPECT_FALSE(preview.window());
}

TEST_F(ShellComponentsTest, CutePreviewCaptureAndDismiss)
{
    class CaptureRenderer : public testsupport::FakeRenderer
    {
      public:
        int count = 0;
        ui::Bitmap captureImage(const render::OutputRenderContext &ctx, const base::Size &size,
                                const std::function<void()> &paint) override
        {
            EXPECT_EQ(ctx.logicalViewport.width(), 800);
            EXPECT_EQ(size.width(), CP_DEFAULT);
            EXPECT_EQ(size.height(), CP_DEFAULT / 2);
            ++count;
            paint();
            ui::Bitmap bitmap(size, ui::Bitmap::Format::Rgba8888Premultiplied);
            bitmap.fill(0xff00ff00);
            return bitmap;
        }
    } capture;
    auto *dock = openDock("[Dock]\nPinned=files, terminal\n");
    auto surface = compositor.createSurface();
    auto w =
        manager.createWindow(surface.get(), {.requestedSize = {800, 400}, .applicationId = "terminal"});
    shell::TaskWindow client;
    client.id = w->id();
    client.appId = "terminal";
    windows->add(client);
    frame();
    auto &preview = dock->tooltip()->preview;
    auto p = centreOf(dock, dock->applicationIcon("terminal"));
    move(1, p.x(), p.y());
    ASSERT_TRUE(test::runUntil([&] {
        frame();
        return preview.window() != nullptr;
    }));
    compositor.outputRendered(capture);
    compositor.outputRendered(capture);
    EXPECT_EQ(1, capture.count);
    move(2, 50, 50);
    EXPECT_TRUE(test::runUntil([&] {
        frame();
        return !preview.window();
    }));
    EXPECT_TRUE(windows->requests.empty());
    manager.destroyWindow(w);
}

#include "egl_test_util.h"
TEST_F(ShellComponentsTest, CutePreviewOffscreenPixels)
{
    auto *dock = openDock("[Dock]\nPinned=files, terminal\n");
    auto surface = compositor.createSurface();
    auto w =
        manager.createWindow(surface.get(), {.requestedSize = {456, 478}, .applicationId = "terminal"});
    shell::TaskWindow client;
    client.title = "Dock Previews";
    client.id = w->id();
    client.appId = "terminal";
    windows->add(client);
    frame();
    auto &preview = dock->tooltip()->preview;
    auto p = centreOf(dock, dock->applicationIcon("terminal"));
    move(1, p.x(), p.y());
    ASSERT_TRUE(test::runUntil([&] {
        frame();
        return preview.window() != nullptr;
    }));
    frame();
    auto box = shell->host()->windowFor(static_cast<ui::EmbeddedWindow *>(preview.window()))->geometry();
    move(2, box.x() + 70, box.y() + 45);
    auto gpu = render::EglRendererTestAccess::create();
    ASSERT_TRUE(gpu);
    const EGLint attrs[] = {EGL_WIDTH, 640, EGL_HEIGHT, 480, EGL_NONE};
    auto egl = eglCreatePbufferSurface(gpu->eglDisplay(), gpu->eglConfig(), attrs);
    ASSERT_NE(EGL_NO_SURFACE, egl);
    render::EglRenderTarget target(gpu->eglDisplay(), egl, nullptr, {640, 480});
    render::TargetRetirement retire{gpu.get(), &target};
    gpu->setOutputContext({"test", {0, 0, 640, 480}, {640, 480}, 1.5, 0, 1});
    ASSERT_TRUE(gpu->beginFrame(&target));
    const auto image = ui::Image::fromFile("build/settings.png");
    ASSERT_EQ(image.width(), 456);
    auto texture = gpu->createTexture({456, 478}, reinterpret_cast<const uint8_t *>(image.bits()), 456 * 4,
                                      render::PixelFormat::Bgra8888);
    ASSERT_NE(nullptr, texture);
    auto node = w->node()->addChild(std::make_unique<scene::TextureNode>(texture.get()));
    node->setGeometry({0, 0, 456, 478});
    compositor.outputRendered(*gpu);
    w->node()->removeChild(node);
    texture.reset();
    gpu->cancelFrame();
    frame();
    auto result = preview.window()->grab();
    EXPECT_TRUE(result.savePng("build/thumbnail.png"));
    EXPECT_GT(result.pixel(130, CP_HEADER + 25).a, 245);
    EXPECT_GT(result.pixel(130, CP_HEADER + 25).g, 210);
    manager.destroyWindow(w);
}

TEST_F(ShellComponentsTest, CutePreviewPagesAndSize)
{
    auto *dock = openDock("[Dock]\nPinned=files, terminal\nDirection=0\n");
    shell::TaskWindow client;
    client.appId = "terminal";
    for (int i = 0; i < 9; ++i) {
        client.title = "Tab " + std::to_string(i);
        windows->add(client);
    }
    auto list = dock->dock().applications().windows("terminal");
    ASSERT_EQ(9u, list.size());
    auto &preview = dock->tooltip()->preview;
    auto temp = directory.filePath("config");
    std::string original = getenv("XDG_CONFIG_HOME") ? getenv("XDG_CONFIG_HOME") : "";
    setenv("XDG_CONFIG_HOME", temp.c_str(), 1);
    EXPECT_TRUE(cp_save_width(320));
    frame();
    auto p = centreOf(dock, dock->applicationIcon("terminal"));
    move(1, p.x(), p.y());
    bool shown = test::runUntil([&] {
        frame();
        return preview.window() != nullptr;
    });
    if (!shown)
        setenv("XDG_CONFIG_HOME", original.c_str(), 1);
    ASSERT_TRUE(shown);
    frame();
    auto geometry = [&] {
        return shell->host()->windowFor(static_cast<ui::EmbeddedWindow *>(preview.window()))->geometry();
    };
    auto r = geometry();
    EXPECT_EQ(320 + CP_PAD * 2, r.width());
    int n = (r.height() - 2 * CP_PAD - CP_HEADER - CP_FOOTER + CP_GAP) / (200 + CP_CAPTION + CP_GAP);
    EXPECT_GE(n, 1);
    EXPECT_LE(n, 6);
    click(2, r.x() + r.width() / 2 + 52, r.bottom() - 20, BTN_LEFT);
    test::runFor(std::chrono::milliseconds(50));
    frame();
    setenv("XDG_CONFIG_HOME", original.c_str(), 1);
    ASSERT_TRUE(preview.window());
    r = geometry();
    click(4, r.x() + 85, r.y() + 50, BTN_LEFT);
    ASSERT_TRUE(test::runUntil([&] { return !preview.window(); }));
    ASSERT_EQ(1u, windows->requests.size());
    EXPECT_EQ("activate " + std::to_string(list.at(n).id), windows->requests.back());
}

#include "ui/test_driver.h"

// Use harmless fixture commands to distinguish new-window actions, normal
// launches, private browsing, and activation of an existing window.
TEST_F(ShellComponentsTest, CutePreviewNewWindowMenu)
{
    const auto ordinary = directory.filePath("ordinary");
    const auto fresh = directory.filePath("new window");
    const auto other = directory.filePath("private");
    auto *dock = openDock("[Dock]\nPinned=files, terminal\n");
    shell::TaskWindow client;
    client.appId = "terminal";
    client.title = "Project";
    windows->add(client);
    auto fail = [](const std::string &message) { ADD_FAILURE() << message; };
    for (const std::string action : {"new-window", "new-empty-window"}) {
        auto entry =
            "[Desktop Entry]\nType=Application\nName=Terminal\nExec=/usr/bin/touch " + ordinary + " %U\n";
        entry += "Actions=new-private-window;" + action +
                 ";\n"
                 "[Desktop Action new-private-window]\nName=New Private Window\nExec=/usr/bin/touch " +
                 other + "\n[Desktop Action " + action + "]\nName=New Window\nExec=/usr/bin/touch \"" +
                 fresh + "\" %F\n";
        applications->add("terminal", entry);
        applications->scan();
        frame();
        auto p = centreOf(dock, dock->applicationIcon("terminal"));
        click(1, p.x(), p.y(), BTN_RIGHT);
        frame();
        ASSERT_TRUE(dock->openMenu());
        auto *popup = dock->openMenu()->window();
        ASSERT_TRUE(popup->grab().savePng("build/new-window.png"));
        ui::TestDriver menu(*popup, fail);
        EXPECT_TRUE(menu.showsText("Quit"));
        EXPECT_TRUE(menu.showsText("Project"));
        EXPECT_TRUE(menu.showsText("New Window"));
        ui::TestDriver driver(*dock->window()->window(), fail);
        ASSERT_TRUE(driver.choosePopupItem("New Window"));
        ASSERT_TRUE(test::runUntil([&] { return std::filesystem::exists(fresh); }));
        EXPECT_FALSE(std::filesystem::exists(other));
        EXPECT_FALSE(std::filesystem::exists(ordinary));
        EXPECT_TRUE(windows->requests.empty());
        std::filesystem::remove(fresh);
    }
    auto p = centreOf(dock, dock->applicationIcon("files"));
    click(4, p.x(), p.y(), BTN_RIGHT);
    frame();
    ASSERT_TRUE(dock->openMenu());
    ui::TestDriver inactive(*dock->openMenu()->window(), fail);
    EXPECT_TRUE(inactive.showsText("Open"));
    EXPECT_FALSE(inactive.showsText("New Window"));
}

TEST_F(ShellComponentsTest, CutePreviewSingleWindowPolicy)
{
    class AppMenu final : public compositor::MenuModel
    {
      public:
        compositor::MenuItem rows[3];
        explicit AppMenu(bool enabled)
        {
            rows[0].children = {1, 2};
            rows[1].label = "_New Window";
            rows[1].enabled = enabled;
            rows[2].label = "Preferences";
        }
        const compositor::MenuItem *item(int32_t id) const override
        {
            return id >= 0 && id < 3 ? &rows[id] : nullptr;
        }
        void refresh(int32_t) override {}
        void prepare(int32_t id) override { menuUpdated(id); }
        void opened(int32_t) override {}
        void closed(int32_t) override {}
        void activate(int32_t) override {}
    };
    class Registry final : public test::FakeApplications
    {
      public:
        std::string dir;
        shell::DesktopEntryPtr byId(const std::string &id) const override
        {
            auto original = FakeApplications::byId(id);
            if (!original)
                return {};
            auto entry = std::make_shared<base::DesktopEntry>(*original);
            entry->path = dir + "/" + id + ".desktop";
            return entry;
        }
    };
    auto registry = std::make_unique<Registry>();
    registry->dir = directory.path();
    applications = registry.get();
    shell->setApplications(std::move(registry));
    const std::string action =
        "Actions=new-window;\n[Desktop Action new-window]\nName=New Window\nExec=example --new-window\n";
    struct Example {
        std::string id, extra;
        bool show;
        bool suppliesMenu = false;
    };
    const Example cases[] = {
        {"cutefish-settings", "", false},
        {"unknown", "", false},
        {"customsingle", "SingleMainWindow=true\n", false, true},
        {"customenabled", "", true, true},
        {"customdisabled", action, false, true},
        {"declared", "SingleMainWindow=true\n" + action, false},
        {"gnome", "X-GNOME-SingleWindow=true\n" + action, false},
        {"vendor", "X-Cutefish-SingleWindow=true\n" + action, false},
        {"multi", "SingleMainWindow=false\n" + action, true},
        {"cutefish-terminal", "", true},
        {"cutefish-filemanager", "", true},
    };
    std::string pins;
    for (const auto &c : cases) {
        auto contents =
            "[Desktop Entry]\nType=Application\nName=" + c.id + "\nExec=" + c.id + "\n" + c.extra;
        directory.write(c.id + ".desktop", contents);
        applications->add(c.id, contents);
        if (!pins.empty())
            pins += ", ";
        pins += c.id;
    }
    applications->scan();
    auto *dock = openDock("[Dock]\nPinned=" + pins + "\n");
    for (const auto &c : cases) {
        SCOPED_TRACE(c.id);
        shell::TaskWindow client;
        if (c.suppliesMenu)
            client.dockMenu = std::make_shared<AppMenu>(c.id != "customdisabled");
        client.appId = c.id;
        client.title = "Existing window";
        windows->add(client);
        frame();
        auto icon = dock->applicationIcon(c.id);
        ASSERT_TRUE(icon);
        dock->iconMenuRequested(icon);
        frame();
        ASSERT_TRUE(dock->openMenu());
        ui::TestDriver menu(*dock->openMenu()->window(),
                            [](const std::string &message) { ADD_FAILURE() << message; });
        EXPECT_TRUE(menu.showsText("Quit"));
        EXPECT_TRUE(menu.showsText(client.title));
        if (c.suppliesMenu)
            EXPECT_TRUE(menu.showsText("Preferences"));
        EXPECT_EQ(c.show, menu.showsText("New Window"));
        dock->openMenu()->close();
    }
    EXPECT_TRUE(windows->requests.empty());
}

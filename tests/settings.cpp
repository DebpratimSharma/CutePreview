#include "../src/settings.cpp"
#include "ui/test_input.h"
#include <cassert>
#include <unistd.h>
#include <cstdlib>
#include <filesystem>

int main(int argc, char **argv)
{
    char dir[] = "build/test-settings.XXXXXX";
    assert(mkdtemp(dir));
    auto path = std::filesystem::absolute(dir);
    assert(!setenv("XDG_CONFIG_HOME", path.c_str(), 1));
    Application app(argc, argv, Application::Platform::Headless);
    Window window;
    window.resize({456, 478});
    window.setContentView(std::make_unique<Preferences>());
    window.show();
    window.grab();
    TestInput::click(window, {420, 388});
    assert(cp_read_width() == CP_MAX);
    window.grab();
    TestInput::click(window, {36, 388});
    assert(cp_read_width() == CP_MIN);
    TestInput::click(window, {390, 444});
    assert(cp_read_width() == CP_DEFAULT);
    std::filesystem::remove(path / "cute-preview.conf");
    std::filesystem::remove(path);
    puts("Native slider and Reset passed.");
}

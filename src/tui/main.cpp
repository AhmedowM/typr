#include "app/AppController.hpp"
#include "app/Paths.hpp"
#include "storage/Storage.hpp"
#include "version.hpp"

#include <ftxui/component/component.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <cstdio>
#include <string>
#include <string_view>

int main(int argc, char** argv) {
    std::string cliFilePath;

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "-v" || arg == "--version") {
            std::printf("typr %s (libtypr %s)\n", TYPR_VERSION, std::string(typr::Version()()).c_str());
            return 0;
        }
        if (arg == "-h" || arg == "--help") {
            std::printf(
                "Usage: typr [options]\n"
                "  -f, --file <path>   Practice typing a custom text file\n"
                "  -v, --version       Print version information\n"
                "  -h, --help          Show this help message\n");
            return 0;
        }
        if ((arg == "-f" || arg == "--file") && i + 1 < argc) {
            cliFilePath = argv[++i];
        }
    }

    typr::Paths::ensureDataDir();
    typr::Storage storage(typr::Paths::historyDir());

    auto screen = ftxui::ScreenInteractive::Fullscreen();

    typr::AppController app(screen, storage, cliFilePath);

    auto component = app.root();
    component = ftxui::CatchEvent(component, [&](ftxui::Event event) {
        if (event == ftxui::Event::Custom) {
            return true;
        }
        if (event == ftxui::Event::CtrlQ) {
            screen.Exit();
            return true;
        }
        return false;
    });

    screen.Loop(component);
    return 0;
}

#include "microYoukai.h"

#include <SDL2/SDL.h>
#include <cstdlib>

class MainScene : public my::Scene {
public:
    explicit MainScene(my::Window& window) : my::Scene(window, "main") {
        world()->emplace<my::GameObject>("player", 1.2, 1.2)
            .setPosition(6.4, 4.8)
            .setColor(0.90, 0.40, 0.20, 1.0);
        camera()->setPosition(6.4, 4.8);
        camera()->setViewHeight(window.viewHeight());
    }
};

int main(int argc, char** argv) {
    auto window = my::Window::create("Hello microYoukai", 800, 600);
    if (!window) {
        return 1;
    }

    window->input().bindKey("jump", my::Keycode::Space);

    my::Stage stage(*window);
    stage.replace(std::unique_ptr<my::Scene>(new MainScene(*window)));

    const int frames = argc > 1 ? std::atoi(argv[1]) : 0;
    return my::mainLoop(stage, frames);
}

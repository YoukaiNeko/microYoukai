#include "microYoukai.h"
#include "player.cpp"

class MainScene : public my::Scene {
public:
    explicit MainScene(my::Window& window) : my::Scene(window, "main") {
        world()->emplace<Player>()
            .setPosition(6.4, 4.8)
            .setColor(0.90, 0.40, 0.20, 1.0);
        camera()->setPosition(6.4, 4.8);
        camera()->setViewHeight(10.0);
    }
};

int main(int argc, char** argv) {
    auto window = my::Window::create("Hello microYoukai", 800, 600);
    if (!window) {
        return 1;
    } 

    window->input().bindKey("up", my::Keycode::W);
    window->input().bindKey("down", my::Keycode::S);
    window->input().bindKey("left", my::Keycode::A);
    window->input().bindKey("right", my::Keycode::D);

    my::Stage stage(*window);
    stage.replace(std::unique_ptr<my::Scene>(new MainScene(*window)));

    const int frames = argc > 1 ? std::atoi(argv[1]) : 0;
    return my::mainLoop(stage, frames);
}

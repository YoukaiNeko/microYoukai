#include "microYoukai.h"


class Player : public my::GameObject {
public:
    explicit Player(std::string name = "player")
        : my::GameObject(name, 1.6, 0.8) {
        setColor(0.90, 0.40, 0.20, 1.0);
    }

    virtual void onFlush(double delta, my::EventBus& events) override {
        (void)events;
        float speed = 2.0; // meter per second
        my::Vec2 movvec = input()->getVector("left", "right", "up", "down");
        setPosition(getPosition() + movvec * speed * delta);
    }
};
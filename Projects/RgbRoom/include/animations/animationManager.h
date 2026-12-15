#include <memory>
#include <vector>

class Animation {
public:
    virtual ~Animation() = default;

    virtual void onStart() {}
    virtual void update(float dt) = 0;
    virtual bool finished() const = 0;
    virtual void onStop() {}
};

class AnimationManager {
public:
    template<typename T, typename... Args>
    T* start(Args&&... args);

    void stop(Animation* animation);

    void update(float dt);

private:
    std::vector<std::unique_ptr<Animation>> animations;
};
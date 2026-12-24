#pragma once

#include <memory>
#include <vector>

#include "core/Scene.hpp"

namespace ss {

// Owns the scenes. Push, pop and replace are deferred to the end of the
// tick, so a scene can request its own replacement without being deleted
// while its tick() is still on the call stack.
class SceneStack {
public:
    void push(std::unique_ptr<Scene> scene);
    void pop();
    void replace(std::unique_ptr<Scene> scene);

    void tick(const InputFrame& input);
    void render(float alpha);
    void renderScreen(const Viewport& vp);
    Scene* top() const { return stack_.empty() ? nullptr : stack_.back().get(); }
    bool empty() const { return stack_.empty() && pending_.empty(); }
    void applyPending();

private:
    struct Op {
        enum class Kind { Push, Pop, Replace } kind;
        std::unique_ptr<Scene> scene;
    };
    std::vector<std::unique_ptr<Scene>> stack_;
    std::vector<Op> pending_;
};

}  // namespace ss

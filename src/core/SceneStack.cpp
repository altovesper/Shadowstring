#include "core/SceneStack.hpp"

namespace ss {

void SceneStack::push(std::unique_ptr<Scene> scene) { pending_.push_back({Op::Kind::Push, std::move(scene)}); }
void SceneStack::pop() { pending_.push_back({Op::Kind::Pop, nullptr}); }
void SceneStack::replace(std::unique_ptr<Scene> scene) {
    pending_.push_back({Op::Kind::Replace, std::move(scene)});
}

void SceneStack::applyPending() {
    // Ops may queue more ops from onEnter; drain until stable.
    while (!pending_.empty()) {
        auto ops = std::move(pending_);
        pending_.clear();
        for (Op& op : ops) {
            switch (op.kind) {
                case Op::Kind::Push:
                    stack_.push_back(std::move(op.scene));
                    stack_.back()->onEnter();
                    break;
                case Op::Kind::Pop:
                    if (!stack_.empty()) {
                        stack_.back()->onExit();
                        stack_.pop_back();
                    }
                    break;
                case Op::Kind::Replace:
                    if (!stack_.empty()) {
                        stack_.back()->onExit();
                        stack_.pop_back();
                    }
                    stack_.push_back(std::move(op.scene));
                    stack_.back()->onEnter();
                    break;
            }
        }
    }
}

void SceneStack::tick(const InputFrame& input) {
    applyPending();
    if (!stack_.empty()) stack_.back()->tick(input);
    applyPending();
}

void SceneStack::render(float alpha) {
    if (stack_.empty()) return;
    // Draw from the topmost opaque scene upward so overlays sit on the world.
    std::size_t first = stack_.size() - 1;
    while (first > 0 && stack_[first]->isOverlay()) --first;
    for (std::size_t i = first; i < stack_.size(); ++i) stack_[i]->render(alpha);
}

void SceneStack::renderScreen(const Viewport& vp) {
    for (auto& s : stack_) s->renderScreen(vp);
}

}  // namespace ss

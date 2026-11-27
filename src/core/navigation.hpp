#pragma once

#include <cstddef>
#include <utility>
#include <vector>

namespace core {

template <typename Screen>
class Navigation {
public:
    explicit Navigation(Screen root)
    {
        stack_.push_back(std::move(root));
    }

    void push(Screen screen)
    {
        stack_.push_back(std::move(screen));
    }

    bool back()
    {
        if (stack_.size() == 1) {
            return false;
        }
        stack_.pop_back();
        return true;
    }

    void home()
    {
        stack_.erase(stack_.begin() + 1, stack_.end());
    }

    [[nodiscard]] Screen& top()
    {
        return stack_.back();
    }

    [[nodiscard]] const Screen& top() const
    {
        return stack_.back();
    }

    [[nodiscard]] std::size_t depth() const
    {
        return stack_.size();
    }

private:
    std::vector<Screen> stack_;
};

}

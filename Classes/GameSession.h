#pragma once

#include <functional>
#include <utility>

class GameSession
{
public:
    using StartCallback = std::function<void(int)>;
    using MenuCallback = std::function<void()>;

    GameSession(
        StartCallback start,
        MenuCallback menu)
        : on_start_(std::move(start)),
        on_menu_(std::move(menu))
    {
    }

    void StartSoloRun(int character_id)
    {
        if (on_start_)
        {
            on_start_(character_id);
        }
    }

    void ReturnToMenu()
    {
        if (on_menu_)
        {
            on_menu_();
        }
    }

private:
    StartCallback on_start_;
    MenuCallback on_menu_;
};
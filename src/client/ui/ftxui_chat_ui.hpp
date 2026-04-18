#pragma once

#include <atomic>
#include <mutex>
#include "client/ui/chat_ui.hpp"



/**
 * @file ftxui_chat_ui.hpp
 * @brief FTXUI-based implementation of the chat UI
 */
namespace chat::ui {

    /**
     * FTXUI-based implementation of IChatUi
     *
     * This class owns the terminal loop and renders snapshots provided by the StateProvider
     * It emits UiAction events through the ActionHandler
     */
    class FtxuiChatUi final : public IChatUi {
        public:
            FtxuiChatUi() = default;
            ~FtxuiChatUi() override = default;

            void Run(StateProvider state_provider, ActionHandler action_handler) override;
            void Stop() noexcept override;

        private:
            // Safe stop for the FTXUI loop
            void RequestExit_() noexcept;

            // Clamp helper
            static float Clamp01_(float v) noexcept;

        private:
            std::atomic<bool> running_{false};

            // Screen pointer is only valid while Run() is executing
            // Protected by screen_mutex_
            std::mutex screen_mutex_;
            void* screen_ptr_{nullptr}; // stored as void* to avoid including FTXUI headers here
    };
}

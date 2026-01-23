#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>



/**
 * @file chat_ui.hpp
 * @brief UI abstraction for the chat client
 *
 * Goals:
 *  - Keep the UI implementation fully swappable
 *  - Avoid direct dependencies on networking/protocol details
 *  - Provide a small, clear surface: render state + emit user actions
 *
 * Notes:
 *  - This interface is intentionally synchronous ("Run") to match typical
 *    terminal UI event loops. The caller controls lifetime and threading
 *  - Thread-safety is a concern of the AppState provider / controller
**/
namespace chat::ui {

    /**
     * High-level connection status shown by the UI
     */
    enum class ConnectionStatus : std::uint8_t {Disconnected, Connecting, Connected, Error};


    /**
     * Message direction (used for alignment / styling)
     */
    enum class MessageDirection : std::uint8_t {Incoming, Outgoing, System};


    /**
     * A message displayed by the UI
     *
     * The UI does not interpret ordering; it displays messages as provided by the application/controller
     */
    struct ChatMessage {
        MessageDirection direction{MessageDirection::Incoming};

        // Human-friendly sender label
        std::string sender;

        // Message body
        std::string text;

        // Timestamp already formatted for display
        std::string timestamp;

        // Optional id for debugging/reconciliation (0 means "not set")
        std::uint64_t id{0};
    };


    /**
     * Read-only snapshot of what the UI should render
     *
     * This is designed to be cheap to copy and easy to reason about. If you want
     * to avoid copies, you can provide a snapshot provider that returns a const
     * reference to an internally stored snapshot, but copying is usually fine for
     * terminal UIs
     */
    struct AppStateSnapshot {
        std::string title = "Replicated Chat";

        ConnectionStatus connection{ConnectionStatus::Disconnected};

        // Optional status line
        std::string status_line;

        // Messages in the order they must be shown to the user
        std::vector<ChatMessage> messages;

        // Optional: show a hint/footer
        std::string footer_hint;
    };


    /**
     * A minimal set of UI events/actions produced by the UI
     *
     * The controller decides how to handle each action and whether to update the state snapshot
     */
    struct UiAction {
        enum class Type : std::uint8_t {
            SendMessage,     // payload: text
            Connect,         // no payload (optional: uses current config)
            Disconnect,      // no payload
            Quit             // user requested exit
        };

        Type type{Type::SendMessage};

        // For SendMessage this contains the text to send, for other actions it may be empty
        std::string payload;
    };


    /**
     * Provider for the current UI state
     *
     * Implementations should be thread-safe if network/controller updates happen concurrently
     * The UI may call this frequently
     */
    using StateProvider = std::function<AppStateSnapshot()>;


    /**
     * Sink for UI actions (events) the user triggers
     *
     * The UI calls this whenever the user presses "Send", hits Enter, wants to
     * connect/disconnect, or requests to quit
     */
    using ActionHandler = std::function<void(const UiAction&)>;


    /**
     * Abstract UI interface
     *
     * Implementations must:
     *  - Render snapshots from the StateProvider
     *  - Emit actions through the ActionHandler
     *  - Block inside Run() until the user quits or Stop() is called
     */
    class IChatUi {
        public:
        virtual ~IChatUi() = default;

        IChatUi(const IChatUi&) = delete;
        IChatUi& operator=(const IChatUi&) = delete;
        IChatUi(IChatUi&&) = delete;
        IChatUi& operator=(IChatUi&&) = delete;

        /**
         * Run the UI event loop
         *
         * @param state_provider Called by the UI to fetch the latest renderable state
         * @param action_handler Called by the UI to emit user actions
         *
         * This function blocks until:
         *  - the user triggers UiAction::Quit, OR
         *  - Stop() is called by the owning code
         */
        virtual void Run(StateProvider state_provider, ActionHandler action_handler) = 0;

        /**
         * Request the UI to stop (unblock Run())
         *
         * This must be safe to call from another thread. Implementations should ensure Run() exits promptly
         */
        virtual void Stop() noexcept = 0;

        protected:
        IChatUi() = default;
    };
}

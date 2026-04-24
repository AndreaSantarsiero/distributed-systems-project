#include <algorithm>
#include <chrono>
#include <cctype>
#include <thread>
#include <ftxui/component/component.hpp>
#include <ftxui/component/component_base.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>
#include "client/ui/ftxui_chat_ui.hpp"
#include "common/utils/logger.hpp"



namespace chat::ui {

    using namespace ftxui;

    ftxui::Component CatchEventCompat(
        ftxui::Component child,
        std::function<bool(ftxui::Event)> handler) {

        struct Impl : ftxui::ComponentBase {
            explicit Impl(ftxui::Component c, std::function<bool(ftxui::Event)> h)
                : child_(std::move(c)), handler_(std::move(h)) {
                Add(child_);
            }

            bool OnEvent(ftxui::Event e) override {
                if (handler_ && handler_(e)) return true;
                return child_->OnEvent(e);
            }

            ftxui::Element OnRender() override {
                return child_->Render();
            }

            ftxui::Component child_;
            std::function<bool(ftxui::Event)> handler_;
        };

        return ftxui::Make<Impl>(std::move(child), std::move(handler));
    }


    namespace {

        // Many FTXUI versions differ slightly on decorators. To avoid relying on "padding"
        // being available as a decorator symbol, we simulate padding with spaces
        Element Pad(Element inner, int left = 1, int right = 1, int top = 0, int bottom = 0) {
            Elements rows;

            for (int i = 0; i < top; ++i) {
                rows.push_back(text(""));
            }

            // Horizontal padding: " " + inner + " "
            rows.push_back(
                hbox(Elements{
                    text(std::string(std::max(0, left), ' ')),
                    inner | flex,
                    text(std::string(std::max(0, right), ' '))
                })
            );

            for (int i = 0; i < bottom; ++i) {
                rows.push_back(text(""));
            }

            return vbox(std::move(rows));
        }


        std::string ToStatusLabel(ConnectionStatus s) {
            switch (s) {
                case ConnectionStatus::Disconnected: return "Disconnected";
                case ConnectionStatus::Connecting:   return "Connecting";
                case ConnectionStatus::Connected:    return "Connected";
                case ConnectionStatus::Error:        return "Error";
                default:                             return "Unknown";
            }
        }



        Color LogLevelColor(chat::LogLevel::Level lvl) {
            switch (lvl) {
                case chat::LogLevel::DEBUG: return Color::GrayDark;
                case chat::LogLevel::INFO:  return Color::White;
                case chat::LogLevel::WARN:  return Color::Yellow;
                case chat::LogLevel::ERROR: return Color::Red;
                case chat::LogLevel::FATAL: return Color::RedLight;
                default:                    return Color::White;
            }
        }

        std::string LogLevelStr(chat::LogLevel::Level lvl) {
            switch (lvl) {
                case chat::LogLevel::DEBUG: return "DBG";
                case chat::LogLevel::INFO:  return "INF";
                case chat::LogLevel::WARN:  return "WRN";
                case chat::LogLevel::ERROR: return "ERR";
                case chat::LogLevel::FATAL: return "FAT";
                default:                    return "???";
            }
        }

        Element MakeLogsDocument(const std::vector<chat::LogEntry>& entries, float /*scroll_y*/) {
            if (entries.empty())
                return text("No log entries yet.") | dim;

            Elements lines;
            lines.reserve(entries.size());
            for (const auto& e : entries) {
                Color c = LogLevelColor(e.level);
                Element level_tag = text("[" + LogLevelStr(e.level) + "]") | color(c);
                Element ctx  = e.context.empty() ? text("") : text(" " + e.context + " |") | dim;
                Element body = text(" " + e.message) | color(c);
                lines.push_back(hbox(Elements{ level_tag, ctx, body }));
            }
            return vbox(std::move(lines));
        }


        Element MakeMessageBubble(const ChatMessage& m, int max_bubble_width) {
            Element header;
            if (!m.timestamp.empty()) {
                header = hbox(Elements{
                    text(m.sender) | bold,
                    text("   "), 
                    filler(),
                    text(m.timestamp) | dim,
                });
            } else {
                header = text(m.sender) | bold;
            }

            Element body = paragraph(m.text);

            Element bubble_content = vbox(Elements{
                header,
                separator(),
                body,
            });

            Element bubble =
                Pad(bubble_content, 1, 1, 0, 0)
                | size(WIDTH, LESS_THAN, max_bubble_width)
                | border;

            if (m.direction == MessageDirection::System) {
                return hbox(Elements{ filler(), bubble | dim, filler() });
            }

            if (m.direction == MessageDirection::Outgoing) {
                return hbox(Elements{ filler(), bubble });
            }

            return hbox(Elements{ bubble, filler() });
        }


        Element MakeMessagesDocument(const AppStateSnapshot& st, float /*scroll_y*/) {
            const int terminal_width = Terminal::Size().dimx;
            const int max_bubble_width = std::max(24, (terminal_width * 7) / 10);

            Elements lines;
            lines.reserve(st.messages.size() * 2 + 1);

            for (const auto& m : st.messages) {
                lines.push_back(MakeMessageBubble(m, max_bubble_width));
                lines.push_back(text("")); // small vertical gap between bubbles
            }

            if (lines.empty()) {
                lines.push_back(text("No messages yet.") | dim);
            }

            return vbox(std::move(lines));
        }


        bool IsCtrlC(const ftxui::Event& e) {
            // Some FTXUI versions don't expose Event::CtrlC
            // Ctrl+C often arrives as ASCII 3 (ETX)
            if (!e.is_character())
                return false;
            const std::string s = e.character();
            return s.size() == 1 && static_cast<unsigned char>(s[0]) == 3;
        }
    }



    float FtxuiChatUi::Clamp01_(float v) noexcept {
        if (v < 0.f) return 0.f;
        if (v > 1.f) return 1.f;
        return v;
    }


    void FtxuiChatUi::RequestExit_() noexcept {
        std::lock_guard<std::mutex> lock(screen_mutex_);
        if (!screen_ptr_) return;

        auto* screen = static_cast<ScreenInteractive*>(screen_ptr_);
        // Post() ensures Exit() runs on the UI loop thread
        screen->Post([screen] { screen->Exit(); });
    }


    void FtxuiChatUi::Stop() noexcept {
        running_.store(false, std::memory_order_release);
        RequestExit_();
    }


    void FtxuiChatUi::Run(StateProvider state_provider, ActionHandler action_handler) {
        // Screen lifecycle
        auto screen = ScreenInteractive::Fullscreen();
        screen.TrackMouse(true);

        {
            std::lock_guard<std::mutex> lock(screen_mutex_);
            screen_ptr_ = &screen;
        }

        running_.store(true, std::memory_order_release);


        // UI State (local to UI thread)
        AppStateSnapshot snapshot = state_provider ? state_provider() : AppStateSnapshot{};
        std::size_t last_message_count = snapshot.messages.size();

        std::string input_text;
        float scroll_y = 1.0f;        // 0 = top, 1 = bottom
        bool follow_tail = true;      // auto-follow bottom when new messages arrive
        bool show_logs = false;
        std::vector<chat::LogEntry> log_entries;

        auto send_current_input = [&] {
            auto is_space = [](unsigned char c) { return std::isspace(c) != 0; };

            bool all_space = !input_text.empty() &&
                             std::all_of(input_text.begin(), input_text.end(), is_space);

            if (input_text.empty() || all_space) {
                input_text.clear();
                return;
            }

            UiAction a;
            a.type = UiAction::Type::SendMessage;
            a.payload = input_text;

            if (action_handler) action_handler(a);

            input_text.clear();
            follow_tail = true;
            scroll_y = 1.0f;
        };


        // Widgets
        auto input = Input(&input_text, "Type a message...");
        auto send_button = Button("Send", send_current_input);

        ButtonOption toggle_opts;
        toggle_opts.transform = [&](const EntryState&) -> Element {
            std::string label = show_logs ? "[ Chat ]" : "[ Logs ]";
            return text(label) | bold | inverted;
        };
        auto toggle_component = Button("", [&] {
            show_logs = !show_logs;
            scroll_y = 1.0f;
            follow_tail = true;
        }, toggle_opts);

        auto composer = Container::Horizontal(Components{
            input,
            send_button,
        });

        auto top_bar_container = Container::Horizontal(Components{
            toggle_component,
        });

        // Messages renderer (scrollable area)
        auto messages_content = Renderer([&] {
            Element doc = show_logs
                ? MakeLogsDocument(log_entries, scroll_y)
                : MakeMessagesDocument(snapshot, scroll_y);

            return doc
                | focusPositionRelative(0.f, scroll_y)
                | frame
                | vscroll_indicator
                | flex;
        });


        // Root container: TAB navigation between input and button
        auto root_container = Container::Vertical(Components{
            top_bar_container,
            composer,
        });


        // Main renderer composing title + messages + composer
        auto main_renderer = Renderer(root_container, [&]() -> Element {
            // Build title bar inline so toggle_component->Render() is embedded
            Element status = text("[" + ToStatusLabel(snapshot.connection) + "]") | dim;
            Element status_line = snapshot.status_line.empty()
                ? text("")
                : text(snapshot.status_line) | dim;
            Element title_content = vbox(Elements{
                hbox(Elements{ text(snapshot.title) | bold, filler(), status, text("  "), toggle_component->Render() }),
                status_line,
            });
            Element title = Pad(title_content, 1, 1, 0, 0) | border;

            std::string panel_label = show_logs ? "Logs" : "Messages";
            Element messages_panel =
                window(text(panel_label), messages_content->Render()) | flex;

            Element compose_panel = show_logs
                ? window(text("Compose"), text(" Log view — press Tab or click [ Chat ] to return") | dim)
                : window(text("Compose"),
                    hbox(Elements{
                        text(" "),
                        input->Render() | flex,
                        text(" "),
                        send_button->Render(),
                        text(" "),
                    }));

            std::string footer_str = show_logs
                ? "PgUp/PgDn: scroll | End: follow | Click [Chat] to return | Esc/Ctrl+C: quit"
                : "Enter: send | PgUp/PgDn: scroll | End: follow | Click [Logs] for debug | Esc/Ctrl+C: quit";
            Element footer = text(footer_str) | dim;
            Element footer_box = Pad(footer, 1, 1, 0, 0) | border;

            return vbox(Elements{
                title,
                messages_panel,
                compose_panel,
                footer_box,
            }) | flex;
        });



        // Handle global events (quit, send on Enter, scrolling, periodic refresh)
        auto app = CatchEventCompat(main_renderer, [&](Event e) {
            // Force periodic refresh + detect new messages
            if (e == Event::Custom) {
                if (state_provider) {
                    snapshot = state_provider();
                    const std::size_t now = snapshot.messages.size();
                    if (now > last_message_count && follow_tail && !show_logs) {
                        scroll_y = 1.0f;
                    }
                    last_message_count = now;
                }
                log_entries = chat::Logger::get_or().get_recent_logs();
                if (follow_tail && show_logs) scroll_y = 1.0f;
                return true;
            }

            // Quit keys
            if (e == Event::Escape || IsCtrlC(e)) {
                UiAction a;
                a.type = UiAction::Type::Quit;
                if (action_handler) action_handler(a);
                running_.store(false, std::memory_order_release);
                screen.Exit();
                return true;
            }


            // Send on Enter (commonly expected in chats)
            if (e == Event::Return) {
                send_current_input();
                return true;
            }


            // Scroll controls
            const float scroll_step = 0.06f;

            if (e == Event::PageUp) {
                follow_tail = false;
                scroll_y = Clamp01_(scroll_y - 0.20f);
                return true;
            }
            if (e == Event::PageDown) {
                scroll_y = Clamp01_(scroll_y + 0.20f);
                if (scroll_y >= 0.999f) follow_tail = true;
                return true;
            }
            if (e == Event::ArrowUp) {
                follow_tail = false;
                scroll_y = Clamp01_(scroll_y - scroll_step);
                return true;
            }
            if (e == Event::ArrowDown) {
                scroll_y = Clamp01_(scroll_y + scroll_step);
                if (scroll_y >= 0.999f) follow_tail = true;
                return true;
            }
            if (e == Event::End) {
                follow_tail = true;
                scroll_y = 1.0f;
                return true;
            }


            // Mouse wheel scrolling (if supported by terminal)
            if (e.is_mouse()) {
                const auto& m = e.mouse();
                if (m.button == Mouse::WheelUp) {
                    follow_tail = false;
                    scroll_y = Clamp01_(scroll_y - scroll_step);
                    return true;
                }
                if (m.button == Mouse::WheelDown) {
                    scroll_y = Clamp01_(scroll_y + scroll_step);
                    if (scroll_y >= 0.999f) follow_tail = true;
                    return true;
                }
            }

            return false; // let child components handle it
        });



        // Redraw thread: wakes up the UI so it can re-render snapshots that change over time
        std::thread redraw([&] {
            using namespace std::chrono_literals;
            while (running_.load(std::memory_order_acquire)) {
                screen.PostEvent(Event::Custom);
                std::this_thread::sleep_for(50ms);
            }
        });



        // Run loop
        screen.Loop(app);

        // Cleanup
        running_.store(false, std::memory_order_release);
        if (redraw.joinable()) redraw.join();

        {
            std::lock_guard<std::mutex> lock(screen_mutex_);
            screen_ptr_ = nullptr;
        }
    }
}

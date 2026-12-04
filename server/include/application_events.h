#pragma once

#include <optional>

class ApplicationEvents
{
public:
    enum class Event : unsigned char
    {
        Stop = 1,
    };

    static std::optional<ApplicationEvents> open();

    ApplicationEvents(const ApplicationEvents &)            = delete;
    ApplicationEvents &operator=(const ApplicationEvents &) = delete;
    ApplicationEvents(ApplicationEvents &&other) noexcept;
    ApplicationEvents &operator=(ApplicationEvents &&)      = delete;
    ~ApplicationEvents();

    int read_fd() const;

    // Async-signal-safe: may be called from a signal handler.
    void post(Event event);

    std::optional<Event> next();

private:
    ApplicationEvents(int read_end, int write_end);

    int read_end  = -1;
    int write_end = -1;
};

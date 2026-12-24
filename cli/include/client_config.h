#pragma once

#include <cstdint>
#include <optional>
#include <string>

class ClientConfig
{
public:
    bool load(const std::string &path);

    const std::optional<std::string>   &get_socket_path() const;
    const std::optional<std::string>   &get_tcp_address() const;
    const std::optional<std::uint16_t> &get_tcp_port() const;

private:
    std::optional<std::string>   socket_path;
    std::optional<std::string>   tcp_address;
    std::optional<std::uint16_t> tcp_port;

    static constexpr const char socket_path_key[] = "socket_path";
    static constexpr const char tcp_address_key[] = "tcp_address";
    static constexpr const char tcp_port_key[]    = "tcp_port";
};

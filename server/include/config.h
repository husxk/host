#pragma once

#include <cstdint>
#include <string>

class Config
{
public:
    bool load(const std::string &path);

    const std::string &get_root_path() const;
    const std::string &get_socket_path() const;
    const std::string &get_tcp_address() const;
    std::uint16_t      get_tcp_port() const;

private:
    std::string   root_path;
    std::string   socket_path;
    std::string   tcp_address;
    std::uint16_t tcp_port = 0;

    static constexpr const char root_path_key[]   = "root_path";
    static constexpr const char socket_path_key[] = "socket_path";
    static constexpr const char tcp_address_key[] = "tcp_address";
    static constexpr const char tcp_port_key[]    = "tcp_port";
};

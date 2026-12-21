#include "config.h"

#include <cstdint>
#include <limits>

#include "json_document.h"
#include "logger.h"

bool Config::load(const std::string &path)
{
    JsonDocument doc;

    if (!doc.parse_file(path) || !doc.is_object())
    {
        Logger::error("config: failed to parse %s", path.c_str());
        return false;
    }

    if (!doc.get_string(Config::root_path_key, this->root_path))
    {
        Logger::error("config: %s: missing or invalid \"%s\"",
                      path.c_str(),
                      Config::root_path_key);
        return false;
    }

    if (!doc.get_string(Config::socket_path_key, this->socket_path))
    {
        Logger::error("config: %s: missing or invalid \"%s\"",
                      path.c_str(),
                      Config::socket_path_key);
        return false;
    }

    if (!doc.get_string(Config::tcp_address_key, this->tcp_address))
    {
        Logger::error("config: %s: missing or invalid \"%s\"",
                      path.c_str(),
                      Config::tcp_address_key);
        return false;
    }

    std::uint64_t port = 0;

    if (!doc.get_uint64(Config::tcp_port_key, port) || port == 0
        || port > std::numeric_limits<std::uint16_t>::max())
    {
        Logger::error("config: %s: missing or invalid \"%s\"",
                      path.c_str(),
                      Config::tcp_port_key);
        return false;
    }

    this->tcp_port = static_cast<std::uint16_t>(port);

    Logger::info("config: loaded %s", path.c_str());
    Logger::info("config: root fs path = %s", this->root_path.c_str());
    Logger::info("config: socket path = %s", this->socket_path.c_str());
    Logger::info("config: tcp = %s:%u", this->tcp_address.c_str(), static_cast<unsigned>(this->tcp_port));

    return true;
}

const std::string &Config::get_root_path() const
{
    return this->root_path;
}

const std::string &Config::get_socket_path() const
{
    return this->socket_path;
}

const std::string &Config::get_tcp_address() const
{
    return this->tcp_address;
}

std::uint16_t Config::get_tcp_port() const
{
    return this->tcp_port;
}

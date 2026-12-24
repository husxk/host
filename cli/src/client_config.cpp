#include "client_config.h"

#include <limits>

#include "json_document.h"
#include "logger.h"

namespace
{

bool load_string(const JsonDocument &doc, const char *key, std::optional<std::string> &out)
{
    if (!doc.has(key))
    {
        return true;
    }

    std::string value;

    if (!doc.get_string(key, value))
    {
        Logger::error("client_config: invalid \"%s\"", key);
        return false;
    }

    out = value;
    Logger::info("client_config: %s = %s", key, value.c_str());

    return true;
}

bool load_port(const JsonDocument &doc, const char *key, std::optional<std::uint16_t> &out)
{
    if (!doc.has(key))
    {
        return true;
    }

    std::uint64_t value = 0;

    if (!doc.get_uint64(key, value) || value == 0 || value > std::numeric_limits<std::uint16_t>::max())
    {
        Logger::error("client_config: invalid \"%s\"", key);
        return false;
    }

    out = static_cast<std::uint16_t>(value);
    Logger::info("client_config: %s = %u", key, static_cast<unsigned>(value));

    return true;
}

} // namespace

bool ClientConfig::load(const std::string &path)
{
    JsonDocument doc;

    if (!doc.parse_file(path) || !doc.is_object())
    {
        Logger::error("client_config: failed to parse %s", path.c_str());
        return false;
    }

    Logger::info("client_config: loaded %s", path.c_str());

    return load_string(doc, ClientConfig::socket_path_key, this->socket_path)
        && load_string(doc, ClientConfig::tcp_address_key, this->tcp_address)
        && load_port(doc, ClientConfig::tcp_port_key, this->tcp_port);
}

const std::optional<std::string> &ClientConfig::get_socket_path() const
{
    return this->socket_path;
}

const std::optional<std::string> &ClientConfig::get_tcp_address() const
{
    return this->tcp_address;
}

const std::optional<std::uint16_t> &ClientConfig::get_tcp_port() const
{
    return this->tcp_port;
}

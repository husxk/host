#pragma once

#include <optional>

#include "command.h"
#include "frame.h"
#include "response.h"

Frame                   encode_request(const Command &command);
std::optional<Command>  decode_request(const Frame &frame);

Frame                   encode_response(const Response &response);
std::optional<Response> decode_response(const Command &request, const Frame &frame);

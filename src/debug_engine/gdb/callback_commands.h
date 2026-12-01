#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>

#include "debug_engine/mi3_parsing/record.h"

namespace dbg {

using Callback = std::function<void(const mi::Record& record)>;

struct Command {

    std::string args;
    std::optional<size_t> token;

};


struct CallbackCommand {

    CallbackCommand(const char* args, Callback fn)
    : command(args, std::nullopt), callback(std::move(fn)) {}


    CallbackCommand(std::string args, Callback fn, std::optional<size_t> token = std::nullopt)
        : command(std::move(args), token), callback(std::move(fn)) {}


    Command command;
    Callback callback;

};




} // namespace dbg

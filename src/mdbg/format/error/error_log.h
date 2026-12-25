#pragma once

#include <fstream>
#include <print>
#include "mdbg/format/error/error.h"
#include "mdbg/format/logging/logging.h"



//TODO actually handle errors
class ErrorHandler : public Logger {
public:
    ErrorHandler() : Logger("ErrorLogger", "error_log.txt") {}

    void report(const Error& error) {
            std::println(file_, "{:%F %T} {}", now(), error); // now from Logger parent
            file_.flush();
    }

};


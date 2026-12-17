#pragma once

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <optional>
#include <vector>
#include <variant>
#include <string_view>
#include "debug_engine/gdb/mi_records.h"

namespace mdbg::mi {

struct KeyValue;

struct Value {
    using List  = std::vector<Value>;
    using Tuple = std::vector<KeyValue>;
    std::variant<std::monostate, std::string_view, List, Tuple> data;

    bool is_string()    const { return std::holds_alternative<std::string_view>(data); }
    bool is_list()      const { return std::holds_alternative<List>(data); }
    bool is_tuple()     const { return std::holds_alternative<Tuple>(data); }

    const std::string_view* as_string() const { return std::get_if<std::string_view>(&data); }
    const List*             as_list()   const { return std::get_if<List>(&data); }
    const Tuple*            as_tuple()  const { return std::get_if<Tuple>(&data); }

    const Value* find(std::string_view key) const; // nullptr if missing
    std::optional<std::string_view> find_string(std::string_view key) const;

};

struct KeyValue {
    std::string_view key;
    Value value;
};


enum class Status : int_fast8_t { Ok, Null, Malformed }; // Null = (gdb) @ & etc

enum class ResultClass : uint8_t { Done, Running, Connected, Error, Exit };

enum class AsyncClass : int_fast8_t { Stopped, Running, ThreadCreated, BreakpointModified, Other };


/*
 * @brief - owns a Record and creates associated value tree if needed, deduced by the records Type
 * and "type associated status" - i made this up
 *
 * parses result / async records ie     ^done,<rest>    *stopped,<rest>    =thread-created,<rest>    +download,<rest>
 * stream output ie (~ @ &) and prompt text responses from gdb's mi3 interface have nothing to parse and so status() == Null
 *
 * @usage -
 *   mi::Response response{ mi::Record{ std::move(line) } };
 *   if (!response.ok()) return;
 *   const mi::Value* bkpt = response.find("bkpt");
 *
*/
class Response {
public:


    explicit Response(Record record);

    // pls don't move or copy moi
    Response(const Response&)            = delete;
    Response& operator=(const Response&) = delete;
    Response(Response&&)                 = delete;
    Response& operator=(Response&&)      = delete;


    Status status() const { return status_ ; }
    
    std::optional<ResultClass> get_result_class() const {
        if (const auto* result_class = std::get_if<ResultClass>(&event_class_)) return *result_class;
        return std::nullopt;
    }
    
    std::optional<AsyncClass> get_async_class() const {
        if (const auto* result_class = std::get_if<AsyncClass>(&event_class_)) return *result_class;
        return std::nullopt;
    }

    bool ok() const { return status_ == Status::Ok; }


    //"done" / "running" are valid status keys for ^ 'results' records
    //"done" is valid status key for async record of type(s)
    // *   - ExecAsync
    // =   - NotifyAsync
    // +   - StatusAsync


    std::string_view status_message() const { return status_message_; } // "done", "error", "stopped", "thread-created" ...
    std::string_view error_message() const { return error_; }           // msg="..." of an ^error, still MI escaped
    

    RecordType type() const { return record_.type; }
    std::optional<size_t> token() const { return record_.token; }


    const Record& get_record() const { return record_; }
    std::string_view get_line() const { return record_.line; } // view of the raw line recieved from gdb
    const Value& get() const { return results_; } // top level is always a Tuple once parsed

    const Value* find(std::string_view key) const { return results_.find(key); } // shortcut for get().find()

    void print(std::ostream& os) const;
    std::string_view response_class_as_string() const;

    bool async() const {
        return type() == RecordType::ExecAsync
            || type() == RecordType::NotifyAsync
            || type() == RecordType::StatusAsync;
    }

private:

    Record record_;
    Value results_;
    std::string_view status_message_;
    std::string_view error_;
    Status status_ = Status::Malformed;

    std::variant<std::monostate, ResultClass, AsyncClass> event_class_;

};



} // namespace mdbg::mi

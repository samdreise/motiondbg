#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>
#include <variant>
#include <string_view>
#include "debug_engine/gdb/mi_records.h"

namespace dbg::mi {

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

};

struct KeyValue {
    std::string_view key;
    Value value;
};


/*
 * @brief - prints an indented tree view of a parsed value, ie
 *
 *  bkpt={
 *   number=1
 *   thread-groups=[
 *    i1
 *   ]
 *  }
*/
void print_value(const Value& value, size_t indent = 0);


/*
 * @brief - owns a Record and creates associated value tree if needed, deduced by the records Type
 * and "type associated status" - i made this up
 *
 * parses result / async records ie     ^done,<rest>    *stopped,<rest>    =thread-created,<rest>    +download,<rest>
 * stream output ie (~ @ &) and Other text responses from gdb's mi3 interface have nothing to parse and so status() == Malformed
 *
 * @usage -
 *   mi::Response response{ mi::Record{ std::move(line) } };
 *   if (!response.ok()) return;
 *   const mi::Value* bkpt = response.find("bkpt");
 *
*/
class Response {
public:
    enum class StatusCode : uint_fast8_t { Done, Running, Error, Exit, Malformed }; // Raw - cbf parsing this / don't need to (exec async stuff etc)

    explicit Response(Record record);

    // pls don't move or copy moi
    Response(const Response&)            = delete;
    Response& operator=(const Response&) = delete;
    Response(Response&&)                 = delete;
    Response& operator=(Response&&)      = delete;

    //"done" / "running" are valid status keys for ^ 'results' records
    //"done" is valid status key for async record of type(s)
    // *   - ExecAsync
    // =   - NotifyAsync
    // +   - StatusAsync
    bool ok() const { return status_code_ == StatusCode::Done || status_code_ == StatusCode::Running; }


    StatusCode status_code() const { return status_code_; }
    std::string_view status_message() const { return status_message_; } // "done", "error", "stopped", "thread-created" ...
    std::string_view error_message() const { return error_; }           // msg="..." of an ^error, still MI escaped
    RecordType type() const { return record_.type; }
    std::optional<size_t> token() const { return record_.token; }


    const Record& get_record() const { return record_; }
    const Value& get() const { return results_; } // top level is always a Tuple once parsed

    const Value* find(std::string_view key) const { return results_.find(key); } // shortcut for get().find()

    void print() const;

private:
    Record record_;
    Value results_;
    std::string_view status_message_;
    std::string_view error_;
    StatusCode status_code_ = StatusCode::Malformed;
};



} // namespace dbg::mi

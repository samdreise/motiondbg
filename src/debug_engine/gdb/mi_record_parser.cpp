#include "mi_record_parser.h"

#include <iostream>
#include <optional>
#include <ostream>
#include <string>
#include "debug_engine/gdb/mi_records.h"
#include "utils/string_helpers.h"

namespace mdbg::mi {

namespace {

// all take_* functions defined below parse and consume (take) from the front of some sv,
// returning the parsed field if valid or std::nullopt if invalid - if invalid whole
// parse is still somewhat valid, just has a Malformed StatusCode (FIXME?)
std::optional<Value> take_value(std::string_view& sv); // early decl for take tuple/list implementation


bool is_key_char(char c) {
    return (c >= 'a' && c <= 'z') ||
           (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') ||
           c == '-' || c == '_';
}

// thread-groups=["i1"] -> returns "thread-groups"      -> sv is now =["i1"]
std::optional<std::string_view> take_key(std::string_view& sv) {
    size_t n = 0;
    while (n < sv.size() && is_key_char(sv[n])) n++;

    if (n == 0) return std::nullopt; // no key at the front

    std::string_view key = sv.substr(0, n);
    sv.remove_prefix(n);
    return key;
}

// a mi result is some key=value
std::optional<KeyValue> take_result(std::string_view& sv) {
    auto key = take_key(sv);
    if (!key) return std::nullopt;

    if (!utl::consume_char(sv, '=')) return std::nullopt;

    auto value = take_value(sv);
    if (!value) return std::nullopt;

    return KeyValue{ .key = *key, .value = std::move(*value) };
}

// ignores escaped \" quotes to find the actual field terminating " quote
// "hello \"world\"",rest   -> returns hello \"world\"      -> sv is now ,rest
std::optional<Value> take_string(std::string_view& sv) {
    if (!sv.starts_with('"')) return std::nullopt;

    size_t i = 1; // begin after the opening    "quote" ->  quote"
    while (true) {
        // get index of next " or \ to handle
        i = sv.find_first_of(R"("\)", i);
        if (i == std::string_view::npos) return std::nullopt; // string did not terminate

        if (sv[i] == '"') break; // no preceding \  -> this is the terminating quote

        i += 2; // backslash - skip escape sequence ie some  '\"'  '\\'  '\n'  etc
        // octals are a nonissue as we will just read the 2nd and 3rd octal digit
        // as regular integers into the string view - if we are storing these at some
        // point we will unescape the string anyway using the dedicated unescaping function 
        // in utils/string_helpers (which i keep renaming ewps)
    }

    std::string_view contents = sv.substr(1, i - 1); // between the quotes
    sv.remove_prefix(i + 1);                          // consume through closing quote

    return Value{ contents };
}

// {key1="value",key2=["value2","value3"]}
std::optional<Value> take_tuple(std::string_view& sv) {
    if (!utl::consume_char(sv, '{')) return std::nullopt;

    Value::Tuple tuple;
    if (utl::consume_char(sv, '}')) return Value{ std::move(tuple) }; // empty {}

    while (true) {
        auto key_value = take_result(sv); // recursive
        if (!key_value) return std::nullopt;

        tuple.push_back(std::move(*key_value));

        if (utl::consume_char(sv, ',')) continue;
        if (utl::consume_char(sv, '}')) return Value{ std::move(tuple) }; // END OF TUPLE
        return std::nullopt; // anything else is malformed
    }
}

// MI lists either have a repeated key or no key ie
//   ["value1","value2"]  or  [{tuple},{tuple}]     -> plain value results
//   [frame={...},frame={...}]                      -> key=value results
// both evaluate to a list of values - if there is a key
// we can safely ignore it and just save the whole list as = to it's value key ie
// children=[child={value1},child={value2}] can just be parsed as
// children = {
//      value1,
//      value2,
// }
// the same key for every element
std::optional<Value> take_list(std::string_view& sv) {
    if (!utl::consume_char(sv, '[')) return std::nullopt;

    Value::List list;
    if (utl::consume_char(sv, ']')) return Value{ std::move(list) }; // empty []
    if (sv.empty()) return std::nullopt;

    // not sure how strictly necessary this is over just != '{' but should protect against anything weird
    // ie some list=[key={value1},key={value2}] will read from the key= so this list has repeated keys
    const bool has_repeated_key = is_key_char(sv.front()); 
 
    while (true) {
        if (has_repeated_key) {
            auto key_value = take_result(sv);
            if (!key_value) return std::nullopt;
            list.push_back(std::move(key_value->value));
        } else {
            auto value = take_value(sv);
            if (!value) return std::nullopt;
            list.push_back(std::move(*value));
        }

        if (utl::consume_char(sv, ',')) continue;
        if (utl::consume_char(sv, ']')) return Value{ std::move(list) }; // END OF LIST
        return std::nullopt; // anything else is malformed
    }
}

std::optional<Value> take_value(std::string_view& sv) {
    if (sv.empty()) return std::nullopt; // sv.front() on an empty view is undefined behaviour

    switch (sv.front()) {
        case '"': return take_string(sv);
        case '{': return take_tuple(sv);
        case '[': return take_list(sv);
        default:  return std::nullopt;
    }
}


void print_key_value(std::ostream& os, const KeyValue& key_value, size_t indent);

void print_value(std::ostream& os, const Value& value, size_t indent) {
    std::string pad(indent, ' ');

    if (const auto* str = value.as_string()) {
        os << *str << '\n';
    }

    else if (const auto* list = value.as_list()) {
        os << "[\n";
        for (const Value& element : *list) {
            os << pad << ' ';
            print_value(os, element, indent + 1);
        }
        os << pad << "]\n";
    }

    else if (const auto* tuple = value.as_tuple()) {
        os << "{\n";
        for (const KeyValue& key_value : *tuple) print_key_value(os, key_value, indent + 1);
        os << pad << "}\n";
    }

    else {
        os << "<empty>\n"; // monostate
    }
}

void print_key_value(std::ostream& os, const KeyValue& key_value, size_t indent) {
    os << std::string(indent, ' ') << key_value.key << '='; // padding for indentation
    print_value(os, key_value.value, indent);
}

} // namespace

const Value* Value::find(std::string_view key) const {

    if (const Tuple* t = as_tuple()) { // only valid call if value is a tuple
        for (const KeyValue& kv : *t) {
            if (kv.key == key ) return &kv.value;
        }
    }

    return nullptr; // key not found, evaluates to false
}

std::optional<std::string_view> Value::find_string(std::string_view key) const {
    if (const Tuple* t = as_tuple()) {
        for (const KeyValue& kv : *t) {
            if (kv.key == key) return *kv.value.as_string();
        }
    }

    return std::nullopt;
}

ResultClass get_result_class_kind(const std::string_view status_message) {
    if (status_message == "done")      return ResultClass::Done;
    if (status_message == "running")   return ResultClass::Running;
    if (status_message == "connected") return ResultClass::Connected;
    if (status_message == "exit")      return ResultClass::Exit;
    return ResultClass::Error;
}

AsyncClass get_async_class_kind(const std::string_view status_message) {
    if (status_message == "stopped")             return AsyncClass::Stopped;
    if (status_message == "running")             return AsyncClass::Running;
    if (status_message == "thread-created")      return AsyncClass::ThreadCreated;
    if (status_message == "breakpoint-modified") return AsyncClass::BreakpointModified;
    return AsyncClass::Other;
}

Response::Response(Record record) : record_(std::move(record)) { // Response owns it's associated record

    switch (record_.type) {
        case RecordType::Log:
        case RecordType::Console:
        case RecordType::Target:
        case RecordType::Prompt: {
            status_ = Status::Null;
            return; // stream output / prompt / other text has no class / results to parse may stay Malformed
        }
        case RecordType::Result:
        case RecordType::ExecAsync:
        case RecordType::NotifyAsync:
        case RecordType::StatusAsync:
            break; // continue parsing the record
        default:
            return;  // other
    }

    std::string_view sv = record_.start();   // done,bkpt={...}

    auto status_message = take_key(sv);         // done       sv = ,bkpt={...}
    if (!status_message) return;
    status_message_ = *status_message;

    auto& results = results_.data.emplace<Value::Tuple>();

    // TODO: parse bare tuples like +download
    while (utl::consume_char(sv, ',')) {    // get each ,key=value
        auto key_value = take_result(sv);
        if (!key_value) return;             // malformed, results still hold valid KeyValue pairs from before the bad parse
        results.push_back(std::move(*key_value));
    }

    if (!sv.empty()) return; // leftover characters after parsing -> malformed
    status_ = Status::Ok;

    if (type() == RecordType::Result) {
        event_class_.emplace<ResultClass>(get_result_class_kind(status_message_));
    } else {
        event_class_.emplace<AsyncClass>(get_async_class_kind(status_message_));
    }

    // for easier access of the error message to save a bit of boilerplate
    const auto* result_class = std::get_if<ResultClass>(&event_class_);
    if (result_class && *result_class == ResultClass::Error) {
        if (const Value* msg = find("msg"); msg && msg->is_string()) error_ = *msg->as_string();
    }

}


void Response::print(std::ostream& os) const {
    if (const Value::Tuple* results = results_.as_tuple()) {
        for (const KeyValue& key_value : *results) print_key_value(os, key_value, 2);
    }
}

std::string_view Response::response_class_as_string() const {
    if (const auto result_class = get_result_class()) {
        switch (*result_class) {
            case ResultClass::Done:      return "ResultClass::Done";
            case ResultClass::Running:   return "ResultClass::Running";
            case ResultClass::Connected: return "ResultClass::Connected";
            case ResultClass::Error:     return "ResultClass::Error";
            case ResultClass::Exit:      return "ResultClass::Exit";
        }
        return "ResultClass::Unknown";
    }

    if (const auto async_class = get_async_class()) {
        switch (*async_class) {
            case AsyncClass::Stopped:            return "AsyncClass::Stopped";
            case AsyncClass::Running:            return "AsyncClass::Running";
            case AsyncClass::ThreadCreated:      return "AsyncClass::ThreadCreated";
            case AsyncClass::BreakpointModified: return "AsyncClass::BreakpointModified";
            case AsyncClass::Other:              return "AsyncClass::Other";
        }
        return "AsyncClass::Unknown";
    }

    return "None";
}



} // namespace mdbg::mi

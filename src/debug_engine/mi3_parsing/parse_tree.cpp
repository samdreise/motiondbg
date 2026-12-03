#include "parse_tree.h"
#include "debug_engine/mi3_parsing/record.h"
#include "utils/string_helpers.h"

namespace dbg::mi {


RecordParser::RecordParser(const Record& record, const char* status_key) {
    auto s = record_response_status_ok(record, status_key);
    if (!s) { sv_ = record.response; }
    sv_ = *s;
    utl::trace("[LOG] RecordParser::RecordParser() >> Status OK!");
}

const Value* Value::find(std::string_view key) const {
    if (const Tuple* t = as_tuple()) { // only valid call if value is a list
        for (const SVKeyValue& svkv : *t) {
            if (svkv.svkey == key ) return &svkv.value;
        }
    }

    return nullptr;
}



void RecordParser::parse() {
    auto key = take_svkey();
    if (!key) utl::trace("[LOG] ParseTree::parse >> sv_ = {}", sv_);

    utl::consume_char(sv_, '=');

    utl::trace("[LOG] ParseTree::parse >> sv_ = {}", sv_);

    auto value = take_value();

    utl::consume_char(sv_, ',');
    utl::trace("[LOG] ParseTree::take_svkey >> sv_ = {}", sv_);
}

std::optional<std::string_view> RecordParser::take_svkey() {
    auto sv = utl::take_until_char(sv_, '=');
    if (!sv) return std::nullopt;
    utl::trace("[LOG] ParseTree::take_svkey >> svkey = {}, sv_ = {}", *sv, sv_);
    return sv;
    //return utl::take_until_char(sv_, '=');
}

std::optional<Value> RecordParser::take_value() {
    Value value;
    switch (sv_.front()) {
        case '"': {
            auto sv = handle_string(sv_);
            if (!sv) break;
            return Value{ .data = *sv };
            break; 
        }
        case '{': return take_value(); break;
        case '[':
        


        default:
            utl::trace("[UNEXPECTED] ParseTree::take_value - unexpected value at front: {} ", sv_);
    }

    return value;

}


std::optional<Value> RecordParser::take_list() {
    utl::consume_char(sv_, '[');
    Value::Tuple list_value;
    if (utl::consume_char(sv_, ']')) return Value{ std::move(list_value) }; // empty []

    bool keys = utl::peek_next_char(sv_, R"("{[)");

    if (!keys) {

    }

    while(true) {
        auto key = take_svkey();
        if (!key) return std::nullopt;

        if (!utl::consume_char(sv_, '='))   return std::nullopt;

        auto value = take_value(); // recursive
        if (!value) return std::nullopt;

        list_value.push_back({ .svkey = *key, .value = std::move(*value)});

        //continuing cases
        if (utl::consume_char(sv_, ',')) continue;
        if (utl::consume_char(sv_, ']')) return Value{ std::move(list_value)}; //END OF LIST
        return std::nullopt; // fallthough
    }

}

std::optional<Value> RecordParser::take_tuple() {
    utl::consume_char(sv_, '{');
    Value::Tuple tuple_value;
    if (utl::consume_char(sv_, '}')) return Value{ std::move(tuple_value) }; // empty {}

    while(true) {
        auto key = take_svkey();
        if (!key) return std::nullopt;

        if (!utl::consume_char(sv_, '='))   return std::nullopt;

        auto value = take_value(); // recursive
        if (!value) return std::nullopt;

        tuple_value.push_back({ .svkey = *key, .value = std::move(*value)});

        //continuing cases
        if (utl::consume_char(sv_, ',')) continue;
        if (utl::consume_char(sv_, '}')) return Value{ std::move(tuple_value) }; //END OF TUPLE
        return std::nullopt; // fallthough
    }

}

    

std::optional<std::string_view> handle_string(std::string_view& sv) {
    if (!sv.starts_with('"')) return std::nullopt; // only called by case '"' so redundant but oh well

    size_t i = 1; // start after opening " quote
    while (true) {
        // get index next case to handle - a backslash \ or a quote "
        i = sv.find_first_of(R"("\)", i);
        if (i == std::string_view::npos) return std::nullopt; // string did not terminate

        //utl::trace("checking {} : String: {}", i, sv);
        
        if (sv[i] == '"') break; // a quote we didn't skip over is the real end
        
        //utl::trace("skipped");

        i += 2; // backslash - skip backslash escape sequence ie    \"  \\  \n     etc
        // utl::trace("reading from char {}", sv[i]);
    }

    std::string_view contents = sv.substr(1, i - 1); // between the quotes
    sv.remove_prefix(i + 1);                          // consume through closing quote
    return contents;
}

} // namespace dbg::mi

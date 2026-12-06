#include "record_parser.h"
#include <iostream>
#include <cassert>
#include "debug_engine/mi3_parsing/record.h"
#include "utils/string_helpers.h"
#include "utils/trace.h"

namespace dbg::mi {




const Value* Value::find(std::string_view key) const {
    if (const Tuple* t = as_tuple()) { // only valid call if value is a list
        for (const SVKeyValue& svkv : *t) {
            if (svkv.svkey == key ) return &svkv.value;
        }
    }

    return nullptr;
}

RecordParser::RecordParser(Record& record, const char* status_key) : record_(std::move(record)) {
    
    auto s = record_response_status_ok(record_, status_key);
    if (!s) { sv_ = record_.response; }
    sv_ = *s;
    utl::trace("[LOG] RecordParser::RecordParser() >> Status OK!");
    
    auto& tree = tree_.data.emplace<Value::Tuple>();

    while(!sv_.empty()) {
        auto svkvp = take_svkeyvalue_pair();

        if (!svkvp) break;

        tree.push_back(std::move(*svkvp));
    }

    valid_ = true; // TODO - make it actually valid
    
}

std::optional<SVKeyValue> RecordParser::take_svkeyvalue_pair() {
    auto key = take_svkey();
    if (!key) return std::nullopt;

    if (!utl::consume_char(sv_, '=')) return std::nullopt;
    
    auto value = take_value();
    if (!value) return std::nullopt;

    utl::consume_char(sv_, ',');

    utl::trace("Current AFTER take_svkey_value: {}", sv_);
    return SVKeyValue{ .svkey = *key, .value = std::move(*value)};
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
    utl::trace("Current: {}", sv_);
    switch (sv_.front()) {
        case '"': return take_string(); break;
        case '{': return take_tuple(); break;
        case '[': return take_list(); break;

        default:
            utl::trace("[UNEXPECTED] ParseTree::take_value - unexpected value at front: {} ", sv_);
    }

    return value;

}

std::optional<Value> RecordParser::take_list() {
    utl::consume_char(sv_, '[');
    Value::Tuple list_value;
    if (utl::consume_char(sv_, ']')) return Value{ std::move(list_value) }; // empty []

    bool keys = !utl::peek_next_char(sv_, R"("{[)");
    Value::List list;

    if (!keys) { // does not start with a key, ie ["value","value"] or [{tuple},{tuple}]
        while (true) {
            auto value = take_value();          // take value field (may recurse? but shouldn't at --simple-values)
            if (!value) return std::nullopt;

            list.push_back(std::move(*value));

            if (utl::consume_char(sv_, ',')) continue; // value seperator "first","second" so consume middle comma and continue
            if (utl::consume_char(sv_, ']')) return Value{ std::move(list) }; // found back of list

            return std::nullopt; //fallthrough
        }
        
    }

    auto keyview = utl::take_until_char(sv_, '=');
    if (!keyview) return std::nullopt;
    if (!utl::consume_char(sv_, '=')) return std::nullopt;


    std::string key { *keyview };
    key.push_back('=');             // can now use the utl::consume_key function to pop the front of each without consuming
    // key is now some R"(key=)"
    
    
    while (true) {
        auto value = take_value();          // take value field (may recurse? but shouldn't at --simple-values)
        if (!value) return std::nullopt;

        list.push_back(std::move(*value));


        // if not at end of list we are currently at some ,key="value"
        if (utl::consume_char(sv_, ',')) { // value seperator ->,key="second" so consume front comma and then the key
            utl::consume_key(sv_, key); // pop the key off the front -> "second"
            continue;
        }; 
       

        // otherwise we are at the end
        if (utl::consume_char(sv_, ']')) return Value{ std::move(list) }; // found back of list

        return std::nullopt; //fallthrough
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

std::optional<Value> RecordParser::take_string() {
    if (!sv_.starts_with('"')) return std::nullopt; // only called by case '"' so redundant but oh well

    size_t i = 1; // start after opening " quote
    while (true) {
        // get index next case to handle - a backslash \ or a quote "
        i = sv_.find_first_of(R"("\)", i);
        if (i == std::string_view::npos) return std::nullopt; // string did not terminate

        //utl::trace("checking {} : String: {}", i, sv);
        
        if (sv_[i] == '"') break; // a quote we didn't skip over is the real end
        
        //utl::trace("skipped");

        i += 2; // backslash - skip backslash escape sequence ie    \"  \\  \n     etc
        // utl::trace("reading from char {}", sv[i]);
    }

    std::string_view contents = sv_.substr(1, i - 1); // between the quotes
    sv_.remove_prefix(i + 1);                          // consume through closing quote
    
    return Value{ contents };
}

void RecordParser::print_tree() {
    const auto& tree = std::get<Value::Tuple>(tree_.data);

    for (const auto& svkvp : tree) {
        print_svkeyvalue(svkvp, 0);
    }

}

void print_value(const Value& v, size_t indent) {
    std::string pad(indent, ' ');
    std::string inner_pad(indent + 1, ' ');

    if (v.is_string()) {
        std::cout << *v.as_string() << '\n';
    }

    if (v.is_list()) {
        std::cout << "[\n";
        for ( const auto& value : *v.as_list()) {
            std::cout << inner_pad;
            print_value(value, indent + 1);
        }
        std::cout << pad << "]\n";
    }

    if (v.is_tuple()) {
        std::cout << "{\n";
        for ( const auto& svkeyvalue : *v.as_tuple()) {
            std::cout << inner_pad << svkeyvalue.svkey << "=";
            print_value(svkeyvalue.value, indent + 1);
        }
        std::cout << pad << "}\n";
    }
}

void RecordParser::print_svkeyvalue(const SVKeyValue& svkvp, size_t indent) const {
    std::string pad(indent, ' ');
    std::cout << pad << svkvp.svkey << "=";
    print_value(svkvp.value, indent);

}

} // namespace dbg::mi

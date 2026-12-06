#pragma once


#include "utils/string_helpers.h"
#include "utils/trace.h"
#include <string_view>
#include <string>
#include <cstdint>
#include "record.h"
#include <string>
#include <variant>
#include <vector>
#include <unordered_map>





namespace dbg::mi {


struct SVKeyValue;

struct Value {
    using List =  std::vector<Value>;
    using Tuple = std::vector<SVKeyValue>;
    std::variant<std::monostate, std::string_view, List, Tuple> data;

    bool is_string()    const { return std::holds_alternative<std::string_view>(data); }
    bool is_tuple()     const { return std::holds_alternative<Tuple>(data); }
    bool is_list()      const { return std::holds_alternative<List>(data); }

    const std::string_view* as_string() const { return std::get_if<std::string_view>(&data); }
    const List*             as_list()   const { return std::get_if<List>(&data); }
    const Tuple*            as_tuple()  const { return std::get_if<Tuple>(&data); }

    const Value* find(std::string_view key) const;   // nullptr if missing
    
};

struct SVKeyValue {
    std::string_view svkey;
    Value value;
};


class RecordParser {
public:
    RecordParser(Record& record, const char* status_key);

    explicit operator bool() {
        return valid_;
    }

    std::optional<SVKeyValue> take_svkeyvalue_pair();

    // taking a key from key=[{"value"}] 
    std::optional<std::string_view> take_svkey();

    // take a value
    std::optional<Value> take_value(); // calls either take tuple, list or string depending on sv_.front()

    std::optional<Value> take_tuple();  // handles any {key1="value",key2=["value2","value3"]}

    std::optional<Value> take_list();   // handles both [key="value1",key="value2"] where key == key, and some ["value1","value2"] where there is no key 

    std::optional<Value> take_string(); // ignores any escaped \" quotes to find actual field terminating " quote
    
    const Value& get() const { return tree_; }

    void print_tree();

private:
    void print_svkeyvalue(const SVKeyValue& svkvp, size_t indent) const;
    void print_string(const SVKeyValue svkvp, size_t indent) const;
    void print_list(const SVKeyValue svkvp, size_t indent) const;
    void print_tuple(const SVKeyValue svkvp, size_t index) const;

    std::string_view sv_;
    Value tree_;
    Record record_;
    bool valid_ = false;
};


/*
 * @brief - take quoted MI c-string from sv's front and return a view of the string's raw contents
 *
 *   sv = "\"hi\"",rest     -> returns \"hi\"    and sv is now: ,rest
 *
 * @retval - strings raw contents if valid, with string and closing quote popped off front 
 *  - nullopt if sv doesn't start with a quote, sv is untouched
 */



} // namespace dbg::mi


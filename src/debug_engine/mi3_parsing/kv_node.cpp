
/*
std::optional<std::string> KVNode::get_value(Key key) {
    for (const auto& kv : key_values) {
        if (kv.key == key) return kv.value;
    }
    return std::nullopt;
}

size_t KVNode::num_children() {
    auto numchild = get_value(Key::NumChild);
    if (!numchild) return 0;

    return static_cast<size_t>(std::stoi(*numchild));
}

bool KVNode::get_children(const Record& record) {
    auto s = record_response_status_ok(record, "done,");
    if (!s) return false;
    std::string_view sv = *s;

    auto kv = take_key_value(sv);
    if (!kv || kv->key != mi::Key::NumChild) return false;

    auto numchild = static_cast<size_t>(std::stoi(kv->value));
    if (!utl::consume_char(sv, ',')) return false;

    std::cout << "NumChild: " << numchild << "\n";
    std::cout << sv << "\n";

    return true;
}


void create_child_kv_node(KVNode& parent, std::vector<KeyValue>& key_value_pairs) {
    auto index = parent.index;
    index.push_back(parent.children.size());    // size pre increment corresponds to base 0 vector accessing index

    parent.children.emplace_back(KVNode{ .key_values = std::move(key_value_pairs),
                                         .children = {},
                                         .index = std::move(index),
                                         .expanded = false,
                                         .pending = false });
}
*/

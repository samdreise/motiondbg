#include <chrono>
#include <iostream>
#include <thread>
#include "debug_engine/mi3_parsing/key_value.h"
#include "debug_engine/mi3_parsing/parse_tree.h"
#include "utils/string_helpers.h"
#include "test_mi_line_sender.h"
#include "debug_engine/mi3_parsing/record.h"
#include "debug_engine/mi3_parsing/kv_node.h"
//using namespace std::chrono_literals;




using namespace dbg::mi;
int main() {

    /*
    const std::string_view tests[] = {
        R"("\"hello\"",rest)",     // escaped quotes inside
        R"("C:\\dir\\",rest)",     // ends in an escaped backslash: \\ then the real closing "
        R"("",rest)",              // empty string
        R"("no closing quote)",    // malformed -> nullopt
    };
    */
    std::string line = R"(^done,numchild="4",children=[child={name="var1.public.its_a_bool",exp="its_a_bool",numchild="0",value="176",type="bool",thread-id="1"},child={name="var1.public.coordinates",exp="coordinates",numchild="1",type="Coordinates",thread-id="1"},child={name="var1.public.raw_text",exp="raw_text",numchild="0",value="<error: Cannot access memory at address 0x12000>",type="std::string",thread-id="1",displayhint="string",dynamic="1"},child={name="var1.public.vec_array",exp="vec_array",numchild="0",value="std::vector of length 0, capacity 0",type="std::vector<float, std::allocator<float> >",thread-id="1",displayhint="array",dynamic="1"}],has_more="0")";
    Record record = classify_line(line);

    RecordParser record_parser(record, "done,");

    std::cout << '\n';
    record_parser.print_tree();

    const auto& children = *record_parser.get().find("children");

    std::vector<KVNode> nodes;
    for (const auto& child : *children.as_list()) {

        KVNode kvnode(*child.as_tuple());
        for (const auto& kv : kvnode.key_values ) std::cout << "KVNode: "<< key_enum_to_string(kv.key) << "=" << kv.value << "\n";

        for (const auto& elems : *child.as_tuple()) {
            std::cout << elems.svkey << "=" << *elems.value.as_string() << "\n";
        }
    }
    


    
    return 0;


    




}



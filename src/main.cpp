#include <chrono>
#include <iostream>
#include <thread>
#include "debug_engine/gdb/gdb_interface.h"
#include "debug_engine/mi3_parsing/record.h"
#include "debug_engine/mi3_parsing/key_value.h"

using namespace std::chrono_literals;

int main() {
    
    std::string line = R"(^done,numchild="10",children=[child={name="var1.0",exp="0",numchild="0",value="-9040",type="int",thread-id="1"},child={name="var1.1",exp="1",numchild="0",value="32767",type="int",thread-id="1"},child={name="var1.2",exp="2",numchild="0",value="-141920474",type="int",thread-id="1"},child={name="var1.3",exp="3",numchild="0",value="32767",type="int",thread-id="1"},child={name="var1.4",exp="4",numchild="0",value="-471670304",type="int",thread-id="1"},child={name="var1.5",exp="5",numchild="0",value="-404298268",type="int",thread-id="1"},child={name="var1.6",exp="6",numchild="0",value="-135466424",type="int",thread-id="1"},child={name="var1.7",exp="7",numchild="0",value="32767",type="int",thread-id="1"},child={name="var1.8",exp="8",numchild="0",value="-9056",type="int",thread-id="1"},child={name="var1.9",exp="9",numchild="0",value="32767",type="int",thread-id="1"}],has_more="0")";
    auto record = dbg::mi::classify_line(line);
    dbg::mi::KVNode node;

    node.get_children(record);



    /*
    dbg::GdbInterface gdbmi;
    if (!gdbmi.start("debug_target/target")) return 1;

    // stand-in for the real application loop
    bool asked_for_locals = false;
    for (int frame = 0; frame < 200; ++frame) {
        gdbmi.pump();

        if (!asked_for_locals && gdbmi.idle()) {   // startup commands all answered
            gdbmi.request_locals();
            asked_for_locals = true;
        } else if (asked_for_locals && gdbmi.idle()) {
            std::cout << "locals ready after " << frame << " frames\n";
            gdbmi.print_locals();
            break;
        }

        std::this_thread::sleep_for(16ms);         // ~60 fps "frame"
    }
    */
}

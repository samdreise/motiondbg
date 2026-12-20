#include "frame_handler.h"



namespace mdbg {


void FrameHandler::on_stopped() {
    request_command("-mdbg-list-frame-blocks", nullptr);
}







}



"""Mi command for listing all current frames in the call stack.

Requires GDB 13+ built with Python and is loaded via:
    -interpreter-exec console "source /path/to/mi_frame_keys.py"
"""

import gdb
import re



class MIFrameKeys(gdb.MICommand):
    """-mdbg-list-frame-keys returns every frame on the selected thread's callstack starting at the innermost first.

    Lists all frames on the selected thread walking OUT from the current frame
    the program is stopped in, with the last frame listed being that of the frame associated with the outermost 
    function of the current callstack (ie main() on main thread). Note that for mdbg this is actually the reverse 
    of the order we want to store the frames in however reversing the ordering of the listed frames is handled by
    the invoker

    Usage:
        -mdbg-list-frame-keys      OR      -mdbg-list-frame-keys --thread N

    
    Returns:
        depth:  total number of frames on the current call stack
        frames: one tuple per frame containing:
            level:          relative frame level walked out from the current stop frame where (0 = level of stop frame, N = level of main() / root )
            func:           function associated with the stack frame ie, main(), foo(int), bar(bool) or "?" if no debug info
            stack:          the call frame address (CFA) of the frame -> hex
            code:           the start address of the frame's associated function or inlined body -> hex
            inline_frame:   flag indicating a given listed frame is associated with and inlined function


    Raises:
        gdb.GdbError: if the frame repr has an unexpected format

    Example:
        -mdbg-list-frame-keys
        ^done,depth="2",frames=[{level="0",func="foo(int)",stack="0x7fffffff9938",
            code="0x0000555555555151",inline_frame="0"},
            {level="1",func="main()",stack="0x7fffffff9950",
            code="0x00005555555551a5",inline_frame="0"}]

    See:
        https://sourceware.org/gdb/current/onlinedocs/gdb.html/GDB_002fMI-Commands-In-Python.html
        https://sourceware.org/gdb/current/onlinedocs/gdb.html/Frames-In-Python.html
    """

    def __init__(self) -> None:
        super().__init__("-mdbg-list-frame-keys")

    def invoke(self, arguments: list[str]) -> dict:
        frame_keys = []

        frame = gdb.newest_frame()

        while frame is not None:
            function_symbol = frame.function()

            # "<gdb.Frame level=1 frame-id={stack=0x7fffffffd8d0,code=0x0000555555555119,!special}>"
            frame_repr = repr(frame)

            # get values associated with the stack= and code= keys
            matched_fields = re.search(r"stack=(0x[0-9a-f]+),code=(0x[0-9a-f]+)", frame_repr)
            if matched_fields is None:
                raise gdb.GdbError(f"unexpected frame repr: {frame_repr}")

            stack, code = matched_fields.groups()


            # build the frame entry to append
            frame_entry = {
                "level": str(frame.level()),
                "func": function_symbol.name if function_symbol else "?",
                "stack": stack,
                "code": code,
                "inline_frame": "1" if (frame.type() == gdb.INLINE_FRAME) else "0",
            }

            frame_keys.append(frame_entry)

            # frame under inspection is now the caller/parent frame of the frame just queried
            frame = frame.older()

        return {
            "depth": str(len(frame_keys)),
            "frames": frame_keys,
        }

MIFrameKeys()

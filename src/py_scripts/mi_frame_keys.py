import gdb
import re


class MIFrameKeys(gdb.MICommand):
    def __init__(self) -> None:
        super().__init__("-mdbg-list-frame-keys")

    def invoke(self, arguments: list[str]) -> dict:
        frame_keys = []

        frame = gdb.newest_frame()

        while frame is not None:
            function_symbol = frame.function()

            # "<gdb.Frame level=1 frame-id={stack=0x7fffffffd8d0,code=0x0000555555555119,!special}>"
            frame_repr = repr(frame)

            matched_fields = re.search(r"stack=(0x[0-9a-f]+),code=(0x[0-9a-f]+)", frame_repr)

            if matched_fields is None:
                raise gdb.GdbError(f"unexpected frame repr: {frame_repr}")

            stack, code = matched_fields.groups()

            frame_entry = {
                "level": str(frame.level()),
                "func": function_symbol.name if function_symbol else "?",
                "stack": stack,
                "code": code,
                "inline_frame": "1" if (frame.type() == gdb.INLINE_FRAME) else "0",
            }

            frame_keys.append(frame_entry)

            frame = frame.older()

        return {
            "depth": str(len(frame_keys)),
            "frames": frame_keys,
        }

MIFrameKeys()

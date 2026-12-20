import gdb
import re


class MIFrameSubBlocks(gdb.MICommand):
    def __init__(self) -> None:
        super().__init__("-mdbg-list-frame-blocks")
        self.next_pin_id = 0

    def invoke(self, arguments: list[str]) -> dict:
        selected_frame = gdb.selected_frame()
        nested_blocks = []

        function_symbol = selected_frame.function()

        depth = 0

        block = selected_frame.block()

        while block is not None:
            if not block.is_valid(): break

            block_symbols = []

            for symbol in block:
                if not symbol.is_variable and not symbol.is_argument: continue

                symbol_entry = {
                    "name": symbol.name,
                    "line": str(symbol.line),
                    "arg": "1" if symbol.is_argument else "0",
                }

                try:
                    value = symbol.value(selected_frame)
                    address = value.address
                    optimized_out = value.is_optimized_out
                except gdb.error:
                    address = None
                    optimized_out = False

                symbol_entry["optimized_out"] = "1" if optimized_out else "0"

                if address is not None:
                    pin_name = f"mdbg_pin_{self.next_pin_id}"
                    self.next_pin_id += 1

                    gdb.set_convenience_variable(pin_name, address)
                    symbol_entry["pin"] = "$" + pin_name

                block_symbols.append(symbol_entry)

            block_entry = {
                "depth": str(depth),
                "start": hex(block.start),
                "end": hex(block.end),
                "symbols": block_symbols,
            }

            nested_blocks.append(block_entry)

            if block.function is not None: break

            depth += 1
            block = block.superblock

        # "<gdb.Frame level=1 frame-id={stack=0x7fffffffd8d0,code=0x0000555555555119,!special}>"
        frame_repr = repr(selected_frame)
        
        matched_fields = re.search(r"stack=(0x[0-9a-f]+),code=(0x[0-9a-f]+)", frame_repr)

        if matched_fields is None:
            raise gdb.GdbError(f"unexpected frame repr: {frame_repr}")

        stack, code = matched_fields.groups()



        return {
            "func": function_symbol.name if function_symbol else "?",
            "linkage": function_symbol.linkage_name if function_symbol else "?",
            "level": str(selected_frame.level()),
            "stack": stack,
            "code": code,
            "inline_frame": "1" if (selected_frame.type() == gdb.INLINE_FRAME) else "0",
            "pc": hex(selected_frame.pc()),
            "blocks": nested_blocks,
        }

MIFrameSubBlocks()

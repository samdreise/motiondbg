import gdb
#   Outermost block is known as the 'Global block'
#
#   @code '''
#   
#   // global block
#
#   void foo() {
#       ...
#   }
#
#   // global block
#
#   int main() {
#       ...
#   }
#
#   // global block
#
#
#   @endcode '''
############################################################
#   
#   /* this is the global block */
#   int global_int;
#
#   /* this is the 'static' block */
#
#   static int file_scoped_int;
#
#   /** func bar is in the global block 
#    *  arguement is in a block nested inside of bar
#    */
#   void bar (int arg) {
#       // 'func_local' may not necessarily be inside the same block as 'arg'
#       
#       int func_local;
#
#       {
#           // 'inner' is in a block whose superblock is the block holding 'func_local'
#           int inner;
#       }
#
#   }
#
#
#
#

class MIFrameSymbols(gdb.MICommand):
    # -mdbg-stack-list-symbols gets every available symbol in the current stack frame
    def __init__(self) -> None:
        super().__init__("-mdbg-frame-vars")

    def invoke(self, arguements: list[str]) -> dict:
        frame = gdb.selected_frame()
        func = frame.function()

        variables = []

        depth = 0
        block = frame.block()
        while block is not None:
            for gdb_symbol in block: # gdb_symbol is a gdb.Symbol

                if not gdb_symbol.is_variable and not gdb_symbol.is_argument: continue

                entry = {"name": gdb_symbol.name, "type": str(gdb_symbol.type), "line": str(gdb_symbol.line),
                         "depth": str(depth), "arg": "1" if gdb_symbol.is_argument else "0",
                         "block_start": hex(block.start), "block_end": hex(block.end) }
                
                try:
                    entry["addr"] = str(gdb_symbol.value(frame).address)
                except gdb.error as e:
                    entry["addr"] = "none"

                variables.append(entry);
            if block.function is not None: break
            block = block.superblock; depth += 1
        return {"func": func.name if func else "?", "linkage": func.linkage_name if func else "?",
                "frame_repr": repr(frame), "pc": hex(frame.pc()), "variables": variables}

MIFrameSymbols()


        



Stop event fires ->
    request list of callstack keys + blocks

Compare diffs ->
    update callstack to current frame, deleting any and all variables as needed

Request -var-update on currently existing variables -> perform updates

Request children + create VNodes for all variables

#include <iostream>
#include "shared/error.h"


Result<> foo() {
    return fail(ErrorKind::UnexpectedValueField, "Failed at leaf: {}", 0);
}

Result<> bar() {
    auto r = foo();
    if (!r) return add_fail_context(std::move(r.error()), "Called a function that failed, number: {}", 1);

    return {}; // success - a Result<> (Result<void>) needs this, falling off the end is undefined behaviour
}


int main() {


    auto r = bar();
    if (!r) std::cout << std::format("{}\n", r.error()); // only touch .error() when there is one

    //gdb.add_test_reponse_to_command(record);
    //gdb.print_locals();


    return 0;
}
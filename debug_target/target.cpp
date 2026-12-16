#include <iostream>
#include <vector>

int foo(int first, int second) {

    std::cout << "Entered function 'foo'\n";
    { 
        std::cout << "Within shadowed scope\n";
        int first = first; 
    }
    std::cout << "Scope exited\n";

    int retval = first + second;

    return retval;

}

int main() {
    { int shadowed_variable = 5; }

    { int shadowed_variable = 5; }

    int main_first = foo(3, 4);
    int main_second = foo(6, 7);

    {
        int main_first = foo(8, 9);
    }
    return 0;

}





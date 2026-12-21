#include <string>


size_t double_a_number(size_t number) {
    std::string hang_here = "create_moi";

    return number * 2;
}


size_t math_function(size_t a, size_t b) {
    size_t numeric_number_num = 0;
    {
        size_t inner_num = 5;

        std::string oh_look_its_a_string = "YOOOOOO!";

    }

    return double_a_number(a + b + numeric_number_num);
}

int main() {


    std::string hello = "hello";

    size_t numeric_value = 3;


    numeric_value = math_function(numeric_value, 3);

    return 0;

}

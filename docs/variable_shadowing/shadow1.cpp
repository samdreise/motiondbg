


int main() {
    int initial_var = 0;

    { int shadowed_int_variable = 1; }

    { int shadowed_int_variable = 2; }

    return 0;

}

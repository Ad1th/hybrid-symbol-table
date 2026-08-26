// Variable shadowing across nested scopes
int x = 100; // global x

int test_shadow(void) {
    int x = 200; // function-level x shadows global x
    int sum = 0;

    {
        int x = 300; // inner block x shadows function x
        sum = sum + x;
    }

    sum = sum + x; // accesses function-level x (200)
    return sum;
}

// Basic variables and functions
int global_count = 0;

int compute_square(int x) {
    int result = x * x;
    return result;
}

int main(void) {
    int a = 10;
    int b = 20;
    int c = compute_square(a) + b;
    return c;
}

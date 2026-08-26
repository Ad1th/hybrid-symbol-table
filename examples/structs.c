// Structs, tags, and member namespaces
struct Point {
    int x;
    int y;
};

struct Rect {
    int width;
    int height;
};

int main(void) {
    int Point = 42; // Coexists with struct Point (distinct namespace)
    int x = 5;      // Coexists with struct Point member x
    return Point + x;
}

extern int read();
extern void print(int);

int func(int i) {
    int a;
    int b;
    int c;

    a = read();
    b = -a;
    c = a + b;

    print(c);

    if (c < i) {
        int x;
        x = -c;
        print(x);

        if (x > 10) {
            return x;
        }
    }
    else {
        int x;
        x = read();
        c = c + x;
    }

    while (a < i) {
        int b;
        b = -a;
        c = c + b;
        a = a + 1;
    }

    if (c > 20) {
        func(i - 1);
    }

    return c;
}

extern void print(int);
extern int read();

int func(int n) {
    int d;
    int q;
    int p;

    if (n <= 1) {
        print(0);
        return 0;
    }

    d = 2;

    while (d < n) {
        q = n / d;
        p = q * d;

        if (p == n) {
            print(0);
            return 0;
        }

        d = d + 1;
    }

    print(1);
    return 1;
}

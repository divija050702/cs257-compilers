extern int read();
extern void print(int);

int func(int n) {
    int q;
    int p;
    int collatz_steps;

    collatz_steps = 0;

    while (n > 1) {
        q = n / 2;
        p = q * 2;

        if (p == n) {
            n = n / 2;
        }
        else {
            n = 3 * n;
            n = n + 1;
        }

        collatz_steps = collatz_steps + 1;
    }

    return collatz_steps;
}

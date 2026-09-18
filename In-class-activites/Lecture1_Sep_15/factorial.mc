extern int read();
extern void print(int);

int func(int n) {
    int x;

    if (n < 0) {
        return -1;
    }
    else if (n == 0) {
        return 1;
    }
    else if (n == 1) {
        return 1;
    }
    else {
        x = func(n - 1);
        x = x * n;
    }

    return x;
}

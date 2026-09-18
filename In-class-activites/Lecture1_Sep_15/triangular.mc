extern int read();
extern void print(int);

int func(int n) {
    int i;
    int sum;

    i = 1;
    sum = 0;

    while (i <= n) {
        sum = sum + i;

        if (sum == n) {
            return 1;
        }

        i = i + 1;
    }

    return 0;
}

extern int read();
extern void print(int);

int func(int i) {
    int a;

    while (i > 0) {
        int temp;
        temp = i;
        i = i - 1;
    }

    while (i < 10) {
        int temp;
        temp = i;
        i = i + 1;
    }

    return a;
}


extern void print(int);
extern int read();

int func(int n) {
    int digit_count;
    int digit;
    int ncopy;
    int sum;

    digit_count = 0;
    sum = 0;

    ncopy = n;
    while (ncopy != 0) {
        digit_count = digit_count + 1;
        ncopy = ncopy / 10;
    }

    ncopy = n;
    while (ncopy != 0) {
        int i;
        int prod;
        int quotient;

        i = digit_count;
        prod = 1;

        quotient = ncopy / 10;
        digit = quotient * 10;
	digit = ncopy - digit;
	ncopy = quotient;

        while (i > 0) {
            prod = prod * digit;
            i = i - 1;
        }

        sum = sum + prod;
    }

    if (sum == n) {
        return 1;
    }
    else {
        return 0;
    }
}

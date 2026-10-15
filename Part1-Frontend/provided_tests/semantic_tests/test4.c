extern int read();
extern void print(int);

int func(int i){
	int a;
	int b;
	
	b = read();
	if (i <= 0) return 0;

	a = 1;
	while (i > 0) {
		a = a * b;
		i = i - 1;
	}
	
	return a;
}

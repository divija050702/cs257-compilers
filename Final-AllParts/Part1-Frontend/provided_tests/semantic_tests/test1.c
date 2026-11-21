extern int read();
extern void print(int);

int func(int i){
	int a;
	
	if (i < 0) return 0;

	a = 1;
	while (i > 0) {
		int b;
		b = a * 2;
		a = b;
		i = i - 1;
	}
	
	return a;
}

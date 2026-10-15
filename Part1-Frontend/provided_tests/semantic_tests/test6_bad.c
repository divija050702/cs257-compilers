extern int read();
extern void print(int);

int func(int i){
	int a;
	int b;
	
	if (i <= 0) return 0;

	a = 1;
	while (i > 0) {
		b = a * 2;
		a = b;
		i = i - 1;
	}
	
  b = print(a);
	return a;
}

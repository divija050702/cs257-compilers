extern int read();
extern void print(int);

int func(int i){
	int a;
	
	if (i < 0) return 0;
	
	if (i == 0) return 1;

	while (i > 1) {
		i = i - 1;
		a = func(i);
		a = a * 2;
	}

	return a;
}

